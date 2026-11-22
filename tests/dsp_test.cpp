// Offline checks of the DSP core: static curves, timing, distortion.
// Build: g++ -O2 -std=c++17 -I../Source tests/dsp_test.cpp -o dsp_test
#include "DSP/DiodeBridgeDynamics.h"
#include <cstdio>
#include <vector>
#include <cmath>
#ifndef M_PI
 #define M_PI 3.14159265358979323846   // not defined by MSVC
#endif

using namespace db33;
static const double fs = 48000.0;
static const float cal = 18.0f;

static float dBuToFs (float dbu) { return std::pow (10.0f, (dbu - cal) / 20.0f); }

struct Run { std::vector<float> l, r; };

static Run sine (DiodeBridgeDynamics& d, float dbu, float hz, double seconds)
{
    Run out; const int N = (int) (seconds * fs);
    out.l.resize (N); out.r.resize (N);
    const float a = dBuToFs (dbu);
    for (int i = 0; i < N; ++i) out.l[i] = out.r[i] = a * std::sin (2 * M_PI * hz * i / fs);
    float* io[2] { out.l.data(), out.r.data() };
    for (int i = 0; i < N; i += 256) { float* b[2] { io[0] + i, io[1] + i }; d.process (b, 2, std::min (256, N - i)); }
    return out;
}

static float rmsDbu (const std::vector<float>& x, int from)
{
    double s = 0; int n = 0;
    for (int i = from; i < (int) x.size(); ++i) { s += x[i] * x[i]; ++n; }
    const double rmsFs = std::sqrt (s / n);
    return (float) (20 * std::log10 (rmsFs * std::sqrt (2.0)) + cal);
}

// THD via single-bin DFT for harmonics 2..7
static float thd (const std::vector<float>& x, float hz, int from)
{
    auto bin = [&] (int h) {
        double re = 0, im = 0;
        for (int i = from; i < (int) x.size(); ++i) { const double ph = 2 * M_PI * hz * h * i / fs; re += x[i] * cos (ph); im += x[i] * sin (ph); }
        return std::sqrt (re * re + im * im);
    };
    const double f = bin (1); double h = 0;
    for (int k = 2; k <= 7; ++k) { const double b = bin (k); h += b * b; }
    return (float) (100.0 * std::sqrt (h) / f);
}

