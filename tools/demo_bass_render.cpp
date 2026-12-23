// VODA audio demo 2: pad + BASS arpeggio at 80 BPM; the bass filter starts closed and opens in tempo
// (one step per 1/16 over 12 bars), dotted-1/8 ping-pong delay.
// Build: g++ -O2 -std=c++17 -I../Source demo_bass_render.cpp -o demo_bass && ./demo_bass voda_bass_demo.wav
#include "Engine.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace voda;

static const float sr = 48000.0f, bpm = 80.0f;
static const float beat = 60.0f / bpm, bar = beat * 4.0f;

// tempo-synced stereo ping-pong delay with filtered, slightly modulated repeats
struct PingPong
{
    std::vector<float> bl, br;
    int w = 0;
    float time, feedback, hpCoef, lpL = 0, lpR = 0, hpL = 0, hpR = 0, ph = 0, inHp = 0, inPrev = 0;
    PingPong (float seconds, float fb, float hpHz = 40.0f) : bl ((size_t) (sr * 2), 0.0f), br ((size_t) (sr * 2), 0.0f), time (seconds), feedback (fb),
        hpCoef (std::exp (-6.2832f * hpHz / sr)) {}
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
        const float a = 0.22f, h = hpCoef;
        lpL += (dl - lpL) * a; lpR += (dr - lpR) * a;
        float fl = lpL - hpL; hpL = lpL - (lpL - hpL) * h; fl = lpL - hpL;
        float fr = lpR - hpR; hpR = lpR - (lpR - hpR) * h; fr = lpR - hpR;
        // ping-pong: mono input enters left, repeats cross sides
        const float in = 0.5f * (inL + inR);
        inHp = hpCoef * (inHp + in - inPrev); inPrev = in;                 // keep the low end out of the echoes
        bl[(size_t) w] = inHp + std::tanh (fr * feedback);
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
    // ---- original progression: Am(add9) - Fmaj7 - Cmaj7 - G6sus, 2 bars each
    const std::vector<std::vector<int>> padChords {
        { 57, 64, 71, 72, 76 },   // A3 E4 B4 C5 E5  (pad sits above the bass)
        { 53, 60, 64, 67, 69 },
        { 60, 64, 67, 71, 74 },
        { 55, 62, 64, 67, 72 } };
    const std::vector<std::vector<int>> bassChords {   // arpeggiated, 1 octave, UP
        { 33, 40, 45, 48 },       // A1 E2 A2 C3
        { 29, 36, 41, 45 },       // F1 C2 F2 A2
        { 36, 43, 48, 52 },       // C2 G2 C3 E3
        { 31, 38, 43, 47 } };     // G1 D2 G2 B2

    const int introBars = 2, sweepBars = 12, outroBars = 4;
    const int totalBars = introBars + sweepBars + outroBars;          // 18 bars = 54 s
    const float total = totalBars * bar + 6.0f;
    const int N = (int) (total * sr);
    const float sixteenth = beat / 4.0f;

    // ---- pad: soft PWM strings, darker so the bass sweep is the star
    Engine pad;
    pad.p.sawOn = true; pad.p.pulseOn = true; pad.p.pwm = 0.6f; pad.p.pwmMode = 2; pad.p.lfoRate = 0.25f;
    pad.p.cutoff = 0.46f; pad.p.resonance = 0.05f; pad.p.envAmount = 0.1f; pad.p.kybd = 0.4f;
    pad.p.hpf = 2;                                   // thin the pad's low end, leave room for the bass
    pad.p.attack = 0.66f; pad.p.decay = 0.6f; pad.p.sustain = 0.9f; pad.p.release = 0.7f;
    pad.p.chorus = 2; pad.p.vcaLevel = 0.5f; pad.p.master = 0.9f;
    pad.prepare (sr);

