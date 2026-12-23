// VODA audio demo: pad + arpeggiator through the real engine, with a stereo ping-pong delay.
// Build: g++ -O2 -std=c++17 -I../Source demo_render.cpp -o demo_render && ./demo_render voda_demo.wav
#include "Engine.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace voda;

static const float sr = 48000.0f, bpm = 100.0f;
static const float beat = 60.0f / bpm, bar = beat * 4.0f;

// tempo-synced stereo ping-pong delay with filtered, slightly modulated repeats
struct PingPong
{
    std::vector<float> bl, br;
    int w = 0;
    float time, feedback, lpL = 0, lpR = 0, hpL = 0, hpR = 0, ph = 0;
    PingPong (float seconds, float fb) : bl ((size_t) (sr * 2), 0.0f), br ((size_t) (sr * 2), 0.0f), time (seconds), feedback (fb) {}
    float read (const std::vector<float>& b, float d) const
    {
        float rp = (float) w - d; const int n = (int) b.size();
        while (rp < 0) rp += (float) n;
        const int i0 = (int) rp; const float f = rp - (float) i0;
        return b[(size_t) i0] + (b[(size_t) ((i0 + 1) % n)] - b[(size_t) i0]) * f;
    }
    void process (float inL, float inR, float& wetL, float& wetR)
    {
        ph += 0.35f / sr; if (ph > 1) ph -= 1;
        const float d = time * sr * (1.0f + 0.0015f * std::sin (6.2832f * ph));   // tape-ish wow
        float dl = read (bl, d), dr = read (br, d);
        // darker + thinner each repeat
        const float a = 0.22f, h = 0.995f;
        lpL += (dl - lpL) * a; lpR += (dr - lpR) * a;
        float fl = lpL - hpL; hpL = lpL - (lpL - hpL) * h; fl = lpL - hpL;
        float fr = lpR - hpR; hpR = lpR - (lpR - hpR) * h; fr = lpR - hpR;
        // ping-pong: mono input enters left, repeats cross sides
        bl[(size_t) w] = 0.5f * (inL + inR) + std::tanh (fr * feedback);
        br[(size_t) w] = std::tanh (fl * feedback);
        if (++w >= (int) bl.size()) w = 0;
        wetL = dl; wetR = dr;
    }
};

