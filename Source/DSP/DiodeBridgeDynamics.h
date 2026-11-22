// thisismade  Diode Bridge Compressor / Limiter
// Pure C++ DSP core modelled on the behaviour of the classic 33609 topology:
//
//   in -> input transformer -> [feedback diode-bridge COMPRESSOR] -> make-up gain
//      -> [LIMITER] -> output transformer -> out
//
// * Compressor: feedback detector (sidechain taken from the gain-cell output),
//   ratio 1.5:1 .. 6:1 with a wide soft knee (full ratio is only reached ~5 dB
//   above threshold), attack fast 3 ms / slow 6 ms (slow also adds a 100 Hz
//   first-order high-pass in the sidechain), recovery 100/400/800/1500 ms,
//   a1 (100 ms / 2 s) and a2 (50 ms / 5 s) program-dependent.
// * Limiter: very high ratio, attack fast 2 ms / slow 4 ms, recovery
//   50/100/200/800 ms, a1, a2.
// * Diode bridge adds a little even-order distortion that rises with gain
//   reduction; transformers add low-frequency weighted soft saturation.
// * Thresholds are in dBu, mapped through a calibration (0 dBFS = +N dBu).
// * Auto Gain (not on the hardware): slow loudness match of output to input.
//   Input and output RMS are measured over 400 ms; their dB difference is
//   averaged over ~2 s and applied as a clean trim after the output
//   transformer. Averaging in dB settles equally fast after any settings change. Short-term dynamics (the
//   compression itself) are kept, only the average level is matched. Below a
//   -60 dBFS gate the correction is held, so fades and silence don't pump.
//
// No framework dependencies so it can be unit tested on its own.

#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace db33
{

// ---------------------------------------------------------------- tables
// These are the stepped switch positions shown on the panel.
struct Tables
{
    static constexpr int numLimitThresh = 12;   // +4 .. +15 dBu, 1 dB steps
    static float limitThresh (int i) { return 4.0f + (float) i; }

    static constexpr int numCompThresh = 16;    // -20 .. +10 dBu, 2 dB steps
    static float compThresh (int i) { return -20.0f + 2.0f * (float) i; }

    static constexpr int numRatios = 5;
    static float ratio (int i) { static const float r[] { 1.5f, 2.0f, 3.0f, 4.0f, 6.0f }; return r[std::clamp (i, 0, 4)]; }

    // Feedback loop gain per ratio step. Nominally (ratio - 1); trimmed so the
    // measured 10 dB-step ratio (detector ripple included) matches the legend.
    static float feedbackK (int i) { static const float k[] { 0.5f, 1.0f, 2.0f, 3.0f, 5.0f };
                                     static const float trim[] { 1.02f, 1.04f, 1.14f, 1.36f, 1.93f };
                                     const int j = std::clamp (i, 0, 4); return k[j] * trim[j]; }

    static constexpr int numMakeup = 11;        // 0 .. 20 dB, 2 dB steps
    static float makeup (int i) { return 2.0f * (float) i; }

    // Recovery: index 0-3 fixed (ms), 4 = a1, 5 = a2
    static constexpr int numRecovery = 6;
    static float limitRecoveryMs (int i) { static const float r[] { 50.f, 100.f, 200.f, 800.f }; return r[std::clamp (i, 0, 3)]; }
    static float compRecoveryMs  (int i) { static const float r[] { 100.f, 400.f, 800.f, 1500.f }; return r[std::clamp (i, 0, 3)]; }
};

struct ChannelSettings
{
    bool  bypass         = false;   // hard bypass of the whole channel

    bool  limitIn        = false;
    int   limitThreshIdx = 6;       // +10 dBu
    int   limitRecIdx    = 1;       // 100 ms
    bool  limitSlow      = false;   // false = fast 2 ms, true = slow 4 ms

    bool  compIn         = true;
    int   compThreshIdx  = 8;       // -4 dBu
    int   ratioIdx       = 1;       // 2:1
    int   compRecIdx     = 4;       // a1
    bool  compSlow       = false;   // false = fast 3 ms, true = slow 6 ms + 100 Hz SC HPF
    int   makeupIdx      = 0;       // 0 dB
};

// ---------------------------------------------------------------- helpers
inline float coefFromMs (float ms, double fs)
{
    return 1.0f - (float) std::exp (-1.0 / (std::max (0.01, (double) ms) * 0.001 * fs));
}

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// Soft-knee overshoot, knee width W dB centred on 0.
inline float kneeOver (float over, float W)
{
    const float h = 0.5f * W;
    if (over <= -h) return 0.0f;
    if (over >=  h) return over;
    const float t = over + h;
    return t * t / (2.0f * W);
}

// One-pole filter used for sidechain HPF / transformer band split / DC block.
struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void setLowpass (float hz, double fs) { a = 1.0f - (float) std::exp (-2.0 * 3.14159265358979 * hz / fs); }
    void reset() { z = 0.0f; }
    float lp (float x) { z += a * (x - z); return z; }
    float hp (float x) { return x - lp (x); }
};

