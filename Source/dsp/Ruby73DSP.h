// Ruby 73 - Class A mic preamp / EQ emulation, inspired by the classic
// British 1073-style channel module.
//
// This file is plain C++ (no JUCE) so it can be unit-tested on any platform.
// All processing runs in double precision at the *oversampled* rate: the
// plugin wraps it with a 4x oversampler so the nonlinear stages stay alias-free.
//
// Signal flow (mirrors the hardware):
//   polarity -> gain switch -> input transformer -> class A amp stages
//   -> high-pass filter -> EQ (low shelf, mid peak, high shelf)
//   -> class A output amp -> output transformer -> output trim

#pragma once

#include <array>
#include <cmath>
#include <algorithm>

namespace ruby73
{
constexpr double kPi = 3.14159265358979323846;

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

// Calibration (see docs/medicoes.md). Assumes 0 dBFS = +18 dBu, so the published
// +20 dBu test level is +2 dBFS and the +26 dBu maximum output is +8 dBFS.
constexpr double kBaseDrive = 0.33;     // mic/line amp, 1 / clip level
constexpr double kOutputDrive = 0.25;   // output amp
constexpr double kInXfmrDrive = 0.10;   // input transformer core
constexpr double kOutXfmrDrive = 0.09;  // output transformer core


//==============================================================================
// Biquad (Transposed Direct Form II), RBJ cookbook designs.
struct BiquadCoeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static BiquadCoeffs identity() { return {}; }

    static BiquadCoeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        BiquadCoeffs c;
        c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0;
        c.a1 = a1 / a0; c.a2 = a2 / a0;
        return c;
    }

    static BiquadCoeffs highPass (double fs, double f, double q)
    {
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        return normalise ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al);
    }

    static BiquadCoeffs highPass1 (double fs, double f)
    {
        const double k = std::tan (kPi * f / fs);
        return normalise (1, -1, 0, 1 + k, k - 1, 0);
    }

    static BiquadCoeffs lowPass1 (double fs, double f)
    {
        const double k = std::tan (kPi * f / fs);
        return normalise (k, k, 0, 1 + k, k - 1, 0);
    }

    static BiquadCoeffs peak (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        return normalise (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
    }

    static BiquadCoeffs lowShelf (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        const double sA = 2.0 * std::sqrt (A) * al;
        return normalise (A * ((A + 1) - (A - 1) * cw + sA),
                          2 * A * ((A - 1) - (A + 1) * cw),
                          A * ((A + 1) - (A - 1) * cw - sA),
                          (A + 1) + (A - 1) * cw + sA,
                          -2 * ((A - 1) + (A + 1) * cw),
                          (A + 1) + (A - 1) * cw - sA);
    }

    static BiquadCoeffs highShelf (double fs, double f, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / fs, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
        const double sA = 2.0 * std::sqrt (A) * al;
        return normalise (A * ((A + 1) + (A - 1) * cw + sA),
                          -2 * A * ((A - 1) + (A + 1) * cw),
                          A * ((A + 1) + (A - 1) * cw - sA),
                          (A + 1) - (A - 1) * cw + sA,
                          2 * ((A - 1) - (A + 1) * cw),
                          (A + 1) - (A - 1) * cw - sA);
    }
};

struct Biquad
{
    double z1 = 0, z2 = 0;

    inline double process (const BiquadCoeffs& c, double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0; }
};

//==============================================================================
// Nonlinear building blocks

// Single-ended class A amplifier stage. Practically linear at normal levels and
// runs into its supply rails with a smooth knee when pushed (like the discrete
// amps in the original, which clip at about +26 dBu). The rails are asymmetric,
// as in a single-ended class A stage, so the harmonics are mostly 2nd + 3rd.
// 'drive' = 1 / clip level (the input level where the stage saturates).
// Unity slope at the origin so the small-signal gain is not affected.
inline double classA (double x, double drive) noexcept
{
    constexpr double knee = 8.0;     // higher = harder knee
    constexpr double negRail = 0.8;  // negative side clips earlier (asymmetry)
    constexpr double even = 0.0015;  // small residual 2nd harmonic at all levels
    const double u = x * drive;
    const double r = u >= 0.0 ? u : u / negRail;
    const double y = u / std::pow (1.0 + std::pow (std::abs (r), knee), 1.0 / knee);
    return (y + even * y * y) / drive;
}