    // ---- bass arp: saw + sub, resonant, 1/16 synced to 80 BPM
    Engine bass;
    bass.p.arpOn = true; bass.p.arpMode = 0; bass.p.arpRange = 0; bass.p.arpSync = true;
    bass.p.sawOn = true; bass.p.pulseOn = false; bass.p.subOn = true; bass.p.subLevel = 0.7f;
    bass.p.cutoff = 0.08f; bass.p.resonance = 0.60f; bass.p.envAmount = 0.26f; bass.p.kybd = 0.3f;
    bass.p.attack = 0.0f; bass.p.decay = 0.36f; bass.p.sustain = 0.15f; bass.p.release = 0.2f;
    bass.p.chorus = 0; bass.p.vcaLevel = 0.85f; bass.p.master = 0.85f;
    bass.prepare (sr);
    bass.setHostTempo (bpm, true);

    const float dotted8 = beat * 0.75f;              // 1/8 dotted = 3/16 note = 0.5625 s at 80 BPM
    PingPong padDelay (dotted8, 0.30f), bassDelay (dotted8, 0.45f, 180.0f);

    std::vector<float> L ((size_t) N), R ((size_t) N);
    const int blk = 32;
    std::vector<float> pl (blk), pr (blk), bl (blk), br (blk);
    int curPad = -1, curBass = -1;
    const float cutStart = 0.08f, cutEnd = 0.78f;

    for (int i = 0; i < N; i += blk)
    {
        const float t = (float) i / sr;
        const int barIdx = (int) (t / bar);
        const int chord = (barIdx / 2) % 4;

        const int wantPad = barIdx < totalBars ? chord : -1;
        const int wantBass = (barIdx >= introBars && barIdx < totalBars) ? chord : -1;
        if (wantPad != curPad)
        {
            if (curPad >= 0) for (int n : padChords[(size_t) curPad]) pad.noteOff (n);
            if (wantPad >= 0) for (int n : padChords[(size_t) wantPad]) pad.noteOn (n);
            curPad = wantPad;
        }
        if (wantBass != curBass)
        {
            if (curBass >= 0) for (int n : bassChords[(size_t) curBass]) bass.noteOff (n);
            if (wantBass >= 0) for (int n : bassChords[(size_t) wantBass]) bass.noteOn (n);
            curBass = wantBass;
        }

        // cutoff opens IN TEMPO: one small step on every 1/16 note, exponential curve, over 12 bars
        const float sweepT = t - introBars * bar;
        if (sweepT >= 0)
        {
            const float steps = sweepBars * 16.0f;
            const float step = std::min (steps, std::floor (sweepT / sixteenth));
            const float x = step / steps;
            bass.p.cutoff = cutStart + (cutEnd - cutStart) * (1.0f - std::exp (-2.2f * x)) / (1.0f - std::exp (-2.2f));
        }

        const int n = std::min (blk, N - i);
        pad.render (pl.data(), pr.data(), n);
        bass.render (bl.data(), br.data(), n);
        for (int k = 0; k < n; ++k)
        {
            float pwl, pwr, bwl, bwr;
            padDelay.process (pl[(size_t) k], pr[(size_t) k], pwl, pwr);
            bassDelay.process (bl[(size_t) k], br[(size_t) k], bwl, bwr);
            L[(size_t) (i + k)] = 0.50f * pl[(size_t) k] + 0.12f * pwl + 1.0f * bl[(size_t) k] + 0.45f * bwl;
            R[(size_t) (i + k)] = 0.50f * pr[(size_t) k] + 0.12f * pwr + 1.0f * br[(size_t) k] + 0.45f * bwr;
        }
    }

    float peak = 0;
    for (int i = 0; i < N; ++i) peak = std::max (peak, std::max (std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i])));
    const float g = 0.89f / std::max (peak, 1e-6f);
    for (int i = 0; i < N; ++i)
    {
        const float fade = std::min (1.0f, (float) i / (0.02f * sr)) * std::min (1.0f, (float) (N - i) / (1.0f * sr));
        L[(size_t) i] *= g * fade; R[(size_t) i] *= g * fade;
    }
    std::printf ("length %.1f s, bpm %.0f, dotted 1/8 = %.4f s, peak %.3f\n", total, bpm, dotted8, peak);
    writeWav (argc > 1 ? argv[1] : "voda_bass_demo.wav", L, R);
    return 0;
}
