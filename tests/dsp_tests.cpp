// Offline checks for the Ruby 73 DSP (no JUCE needed).
// Build: c++ -std=c++17 -O2 -I Source tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests
#include "dsp/Ruby73DSP.h"
#include <cstdio>
#include <vector>
#include <complex>

using namespace ruby73;

static constexpr double fs = 192000.0;  // oversampled rate (48 kHz x 4)
static int failures = 0;

static void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "[ok]  " : "[FAIL]", what);
    if (! ok) ++failures;
}

struct Result { double fundDb; double thdPct; };

// Runs a sine through one channel and measures the fundamental gain and THD (harmonics 2..10).
static Result runSine (Settings s, double freq, double amp)
{
    Channel ch; ch.prepare (fs);
    auto c = makeCoeffs (s, fs);
    double gainDb, color; decodeGain (13, gainDb, color);
    const double gain = dbToGain (s.gainDb) * (s.phaseInvert ? -1 : 1);
    const double drive = kBaseDrive * s.color;

    const int warm = (int) fs, n = (int) fs;  // 1 s settle, 1 s measure
    std::vector<double> y ((size_t) n);
    for (int i = 0; i < warm + n; ++i)
    {
        const double x = amp * std::sin (2 * kPi * freq * i / fs);
        const double o = ch.process (x, c, gain, drive, dbToGain (s.trimDb), s.eqIn);
        if (i >= warm) y[(size_t) (i - warm)] = o;
    }

    auto mag = [&] (double f)
    {
        std::complex<double> acc = 0;
        for (int i = 0; i < n; ++i)
            acc += y[(size_t) i] * std::polar (1.0, -2 * kPi * f * i / fs);
        return std::abs (acc) * 2.0 / n;
    };

    const double f1 = mag (freq);
    double h = 0;
    for (int k = 2; k <= 10 && k * freq < fs / 2; ++k) { const double m = mag (k * freq); h += m * m; }
    return { 20 * std::log10 (f1 / amp), 100.0 * std::sqrt (h) / f1 };
}

static Settings defaults()
{
    Settings s;
    decodeGain (13, s.gainDb, s.color);  // MIC 50
    return s;
}

int main()
{
    // --- THD against the published spec (0 dBFS = +18 dBu) ------------------------
    for (double lvl : { -18.0, -6.0, 0.0, 2.0, 8.0 })
    {
        Settings s = defaults(); decodeGain (2, s.gainDb, s.color);  // LINE 0
        auto r = runSine (s, 1000.0, dbToGain (lvl));
        std::printf ("LINE 0, 1 kHz @ %+5.1f dBFS: gain %+6.2f dB, THD %.3f %%\n", lvl, r.fundDb, r.thdPct);
    }
    {
        Settings s = defaults(); decodeGain (2, s.gainDb, s.color);
        check (std::abs (runSine (defaults(), 1000.0, dbToGain (-18)).fundDb) < 0.1, "MIC 50 is unity gain");
        check (runSine (s, 1000.0, dbToGain (2)).thdPct < 0.08, "THD < 0.07-0.08% at +20 dBu (spec)");
        const double clip = runSine (s, 1000.0, dbToGain (8)).thdPct;
        check (clip > 1.0 && clip < 8.0, "saturates around the +26 dBu maximum output");
    }

    // More gain = more colour
    {
        Settings a = defaults(); decodeGain (7, a.gainDb, a.color);  a.trimDb = -a.gainDb;   // MIC 20
        Settings b = defaults(); decodeGain (19, b.gainDb, b.color); b.trimDb = -b.gainDb;   // MIC 80
        auto ra = runSine (a, 1000.0, dbToGain (-30));
        auto rb = runSine (b, 1000.0, dbToGain (-30));
        std::printf ("MIC 20 THD %.3f %%, MIC 80 THD %.3f %%  (input -30 dBFS, trim compensated)\n", ra.thdPct, rb.thdPct);
        check (rb.thdPct > ra.thdPct * 2, "MIC 80 is much more saturated than MIC 20");
    }

    // Low frequencies saturate more (transformer)
    {
        auto lo = runSine (defaults(), 40.0, dbToGain (2));
        auto mid = runSine (defaults(), 1000.0, dbToGain (2));
        std::printf ("THD @+2 dBFS: 40 Hz %.3f %%, 1 kHz %.3f %%\n", lo.thdPct, mid.thdPct);
        check (lo.thdPct > mid.thdPct, "transformer adds more distortion in the lows");
    }

    // --- EQ responses (measured at low level, so they are ~linear) ----------------------
    const double small = dbToGain (-40);
    auto resp = [&] (Settings s, double f) { return runSine (s, f, small).fundDb; };
    {
        Settings s = defaults(); s.highDb = 16;
        const double g = resp (s, 16000) - resp (defaults(), 16000);
        std::printf ("High +16 @16 kHz: %+.2f dB\n", g);
        check (g > 10 && g < 17, "high shelf boosts");
    }
    {
        Settings s = defaults(); s.midHz = 1600; s.midDb = 18;
        const double g = resp (s, 1600) - resp (defaults(), 1600);
        std::printf ("Mid +18 @1.6 kHz: %+.2f dB\n", g);
        check (std::abs (g - 18) < 1.0, "mid peak gain");
    }
    {
        Settings s = defaults(); s.lowHz = 60; s.lowDb = 16;
        const double g30 = resp (s, 30) - resp (defaults(), 30);
        const double g300 = resp (s, 300) - resp (defaults(), 300);
        std::printf ("Low +16 @60 Hz shelf: 30 Hz %+.2f dB, 300 Hz %+.2f dB\n", g30, g300);
        check (g30 > 12 && std::abs (g300) < 2.5, "low shelf boosts lows only");
    }
    {
        Settings s = defaults(); s.hpfHz = 160;
        const double g40 = resp (s, 40) - resp (defaults(), 40);
        const double g1k = resp (s, 1000) - resp (defaults(), 1000);
        std::printf ("HPF 160: 40 Hz %+.2f dB, 1 kHz %+.2f dB\n", g40, g1k);
        check (g40 < -30 && std::abs (g1k) < 0.2, "18 dB/oct high-pass");
    }
    {
        Settings s = defaults(); s.midDb = 18; s.highDb = 16; s.eqIn = false;
        const double g = resp (s, 1600) - resp (defaults(), 1600);
        check (std::abs (g) < 0.05, "EQ IN off bypasses the EQ");
    }
    {
        // flat response with everything at zero
        double mx = 0;
        for (double f : { 20.0, 50.0, 100.0, 1000.0, 5000.0, 10000.0, 20000.0 })
            mx = std::max (mx, std::abs (resp (defaults(), f)));
        std::printf ("Flat setting: max deviation 20 Hz-20 kHz %.2f dB\n", mx);
        check (mx < 0.5, "within +/-0.5 dB 20 Hz-20 kHz (spec) response with EQ at zero");
    }

    std::printf ("\n%s (%d failures)\n", failures ? "FAILED" : "ALL PASSED", failures);
    return failures ? 1 : 0;
}
