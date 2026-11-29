// Measurement CLI for the Ruby 73 DSP (used by tools/analyze.py).
//   measure ir  [key=value ...]            -> impulse response (small level), one sample per line
//   measure thd <freq> <dBFS> [key=value]  -> "thd_pct h2_db h3_db ... h7_db gain_db" (harmonics relative to fundamental)
// keys: gain(index 0..19) trim hpf low lowdb mid middb highdb eq(0/1) imp(0/1)
#include "dsp/Ruby73DSP.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <complex>

using namespace ruby73;
static constexpr double fs = 192000.0;

static Settings parse (int argc, char** argv, int first)
{
    Settings s; int gainIndex = 13;
    for (int i = first; i < argc; ++i)
    {
        std::string a = argv[i]; auto eq = a.find ('='); if (eq == std::string::npos) continue;
        std::string k = a.substr (0, eq); double v = std::atof (a.c_str() + eq + 1);
        if (k == "gain") gainIndex = (int) v;
        else if (k == "trim") s.trimDb = v;
        else if (k == "hpf") s.hpfHz = v;
        else if (k == "low") s.lowHz = v;
        else if (k == "lowdb") s.lowDb = v;
        else if (k == "mid") s.midHz = v;
        else if (k == "middb") s.midDb = v;
        else if (k == "highdb") s.highDb = v;
        else if (k == "eq") s.eqIn = v > 0.5;
        else if (k == "imp") s.impedanceHigh = v > 0.5;
    }
    decodeGain (gainIndex, s.gainDb, s.color);
    return s;
}

struct Runner
{
    Settings s; Channel ch; SharedCoeffs c;
    explicit Runner (Settings st) : s (st) { ch.prepare (fs); c = makeCoeffs (s, fs); }
    double operator() (double x)
    {
        return ch.process (x, c, dbToGain (s.gainDb), kBaseDrive * s.color, dbToGain (s.trimDb), s.eqIn);
    }
};

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    if (std::strcmp (argv[1], "ir") == 0)
    {
        Runner r (parse (argc, argv, 2));
        const double amp = 1e-4;  // tiny impulse: the nonlinear stages stay linear
        const int n = 1 << 17;
        for (int i = 0; i < n; ++i)
            std::printf ("%.12g\n", r (i == 0 ? amp : 0.0) / amp);
        return 0;
    }
    if (std::strcmp (argv[1], "thd") == 0 && argc >= 4)
    {
        const double f = std::atof (argv[2]), amp = dbToGain (std::atof (argv[3]));
        Runner r (parse (argc, argv, 4));
        const int warm = (int) fs / 2;
        const int n = (int) (fs / f) * (int) std::max (4.0, f / 5.0);  // whole number of cycles
        std::vector<double> y ((size_t) n);
        for (int i = 0; i < warm + n; ++i)
        {
            const double o = r (amp * std::sin (2 * kPi * f * i / fs));
            if (i >= warm) y[(size_t) (i - warm)] = o;
        }
        auto mag = [&] (double hf)
        {
            std::complex<double> acc = 0;
            for (int i = 0; i < n; ++i) acc += y[(size_t) i] * std::polar (1.0, -2 * kPi * hf * (i + warm) / fs);
            return std::abs (acc) * 2.0 / n;
        };
        const double f1 = mag (f); double h = 0; double hd[8] = {};
        for (int k = 2; k <= 7; ++k) { hd[k] = mag (k * f); h += hd[k] * hd[k]; }
        std::printf ("%.6f", 100.0 * std::sqrt (h) / f1);
        for (int k = 2; k <= 7; ++k) std::printf (" %.2f", 20 * std::log10 (hd[k] / f1 + 1e-12));
        std::printf (" %.3f\n", 20 * std::log10 (f1 / amp));
        return 0;
    }
    return 1;
}