// Transformer core saturation: the low band (where core flux is highest)
// is saturated, the rest passes linearly. Gives the thick, slightly compressed
// low end typical of these transformers.
struct Transformer
{
    BiquadCoeffs lp;
    Biquad lpState;
    double drive = 0.3;

    void setup (double fs, double cornerHz, double newDrive)
    {
        lp = BiquadCoeffs::lowPass1 (fs, cornerHz);
        drive = newDrive;
    }

    inline double process (double x) noexcept
    {
        const double low = lpState.process (lp, x);
        const double high = x - low;
        const double l = low * drive;
        // soft symmetric saturation with a touch of even-order (hysteresis-like) asymmetry
        const double sat = (l / std::sqrt (1.0 + l * l)) + 0.03 * (l * l) / (1.0 + l * l);
        return high + sat / drive;
    }

    void reset() noexcept { lpState.reset(); }
};

//==============================================================================
// Control values, already decoded from the plugin parameters.
struct Settings
{
    double gainDb = 0.0;     // gain applied by the gain switch
    double color = 1.0;      // how hard the amp stages work (depends on gain range)
    double trimDb = 0.0;
    double hpfHz = 0.0;      // 0 = off
    double lowHz = 110.0;    // 0 = off
    double lowDb = 0.0;
    double midHz = 1600.0;
    double midDb = 0.0;
    double highDb = 0.0;
    bool eqIn = true;
    bool phaseInvert = false;
    bool impedanceHigh = true;
};

// Coefficients shared by all channels (stereo linked).
struct SharedCoeffs
{
    BiquadCoeffs hpf1, hpf2, low, mid, high, impedance, dcBlock, outLp;
    bool hpfOn = false, lowOn = true;
};

class Channel
{
public:
    void prepare (double fs)
    {
        inXfmr.setup (fs, 140.0, kInXfmrDrive);
        outXfmr.setup (fs, 90.0, kOutXfmrDrive);
        reset();
    }

    void reset()
    {
        inXfmr.reset(); outXfmr.reset();
        for (auto* b : { &hpf1, &hpf2, &low, &mid, &high, &imp, &dc1, &dc2, &outLp })
            b->reset();
    }

    // gain/trim/drive are smoothed per sample by the caller
    inline double process (double x, const SharedCoeffs& c, double gain, double drive,
                           double trim, bool eqIn) noexcept
    {
        x *= gain;

        // Input (mic) transformer
        x = inXfmr.process (x);
        x = imp.process (c.impedance, x);

        // Class A mic/line amplifier
        x = classA (x, drive);
        x = dc1.process (c.dcBlock, x);

        // 18 dB/oct high-pass
        if (c.hpfOn)
        {
            x = hpf1.process (c.hpf1, x);
            x = hpf2.process (c.hpf2, x);
        }

        if (eqIn)
        {
            if (c.lowOn) x = low.process (c.low, x);
            x = mid.process (c.mid, x);
            x = high.process (c.high, x);
        }

        // Class A output amplifier + output transformer
        x = classA (x, kOutputDrive);
        x = outXfmr.process (x);
        x = dc2.process (c.dcBlock, x);
        x = outLp.process (c.outLp, x);   // gentle transformer HF roll-off

        return x * trim;
    }

private:
    Transformer inXfmr, outXfmr;
    Biquad hpf1, hpf2, low, mid, high, imp, dc1, dc2, outLp;
};