struct Note { float start, length; int note; };

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    const uint32_t n = (uint32_t) L.size(), bytes = n * 4;
    auto u32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 4); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t l = (int16_t) std::clamp (L[i] * 32767.0f, -32768.0f, 32767.0f);
        int16_t r = (int16_t) std::clamp (R[i] * 32767.0f, -32768.0f, 32767.0f);
        std::fwrite (&l, 2, 1, f); std::fwrite (&r, 2, 1, f);
    }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    // ---- original progression: Am(add9) - Fmaj7 - Cmaj7 - G6sus, 2 bars each, played twice
    const std::vector<std::vector<int>> padChords {
        { 45, 52, 59, 60, 64 },   // A2 E3 B3 C4 E4
        { 41, 48, 52, 55, 57 },   // F2 C3 E3 G3 A3
        { 48, 52, 55, 59, 62 },   // C3 E3 G3 B3 D4
        { 43, 50, 52, 55, 60 } }; // G2 D3 E3 G3 C4
    const std::vector<std::vector<int>> arpChords {
        { 69, 72, 76, 71 }, { 65, 69, 72, 76 }, { 67, 71, 72, 76 }, { 67, 71, 74, 76 } };

    const int sections = 8;                     // 8 x 2 bars = 16 bars (~38 s) + tail
    const float total = sections * 2 * bar + 6.0f;
    const int N = (int) (total * sr);

    // ---- pad: factory-style PWM strings
    Engine pad;
    pad.p.sawOn = true; pad.p.pulseOn = true; pad.p.pwm = 0.6f; pad.p.pwmMode = 2; pad.p.lfoRate = 0.28f;
    pad.p.subOn = true; pad.p.subLevel = 0.25f; pad.p.cutoff = 0.50f; pad.p.resonance = 0.1f;
    pad.p.envAmount = 0.15f; pad.p.kybd = 0.4f; pad.p.attack = 0.62f; pad.p.decay = 0.6f; pad.p.sustain = 0.9f;
    pad.p.release = 0.66f; pad.p.chorus = 2; pad.p.vcaLevel = 0.55f; pad.p.master = 0.9f;
    pad.prepare (sr);

    // ---- arp: plucky pulse, up & down over 2 octaves, synced 1/16 at 100 BPM
    Engine arp;
    arp.p.arpOn = true; arp.p.arpMode = 1; arp.p.arpRange = 1; arp.p.arpSync = true;
    arp.p.sawOn = false; arp.p.pulseOn = true; arp.p.pwmMode = 1; arp.p.pwm = 0.35f;
    arp.p.cutoff = 0.36f; arp.p.resonance = 0.45f; arp.p.envAmount = 0.42f; arp.p.kybd = 0.5f;
    arp.p.attack = 0.0f; arp.p.decay = 0.32f; arp.p.sustain = 0.0f; arp.p.release = 0.28f;
    arp.p.chorus = 1; arp.p.vcaLevel = 0.75f; arp.p.master = 0.8f;
    arp.prepare (sr);
    arp.setHostTempo (bpm, true);

    PingPong padDelay (beat * 0.75f, 0.35f), arpDelay (beat * 0.75f, 0.52f);   // dotted 1/8

    std::vector<float> L ((size_t) N), R ((size_t) N);
    const int blk = 64;
    std::vector<float> pl (blk), pr (blk), al (blk), ar (blk);
    int curPad = -1, curArp = -1;
    float cutoffAutomation = 0.36f;

    for (int i = 0; i < N; i += blk)
    {
        const float t = (float) i / sr;
        const int section = (int) (t / (2 * bar));
        const int chord = section % 4;

        // pad plays everything; arp enters at section 2 and stops at section 8 (last chord rings)
        const int wantPad = section < sections ? chord : -1;
        const int wantArp = (section >= 2 && section < sections) ? chord : -1;
        if (wantPad != curPad)
        {
            if (curPad >= 0) for (int n : padChords[(size_t) curPad]) pad.noteOff (n);
            if (wantPad >= 0) for (int n : padChords[(size_t) wantPad]) pad.noteOn (n);
            curPad = wantPad;
        }
        if (wantArp != curArp)
        {
            if (curArp >= 0) for (int n : arpChords[(size_t) curArp]) arp.noteOff (n);
            if (wantArp >= 0) for (int n : arpChords[(size_t) wantArp]) arp.noteOn (n);
            curArp = wantArp;
        }
        // slow filter opening on the arp across the piece (the "hands on the knob" part)
        if (section >= 2)
        {
            const float prog = std::clamp ((t - 2 * 2 * bar) / (5 * 2 * bar), 0.0f, 1.0f);
            cutoffAutomation = 0.33f + 0.22f * prog;
            arp.p.cutoff = cutoffAutomation;
        }

        const int n = std::min (blk, N - i);
        pad.render (pl.data(), pr.data(), n);
        arp.render (al.data(), ar.data(), n);
        for (int k = 0; k < n; ++k)
        {
            float pwl, pwr, awl, awr;
            padDelay.process (pl[(size_t) k], pr[(size_t) k], pwl, pwr);
            arpDelay.process (al[(size_t) k], ar[(size_t) k], awl, awr);
            float outL = 0.55f * pl[(size_t) k] + 0.14f * pwl + 1.0f * al[(size_t) k] + 0.55f * awl;
            float outR = 0.55f * pr[(size_t) k] + 0.14f * pwr + 1.0f * ar[(size_t) k] + 0.55f * awr;
            L[(size_t) (i + k)] = outL; R[(size_t) (i + k)] = outR;
        }
    }

    // fade-in of first 20 ms, normalise to -1 dBFS peak
    float peak = 0;
    for (int i = 0; i < N; ++i) peak = std::max (peak, std::max (std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i])));
    const float g = 0.89f / std::max (peak, 1e-6f);
    for (int i = 0; i < N; ++i)
    {
        const float fade = std::min (1.0f, (float) i / (0.02f * sr)) * std::min (1.0f, (float) (N - i) / (1.0f * sr));
        L[(size_t) i] *= g * fade; R[(size_t) i] *= g * fade;
    }
    std::printf ("length %.1f s, peak before norm %.3f, gain %.2f\n", total, peak, g);
    writeWav (argc > 1 ? argv[1] : "voda_demo.wav", L, R);
    return 0;
}