int main()
{
    std::printf ("== Compressor static curve (thr -10 dBu, fast, 400 ms) ==\n");
    for (int ri = 0; ri < Tables::numRatios; ++ri)
    {
        std::printf ("ratio %.1f:1  ", Tables::ratio (ri));
        for (float in = -20; in <= 10.1f; in += 5)
        {
            DiodeBridgeDynamics d; ChannelSettings s; s.compIn = true; s.limitIn = false;
            s.compThreshIdx = 5; s.ratioIdx = ri; s.compRecIdx = 1;
            d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
            auto r = sine (d, in, 1000, 1.0);
            std::printf ("in %+5.0f->%+6.1f  ", in, rmsDbu (r.l, (int) (0.5 * fs)));
        }
        std::printf ("\n");
    }

    std::printf ("\n== Ratio check, input thr+10 -> thr+20 (thr -20, as in tech handbook) ==\n");
    for (int ri = 0; ri < Tables::numRatios; ++ri)
    {
        float o[2];
        for (int k = 0; k < 2; ++k)
        {
            DiodeBridgeDynamics d; ChannelSettings s; s.compThreshIdx = 0; s.ratioIdx = ri; s.compRecIdx = 0;
            d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
            o[k] = rmsDbu (sine (d, -10.0f + 10 * k, 1000, 1.0).l, (int) (0.5 * fs));
        }
        std::printf ("ratio %.1f:1 -> 10 dB in gives %.2f dB out (effective %.2f:1)\n",
                     Tables::ratio (ri), o[1] - o[0], 10.0f / (o[1] - o[0]));
    }

    std::printf ("\n== Limiter: 10 -> 20 dBu step, thr +10 (spec: <0.1 dB change)==\n");
    {
        float o[2];
        for (int k = 0; k < 2; ++k)
        {
            DiodeBridgeDynamics d; ChannelSettings s; s.compIn = false; s.limitIn = true; s.limitThreshIdx = 6; s.limitRecIdx = 3;
            d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
            o[k] = rmsDbu (sine (d, 10.0f + 10 * k, 1000, 1.0).l, (int) (0.5 * fs));
        }
        std::printf ("out %+.2f -> %+.2f dBu  change %.2f dB\n", o[0], o[1], o[1] - o[0]);
    }

    std::printf ("\n== THD at 1 kHz ==\n");
    {
        DiodeBridgeDynamics d; ChannelSettings s; s.compIn = false; s.limitIn = false;
        d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
        auto r = sine (d, 9, 1000, 1.0);
        std::printf ("comp/limit out, +9 dBu in:         %.3f %%  (hardware spec <0.075%%)\n", thd (r.l, 1000, (int) (0.5 * fs)));
    }
    {
        DiodeBridgeDynamics d; ChannelSettings s; s.compIn = true; s.ratioIdx = 4; s.makeupIdx = 10; s.compRecIdx = 2; s.compThreshIdx = 1;
        d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
        auto r = sine (d, 0, 1000, 1.0);
        std::printf ("comp 6:1, +20 dB gain, thr -18, 0 dBu: %.3f %%  (spec <0.2%%), GR %.1f dB\n", thd (r.l, 1000, (int) (0.5 * fs)), d.getCompGR (0));
    }
    {
        DiodeBridgeDynamics d; ChannelSettings s; s.compIn = false; s.limitIn = true; s.limitThreshIdx = 0; s.limitRecIdx = 3;
        d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
        auto r = sine (d, 17, 1000, 1.0);
        std::printf ("limit, thr +4, +17 dBu in:          %.3f %%  (spec <0.45%%)\n", thd (r.l, 1000, (int) (0.5 * fs)));
    }
    {
        DiodeBridgeDynamics d; ChannelSettings s; s.compIn = false; s.limitIn = false;
        d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
        auto r = sine (d, 18, 40, 2.0);
        std::printf ("colour only, 40 Hz at +18 dBu:      %.3f %%  (transformer LF saturation)\n", thd (r.l, 40, (int) (1.0 * fs)));
    }

    std::printf ("\n== Timing: GR attack/recovery (comp thr -20, 4:1, burst +0 dBu) ==\n");
    for (int rec = 0; rec < 6; ++rec)
    {
        for (int burstMs : { 30, 2000 })
        {
            DiodeBridgeDynamics d; ChannelSettings s; s.compThreshIdx = 0; s.ratioIdx = 3; s.compRecIdx = rec;
            d.setChannel (0, s); d.setChannel (1, s); d.setCalibration (cal); d.prepare (fs);
            const int burst = burstMs * 48, tail = 8 * 48000;
            const float a = dBuToFs (0.0f);
            std::vector<float> L (burst + tail), R;
            for (int i = 0; i < burst; ++i) L[i] = a * std::sin (2 * M_PI * 1000 * i / fs);
            for (int i = burst; i < (int) L.size(); ++i) L[i] = dBuToFs (-40.0f) * std::sin (2 * M_PI * 1000 * i / fs);
            R = L;
            float peak = 0; int t63 = -1; float att90 = -1;
            for (int i = 0; i < (int) L.size(); ++i)
            {
                float* b[2] { &L[i], &R[i] }; d.process (b, 2, 1);
                const float gr = d.getCompGR (0);
                if (i < burst) { if (gr > peak) peak = gr; }
                if (i == burst - 1) peak = gr;
                if (i >= burst && t63 < 0 && gr < peak * 0.368f) t63 = i - burst;
            }
            // attack: time to 90 % of final GR
            {
                DiodeBridgeDynamics d2; d2.setChannel (0, s); d2.setChannel (1, s); d2.setCalibration (cal); d2.prepare (fs);
                std::vector<float> X (48000); for (int i = 0; i < 48000; ++i) X[i] = a * std::sin (2 * M_PI * 1000 * i / fs);
                std::vector<float> g (48000); std::vector<float> Y = X;
                for (int i = 0; i < 48000; ++i) { float* b[2] { &X[i], &Y[i] }; d2.process (b, 2, 1); g[i] = d2.getCompGR (0); }
                for (int i = 0; i < 48000; ++i) if (g[i] > 0.9f * g[47999]) { att90 = i / 48.0f; break; }
            }
            const char* names[] { "100", "400", "800", "1500", "a1", "a2" };
            std::printf ("rec %-4s burst %4d ms: GR %.1f dB, recovery to 37%% in %6.0f ms, attack(90%%) %.1f ms\n",
                         names[rec], burstMs, peak, t63 / 48.0, att90);
        }
    }

    std::printf ("\n== Stereo link: L at +0 dBu, R silent ==\n");
    for (bool lk : { false, true })
    {
        DiodeBridgeDynamics d; ChannelSettings s; s.compThreshIdx = 0; s.ratioIdx = 3;
        d.setChannel (0, s); d.setChannel (1, s); d.setLink (lk); d.setCalibration (cal); d.prepare (fs);
        std::vector<float> L (48000), R (48000);
        for (int i = 0; i < 48000; ++i) { L[i] = dBuToFs (0) * std::sin (2 * M_PI * 1000 * i / fs); R[i] = dBuToFs (-30) * std::sin (2 * M_PI * 300 * i / fs); }
        float* io[2] { L.data(), R.data() }; d.process (io, 2, 48000);
        std::printf ("link %s: GR L %.1f dB, GR R %.1f dB\n", lk ? "on " : "off", d.getCompGR (0), d.getCompGR (1));
    }

    std::printf ("\n== Auto gain: output level vs input level after 10 s ==\n");
    {
        struct Case { const char* name; int thr, ratio, gain; bool lim; float in; };
        const Case cases[] {
            { "4:1, thr -20, 0 dBu in        ", 0, 3, 0,  false, 0.0f },
            { "6:1, thr -20, +10 dB gain      ", 0, 4, 5,  false, 0.0f },
            { "2:1 + limiter, +20 dB gain     ", 4, 1, 10, true,  4.0f },
            { "1.5:1, thr +10 (no GR)         ", 15, 0, 6, false, -10.0f },
        };
        for (const auto& k : cases)
            for (bool ag : { false, true })
            {
                DiodeBridgeDynamics d; ChannelSettings s; s.compThreshIdx = k.thr; s.ratioIdx = k.ratio;
                s.makeupIdx = k.gain; s.limitIn = k.lim; s.limitThreshIdx = 0;
                d.setChannel (0, s); d.setChannel (1, s); d.setAutoGain (ag); d.setCalibration (cal); d.prepare (fs);
                auto r = sine (d, k.in, 1000, 10.0);
                std::printf ("%s auto %-3s in %+5.1f dBu -> out %+6.2f dBu  (correction %+5.1f dB)\n",
                             k.name, ag ? "on" : "off", k.in, rmsDbu (r.l, (int) (9.0 * fs)), d.getAutoGainDb (0));
            }
    }
    {
        // Short-term dynamics must survive: 200 ms bursts alternating 0 / -20 dBu
        DiodeBridgeDynamics d; ChannelSettings s; s.compThreshIdx = 0; s.ratioIdx = 3; s.compRecIdx = 0;
        d.setChannel (0, s); d.setChannel (1, s); d.setAutoGain (true); d.setCalibration (cal); d.prepare (fs);
        const int N = 12 * 48000, seg = 9600;
        std::vector<float> L (N);
        for (int i = 0; i < N; ++i) L[i] = dBuToFs ((i / seg) % 2 ? -20.0f : 0.0f) * std::sin (2 * M_PI * 1000 * i / fs);
        auto R = L; const auto in = L;
        float* io[2] { L.data(), R.data() }; d.process (io, 2, N);
        auto segDb = [&] (const std::vector<float>& x, int k) { double e = 0; for (int i = k * seg + 2400; i < (k + 1) * seg; ++i) e += x[i] * x[i]; return 10 * std::log10 (e / (seg - 2400)); };
        const int k = 58;   // late in the file, settled
        std::printf ("loud/quiet bursts, auto on: input contrast %.1f dB, output contrast %.1f dB, RMS level change over last 4 s %+.2f dB\n",
                     segDb (in, k) - segDb (in, k + 1), segDb (L, k) - segDb (L, k + 1),
                     [&] { double eo = 0, ei = 0; for (int i = N - 4 * 48000; i < N; ++i) { eo += L[i] * L[i]; ei += in[i] * in[i]; } return 10 * std::log10 (eo / ei); }());
    }
    {
        // Silence after loud music: correction must hold, not run away
        DiodeBridgeDynamics d; ChannelSettings s; s.compThreshIdx = 0; s.ratioIdx = 3;
        d.setChannel (0, s); d.setChannel (1, s); d.setAutoGain (true); d.setCalibration (cal); d.prepare (fs);
        sine (d, 0.0f, 1000, 6.0);
        const float before = d.getAutoGainDb (0);
        std::vector<float> L (10 * 48000, 0.0f), R = L; float* io[2] { L.data(), R.data() }; d.process (io, 2, (int) L.size());
        std::printf ("after 10 s of silence: correction %+.1f dB -> %+.1f dB (should hold)\n", before, d.getAutoGainDb (0));
    }

    std::printf ("\n== Bypass is bit-exact ==\n");
    {
        DiodeBridgeDynamics d; ChannelSettings s; s.bypass = true; d.setChannel (0, s); d.setChannel (1, s); d.prepare (fs);
        std::vector<float> L (4800), R; for (int i = 0; i < 4800; ++i) L[i] = 0.9f * std::sin (i * 0.05f); R = L; auto ref = L;
        float* io[2] { L.data(), R.data() }; d.process (io, 2, 4800);
        double e = 0; for (int i = 0; i < 4800; ++i) e = std::max (e, (double) std::fabs (L[i] - ref[i]));
        std::printf ("max diff %.1e\n", e);
    }
    return 0;
}