//==============================================================================
// Builds the shared coefficient set from settings.
inline SharedCoeffs makeCoeffs (const Settings& s, double fs)
{
    SharedCoeffs c;

    c.hpfOn = s.hpfHz > 0.0;
    if (c.hpfOn)
    {
        // 3rd-order Butterworth = 1st-order section + 2nd-order section with Q = 1
        c.hpf1 = BiquadCoeffs::highPass1 (fs, s.hpfHz);
        c.hpf2 = BiquadCoeffs::highPass (fs, s.hpfHz, 1.0);
    }

    c.lowOn = s.lowHz > 0.0;
    if (c.lowOn)
        // Q above 0.707 reproduces the characteristic overshoot of the
        // inductor-based low shelf (bump below, small dip above when boosting).
        c.low = BiquadCoeffs::lowShelf (fs, s.lowHz, 1.05, s.lowDb);

    // Mid bell gets slightly narrower with more gain, like the inductor network.
    const double midQ = 0.9 + 0.025 * std::abs (s.midDb);
    c.mid = BiquadCoeffs::peak (fs, s.midHz, midQ, s.midDb);

    c.high = BiquadCoeffs::highShelf (fs, 12000.0, 0.6, s.highDb);

    // Input impedance: 300 ohm (LO) is slightly darker/thicker, 1200 ohm (HI) a bit more open.
    c.impedance = s.impedanceHigh ? BiquadCoeffs::highShelf (fs, 9000.0, 0.5, 0.3)
                                  : BiquadCoeffs::highShelf (fs, 6000.0, 0.5, -1.2);

    c.dcBlock = BiquadCoeffs::highPass1 (fs, 3.0);
    c.outLp = BiquadCoeffs::lowPass1 (fs, std::min (60000.0, fs * 0.45));
    return c;
}

//==============================================================================
// Gain switch: 7 LINE positions followed by 13 MIC positions, in the order
// they appear on the hardware knob.
struct GainStep
{
    const char* label;
    bool mic;
    int value;  // dB as engraved on the panel
};

inline constexpr std::array<GainStep, 20> kGainSteps {{
    { "LINE -10", false, -10 }, { "LINE -5", false, -5 }, { "LINE 0", false, 0 },
    { "LINE +5", false, 5 },    { "LINE +10", false, 10 }, { "LINE +15", false, 15 },
    { "LINE +20", false, 20 },
    { "MIC 20", true, 20 }, { "MIC 25", true, 25 }, { "MIC 30", true, 30 }, { "MIC 35", true, 35 },
    { "MIC 40", true, 40 }, { "MIC 45", true, 45 }, { "MIC 50", true, 50 }, { "MIC 55", true, 55 },
    { "MIC 60", true, 60 }, { "MIC 65", true, 65 }, { "MIC 70", true, 70 }, { "MIC 75", true, 75 },
    { "MIC 80", true, 80 },
}};

// Digital audio is already at line level, so MIC positions are calibrated as if the
// source were a mic signal 50 dB below line level: MIC 50 = unity gain.
// Higher MIC positions also make the amp stages work harder (more colour), as on the hardware
// where more gain stages are switched in.
inline void decodeGain (int index, double& gainDb, double& color)
{
    const auto& g = kGainSteps[(size_t) std::clamp (index, 0, (int) kGainSteps.size() - 1)];
    if (g.mic)
    {
        gainDb = g.value - 50.0;
        color = 1.0 + (g.value - 20.0) / 60.0 * 0.5;  // 1.0 .. 1.5 (less headroom with all stages in)
    }
    else
    {
        gainDb = g.value;
        color = 1.0;
    }
}

inline constexpr std::array<double, 5> kHpfHz { 0.0, 50.0, 80.0, 160.0, 300.0 };
inline constexpr std::array<double, 5> kLowHz { 0.0, 35.0, 60.0, 110.0, 220.0 };
inline constexpr std::array<double, 6> kMidHz { 360.0, 700.0, 1600.0, 3200.0, 4800.0, 7200.0 };

} // namespace ruby73