// Full-wave peak rectifier (instant charge, ~5 ms bleed). Removes most of the
// per-cycle ripple before the attack/recovery time constants.
struct PeakRectifier
{
    float decay = 0.99f, z = 0.0f;
    void prepare (double fs) { decay = (float) std::exp (-1.0 / (0.005 * fs)); z = 0.0f; }
    float process (float x) { z = std::max (std::fabs (x), z * decay); return z; }
};

// Gain-reduction envelope (dB, >= 0) with optional program-dependent
// dual time-constant release (a1 / a2).
struct GrEnvelope
{
    float att = 0, relFast = 0, relSlow = 0, slowCharge = 0;
    bool  autoMode = false;
    float fast = 0, slow = 0;

    void reset() { fast = slow = 0; }

    float process (float target)
    {
        fast += (target > fast ? att : relFast) * (target - fast);
        if (! autoMode)
            return fast;
        // The "slow" capacitor only charges on sustained material; transients
        // are carried by the fast path and therefore recover quickly.
        slow += (target > slow ? slowCharge : relSlow) * (target - slow);
        return std::max (fast, slow);
    }
};

// Transformer colour: LF-weighted saturation + gentle overall soft clip,
// working in volts (peak).
struct Transformer
{
    OnePole split;
    float lfSat = 14.0f;        // volts where LF band starts to bend
    float clip  = 34.0f;       // ~ +26 dBu peak clip region

    void prepare (double fs) { split.setLowpass (120.0f, fs); split.reset(); }

    static float soft (float x, float k) { return k * std::tanh (x / k); }

    float process (float v)
    {
        const float lo = split.lp (v);
        const float hi = v - lo;
        // LF band bends earlier (core saturation is frequency dependent)
        const float loS = soft (lo, lfSat * 2.2f);
        return soft (hi + loS, clip * 2.0f);
    }
};

// ---------------------------------------------------------------- main DSP
class DiodeBridgeDynamics
{
public:
    static constexpr int maxCh = 2;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int c = 0; c < maxCh; ++c)
        {
            auto& s = st[c];
            s.compEnv.reset(); s.limEnv.reset();
            s.compRect.prepare (fs); s.limRect.prepare (fs);
            s.scHpf.setLowpass (100.0f, fs); s.scHpf.reset();
            s.dcBlock.setLowpass (5.0f, fs);  s.dcBlock.reset();
            s.inTx.prepare (fs); s.outTx.prepare (fs);
            s.fbSample = 0.0f;
            s.makeupLin = dbToGain (Tables::makeup (settings[c].makeupIdx));
            s.grComp = s.grLim = 0.0f;
            s.inPow = s.outPow = 0.0f; s.agDb = 0.0f;
        }
        linkComp.reset(); linkLim.reset();
        makeupSmooth = coefFromMs (20.0f, fs);
        rmsCoef      = coefFromMs (400.0f, fs);
        agCoef       = coefFromMs (2000.0f, fs);
        agBypassCoef = coefFromMs (30.0f, fs);
        updateCoefs();
    }

    void setCalibration (float dBuAt0dBFS) { calibration = dBuAt0dBFS; }
    void setLink (bool shouldLink) { link = shouldLink; }
    void setAutoGain (bool on) { autoGain = on; }
    // Current auto-gain correction in dB (0 when off).
    float getAutoGainDb (int ch) const { return autoGain ? st[ch].agDb : 0.0f; }
    void setChannel (int ch, const ChannelSettings& s) { settings[std::clamp (ch, 0, maxCh - 1)] = s; updateCoefs(); }
    const ChannelSettings& getChannel (int ch) const { return settings[ch]; }

    // Current gain reduction in dB (positive numbers).
    float getCompGR (int ch) const { return st[ch].grComp; }
    float getLimGR  (int ch) const { return st[ch].grLim; }

    // In-place processing. numChannels 1 or 2.
    void process (float* const* io, int numChannels, int numSamples)
    {
        numChannels = std::min (numChannels, maxCh);
        const bool doLink = link && numChannels == 2;

        // volts (peak) per full-scale unit: 0 dBFS sine = calibration dBu rms
        const float vPerFs = 0.7746f * std::sqrt (2.0f) * dbToGain (calibration);
        const float fsPerV = 1.0f / vPerFs;

        for (int n = 0; n < numSamples; ++n)
        {
            float v[maxCh] {}, dry[maxCh] {}, compTarget[maxCh] {}, limTarget[maxCh] {};

            // ---- input transformer and compressor detector (feedback)
            for (int c = 0; c < numChannels; ++c)
            {
                auto& s = st[c]; const auto& p = settings[c];
                dry[c] = io[c][n];
                v[c] = s.inTx.process (dry[c] * vPerFs);

                float sc = s.fbSample;                         // gain-cell output, previous sample
                if (p.compSlow) sc = s.scHpf.hp (sc);
                const float lvl = levelDbu (sc);
                const float k = Tables::feedbackK (p.ratioIdx);
                compTarget[c] = p.compIn && ! p.bypass
                                  ? k * kneeOver (lvl - Tables::compThresh (p.compThreshIdx), 10.0f)
                                  : 0.0f;
            }

            float grC[maxCh] {};
            if (doLink)
            {
                const float g = linkComp.process (std::max (compTarget[0], compTarget[1]));
                grC[0] = grC[1] = g;
            }
            else
                for (int c = 0; c < numChannels; ++c) grC[c] = st[c].compEnv.process (compTarget[c]);

            // ---- diode-bridge gain cell + make-up gain, then limiter detector
            for (int c = 0; c < numChannels; ++c)
            {
                auto& s = st[c]; const auto& p = settings[c];
                float y = v[c] * dbToGain (-grC[c]);

                // Diode bridge: even-order products rising with gain reduction
                const float a2 = 0.0160f * std::min (grC[c], 20.0f) / 20.0f;
                y = s.dcBlock.hp (y + a2 * y * std::fabs (y) * 0.5f + a2 * y * y);

                s.fbSample = y;

                const float targetMk = dbToGain (p.compIn ? Tables::makeup (p.makeupIdx) : 0.0f);
                s.makeupLin += makeupSmooth * (targetMk - s.makeupLin);
                y *= s.makeupLin;
                v[c] = y;

                // Feed-forward high-ratio limiter detector
                const float over = levelDbu (s.limRect.process (y)) - Tables::limitThresh (p.limitThreshIdx);
                limTarget[c] = p.limitIn && ! p.bypass ? kneeOver (over, 0.5f) : 0.0f;
                s.grComp = grC[c];
            }

            float grL[maxCh] {};
            if (doLink)
            {
                const float g = linkLim.process (std::max (limTarget[0], limTarget[1]));
                grL[0] = grL[1] = g;
            }
            else
                for (int c = 0; c < numChannels; ++c) grL[c] = st[c].limEnv.process (limTarget[c]);

            // ---- limiter gain, output transformer
            float wet[maxCh] {};
            for (int c = 0; c < numChannels; ++c)
            {
                auto& s = st[c];
                s.grLim = grL[c];
                wet[c] = s.outTx.process (v[c] * dbToGain (-grL[c])) * fsPerV;
                s.inPow  += rmsCoef * (dry[c] * dry[c] - s.inPow);
                s.outPow += rmsCoef * (wet[c] * wet[c] - s.outPow);
            }

            // ---- auto gain: match long-term output level to input level
            if (doLink)
            {
                // stereo-summed so the image never shifts
                const float t = autoGainTarget (st[0].inPow + st[1].inPow, st[0].outPow + st[1].outPow, st[0].agDb);
                st[0].agDb += agCoef * (t - st[0].agDb);
                st[1].agDb = st[0].agDb;
            }
            else
                for (int c = 0; c < numChannels; ++c)
                {
                    const float t = autoGainTarget (st[c].inPow, st[c].outPow, st[c].agDb);
                    st[c].agDb += agCoef * (t - st[c].agDb);
                }

            for (int c = 0; c < numChannels; ++c)
            {
                auto& s = st[c];
                // smooth on/off so toggling the switch never clicks
                const float want = autoGain && ! settings[c].bypass ? 1.0f : 0.0f;
                s.agMix += agBypassCoef * (want - s.agMix);
                const float trim = dbToGain (s.agMix * s.agDb);
                io[c][n] = settings[c].bypass ? dry[c] : wet[c] * trim;
            }
        }
    }

private:
    struct State
    {
        GrEnvelope compEnv, limEnv;
        PeakRectifier compRect, limRect;
        OnePole scHpf, dcBlock;
        Transformer inTx, outTx;
        float fbSample = 0, makeupLin = 1, grComp = 0, grLim = 0;
        float inPow = 0, outPow = 0, agDb = 0, agMix = 0;   // auto gain
    };

    // Correction that brings output RMS to input RMS, limited to +-24 dB.
    // Below the gate (or with nothing measured yet) the current value is held.
    static float autoGainTarget (float inPow, float outPow, float current)
    {
        constexpr float gate = 1.0e-6f;          // -60 dBFS
        if (inPow < gate || outPow < 1.0e-9f) return current;
        return std::clamp (10.0f * std::log10 (inPow / outPow), -24.0f, 24.0f);
    }

    // Peak-reading detector expressed as the equivalent sine rms in dBu,
    // so thresholds read like the hardware legend.
    static float levelDbu (float volts)
    {
        const float a = std::fabs (volts) * 0.70710678f / 0.7746f;
        return 20.0f * std::log10 (std::max (a, 1.0e-6f));
    }

    static void configure (GrEnvelope& e, float attMs, int recIdx, bool isLimiter, double fs)
    {
        e.att = coefFromMs (attMs, fs);
        if (recIdx < 4)
        {
            e.autoMode = false;
            e.relFast = coefFromMs (isLimiter ? Tables::limitRecoveryMs (recIdx)
                                              : Tables::compRecoveryMs (recIdx), fs);
        }
        else
        {
            e.autoMode = true;
            const bool a1 = recIdx == 4;
            e.relFast    = coefFromMs (a1 ? 100.0f : 50.0f, fs);
            e.relSlow    = coefFromMs (a1 ? 2000.0f : 5000.0f, fs);
            e.slowCharge = coefFromMs (a1 ? 400.0f : 600.0f, fs);
        }
    }

    void updateCoefs()
    {
        if (fs <= 0) return;
        for (int c = 0; c < maxCh; ++c)
        {
            const auto& p = settings[c];
            configure (st[c].compEnv, p.compSlow ? 6.0f : 3.0f, p.compRecIdx, false, fs);
            configure (st[c].limEnv,  p.limitSlow ? 4.0f : 2.0f, p.limitRecIdx, true, fs);
        }
        // Linked: channel A's settings drive the shared sidechain.
        configure (linkComp, settings[0].compSlow ? 6.0f : 3.0f, settings[0].compRecIdx, false, fs);
        configure (linkLim,  settings[0].limitSlow ? 4.0f : 2.0f, settings[0].limitRecIdx, true, fs);
    }

    double fs = 0;
    float calibration = 18.0f;
    bool link = true;
    bool autoGain = false;
    float rmsCoef = 0, agCoef = 0, agBypassCoef = 0;
    float makeupSmooth = 0.01f;
    std::array<ChannelSettings, maxCh> settings {};
    std::array<State, maxCh> st {};
    GrEnvelope linkComp, linkLim;
};

} // namespace db33
