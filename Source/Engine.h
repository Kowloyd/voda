// VODA — 6-voice DCO polysynth engine (Juno-60-style architecture)
// Pure C++17, no dependencies. Used by the JUCE plugin wrapper and the test renderer.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace voda {

constexpr float kPi = 3.14159265358979f;
constexpr int kNumVoices = 6;

// ---------------------------------------------------------------- parameters
struct Params {
    // ARP
    bool  arpOn = false;
    int   arpMode = 0;       // 0 Up, 1 Up&Down, 2 Down
    int   arpRange = 0;      // 0..2  -> 1..3 octaves
    float arpRate = 0.5f;    // 0..1  -> 1.5 .. 50 Hz
    bool  arpSync = false;   // sync to host tempo (1/16)
    // LFO
    float lfoRate = 0.4f;    // 0..1  -> 0.3 .. 20 Hz
    float lfoDelay = 0.0f;   // 0..1  -> 0 .. 2 s
    int   lfoTrigMode = 0;   // 0 AUTO (keys), 1 MAN (trigger button)
    bool  lfoTrigger = false;
    // DCO
    int   range = 1;         // 0 = 16', 1 = 8', 2 = 4'
    int   octave = 1;        // octave transpose: 0 down, 1 normal, 2 up
    float dcoLfo = 0.0f;     // pitch mod depth
    float pwm = 0.0f;        // pulse width amount
    int   pwmMode = 2;       // 0 ENV, 1 MANUAL, 2 LFO
    bool  pulseOn = false;
    bool  sawOn = true;
    bool  subOn = false;
    float subLevel = 0.0f;
    float noiseLevel = 0.0f;
    // HPF
    int   hpf = 1;           // 0 bass boost, 1 flat, 2, 3
    // VCF
    float cutoff = 0.7f;
    float resonance = 0.0f;
    int   envPolarity = 0;   // 0 positive, 1 negative
    float envAmount = 0.0f;
    float vcfLfo = 0.0f;
    float kybd = 0.0f;
    // VCA
    int   vcaMode = 0;       // 0 ENV, 1 GATE
    float vcaLevel = 0.7f;
    // ENV
    float attack = 0.0f, decay = 0.3f, sustain = 0.8f, release = 0.25f;
    // CHORUS
    int   chorus = 1;        // 0 off, 1 I, 2 II, 3 I+II
    // performance
    float bendRange = 2.0f;  // bend sens DCO, semitones
    float bendVcf = 0.0f;    // bend sens VCF 0..1 (+/- 4 octaves)
    float master = 0.8f;
    float tune = 0.0f;       // -1..1 -> +/-50 cents
    int   transpose = 0;     // key transpose, semitones -12..+12
    bool  hold = false;      // HOLD (sustains notes; latches the arpeggio)
};

// ---------------------------------------------------------------- helpers
inline float expMap(float x, float lo, float hi) { return lo * std::pow(hi / lo, x); }

inline float polyBlep(float t, float dt) {
    if (t < dt)       { t /= dt;          return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt){ t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct Rng {
    uint32_t s = 0x9E3779B9u;
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(int32_t)s * (1.0f / 2147483648.0f); }
};

// RBJ biquad (direct form I, per channel)
struct Biquad {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void setFlat() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    void setHighpass(float f, float q, float fs) {
        float w = 2 * kPi * f / fs, c = std::cos(w), s = std::sin(w), al = s / (2 * q);
        float a0 = 1 + al;
        b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    void setLowShelf(float f, float gainDb, float fs) {
        float A = std::pow(10.0f, gainDb / 40.0f), w = 2 * kPi * f / fs;
        float c = std::cos(w), s = std::sin(w), al = s / 2 * std::sqrt(2.0f), sA = 2 * std::sqrt(A) * al;
        float a0 = (A + 1) + (A - 1) * c + sA;
        b0 = A * ((A + 1) - (A - 1) * c + sA) / a0;
        b1 = 2 * A * ((A - 1) - (A + 1) * c) / a0;
        b2 = A * ((A + 1) - (A - 1) * c - sA) / a0;
        a1 = -2 * ((A - 1) + (A + 1) * c) / a0;
        a2 = ((A + 1) + (A - 1) * c - sA) / a0;
    }
    float process(float x) {
        float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
    void reset() { x1 = x2 = y1 = y2 = 0; }
};

// ---------------------------------------------------------------- envelope (RC-style ADSR)
struct Envelope {
    enum Stage { Idle, Attack, Decay, Release };
    Stage stage = Idle;
    float value = 0, aCoef = 0, dCoef = 0, rCoef = 0, sustain = 0.8f;
    bool gate = false;

    static float coef(float seconds, float fs, float ratio) { return std::exp(-ratio / std::max(1.0f, seconds * fs)); }

    void set(const Params& p, float fs) {
        aCoef = coef(expMap(p.attack, 0.0015f, 3.0f), fs, 1.1f);   // target 1.5 overshoot -> ~linear-ish attack
        dCoef = coef(expMap(p.decay, 0.002f, 12.0f), fs, 4.6f);
        rCoef = coef(expMap(p.release, 0.002f, 12.0f), fs, 4.6f);
        sustain = p.sustain;
    }
    void noteOn()  { gate = true; stage = Attack; }
    void noteOff() { gate = false; if (stage != Idle) stage = Release; }
    float tick() {
        switch (stage) {
            case Attack:
                value = 1.5f + (value - 1.5f) * aCoef;
                if (value >= 1.0f) { value = 1.0f; stage = Decay; }
                break;
            case Decay:   value = sustain + (value - sustain) * dCoef; break;
            case Release:
                value *= rCoef;
                if (value < 1e-5f) { value = 0; stage = Idle; }
                break;
            default: break;
        }
        return value;
    }
    bool active() const { return stage != Idle; }
};

// ---------------------------------------------------------------- 4-pole ladder (ZDF / TPT with input saturation)
struct Ladder {
    float s[4] = {0, 0, 0, 0};
    void reset() { s[0] = s[1] = s[2] = s[3] = 0; }
    float process(float x, float fc, float res, float fs) {
        fc = std::clamp(fc, 10.0f, fs * 0.45f);
        const float g = std::tan(kPi * fc / fs);
        const float G = g / (1.0f + g);
        const float k = res * 4.1f;                       // ~4 = self-oscillation
        const float S = (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]) / (1.0f + g);
        const float G4 = G * G * G * G;
        // Juno-style passband loss with resonance, partly compensated
        float u = (x * (1.0f + 0.6f * k) - k * S) / (1.0f + k * G4);
        u = std::tanh(u);
        float y = u;
        for (int i = 0; i < 4; ++i) {
            const float v = (y - s[i]) * G;
            const float out = v + s[i];
            s[i] = out + v;
            y = out;
        }
        return y;
    }
};

// ---------------------------------------------------------------- voice
struct Voice {
    int   note = -1;
    uint64_t age = 0;
    float phase = 0, freq = 440;
    float subSign = -1;
    float gateAmp = 0;
    Envelope env;
    Ladder vcf;
    Rng rng;

    bool active() const { return env.active() || gateAmp > 1e-4f; }

    void start(int n, uint64_t stamp, bool retrigger) {
        note = n; age = stamp;
        if (!retrigger) { vcf.reset(); phase = 0; subSign = -1; }
        env.noteOn();
    }
    void stop() { env.noteOff(); }

    // returns mono sample
    float render(const Params& p, float fs, float pitchSemis, float lfo, float pwmAmt, float cutoffOct) {
        // --- ENV (one envelope drives PWM, VCF and VCA)
        const float e = env.tick();

        // --- DCO
        const float semis = (float)(note - 69) + pitchSemis + (p.range - 1) * 12.0f + (p.octave - 1) * 12.0f;
        freq = 440.0f * std::exp2(semis / 12.0f);
        const float dt = std::min(freq / fs, 0.45f);

        float t = phase;
        float osc = 0.0f;
        if (p.sawOn) osc += 0.5f * ((2.0f * t - 1.0f) - polyBlep(t, dt));
        if (p.pulseOn) {
            float mod = 1.0f;                                   // MANUAL
            if (p.pwmMode == 0) mod = e;                        // ENV
            if (p.pwmMode == 2) mod = 0.5f + 0.5f * lfo;        // LFO
            float pw = 0.5f + 0.45f * pwmAmt * mod;
            pw = std::clamp(pw, 0.5f, 0.96f);
            float sq = (t < pw) ? 1.0f : -1.0f;
            sq += polyBlep(t, dt);
            float t2 = t - pw; if (t2 < 0) t2 += 1.0f;
            sq -= polyBlep(t2, dt);
            osc += 0.5f * sq;
        }
        if (p.subOn && p.subLevel > 0.0f) {
            float dir = (t < dt) ? subSign : -subSign;
            float sub = subSign + dir * polyBlep(t, dt);
            osc += 0.5f * p.subLevel * sub;
        }
        if (p.noiseLevel > 0.0f) osc += 0.45f * p.noiseLevel * rng.next();

        phase += dt;
        if (phase >= 1.0f) { phase -= 1.0f; subSign = -subSign; }

        // --- VCF
        float oct = cutoffOct;
        const float envOct = p.envAmount * 9.0f * e;
        oct += (p.envPolarity == 0) ? envOct : -envOct;
        oct += p.vcfLfo * 4.0f * lfo;
        oct += p.kybd * ((float)(note - 60) / 12.0f);
        const float fc = 16.0f * std::exp2(oct);
        float y = vcf.process(osc * 0.8f, fc, p.resonance, fs);

        // --- VCA
        float amp;
        if (p.vcaMode == 0) {
            amp = e;
        } else {
            const float target = env.gate ? 1.0f : 0.0f;
            gateAmp += (target - gateAmp) * 0.004f;
            amp = gateAmp;
            if (!env.gate && gateAmp < 1e-4f) env.stage = Envelope::Idle;
        }
        if (p.vcaMode == 0) gateAmp = 0;
        return y * amp;
    }
};

// ---------------------------------------------------------------- BBD-style stereo chorus
struct Chorus {
    std::vector<float> buf;
    int w = 0;
    float fs = 48000, lfoPhase = 0;
    float lpL1 = 0, lpL2 = 0, lpR1 = 0, lpR2 = 0;
    float mix = 0; // crossfade for on/off

    void prepare(float sr) {
        fs = sr;
        buf.assign((size_t)(sr * 0.03f) + 4, 0.0f);
        w = 0;
    }
    float read(float delaySamples) const {
        float rp = (float)w - delaySamples;
        const int n = (int)buf.size();
        while (rp < 0) rp += (float)n;
        int i0 = (int)rp; float fr = rp - (float)i0;
        int i1 = (i0 + 1) % n;
        return buf[(size_t)i0] + (buf[(size_t)i1] - buf[(size_t)i0]) * fr;
    }
    void process(int mode, float in, float& outL, float& outR) {
        buf[(size_t)w] = in;
        float rate = 0.513f, lo = 1.66e-3f, hi = 5.35e-3f;
        if (mode == 2) { rate = 0.863f; }
        if (mode == 3) { rate = 9.75f; lo = 3.3e-3f; hi = 3.7e-3f; }
        lfoPhase += rate / fs; if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
        const float tri = 4.0f * std::fabs(lfoPhase - 0.5f) - 1.0f;   // -1..1
        const float mid = 0.5f * (lo + hi) * fs, dep = 0.5f * (hi - lo) * fs;
        float wl = read(mid + dep * tri);
        float wr = read(mid - dep * tri);
        // BBD bandwidth (~2-pole @ 9 kHz)
        const float a = 1.0f - std::exp(-2.0f * kPi * 9000.0f / fs);
        lpL1 += (wl - lpL1) * a; lpL2 += (lpL1 - lpL2) * a;
        lpR1 += (wr - lpR1) * a; lpR2 += (lpR1 - lpR2) * a;
        const float target = mode == 0 ? 0.0f : 1.0f;
        mix += (target - mix) * 0.0005f;
        outL = in + mix * (lpL2 - 0.0f) * 0.9f;
        outR = in + mix * (lpR2 - 0.0f) * 0.9f;
        outL *= 1.0f - 0.25f * mix; outR *= 1.0f - 0.25f * mix;
        if (++w >= (int)buf.size()) w = 0;
    }
};

// ---------------------------------------------------------------- engine
class Engine {
public:
    Params p;

    void prepare(double sampleRate) {
        fs = (float)sampleRate;
        chorus.prepare(fs);
        for (auto& v : voices) { v.vcf.reset(); v.env = Envelope{}; v.note = -1; }
        for (int i = 0; i < kNumVoices; ++i) voices[(size_t)i].rng.s = 0x1234567u * (uint32_t)(i + 1);
        hpfL.reset(); hpfR.reset();
        cutoffSm = p.cutoff; levelSm = p.vcaLevel;
        lastHpf = -1;
    }

    float getLfo() const { return lastLfo; }
    bool  arpStepLamp() const { return p.arpOn && arpGateOpen; }

    void setHostTempo(double bpm, bool valid) { hostBpm = valid ? (float)bpm : 0.0f; }

    // ---- MIDI-level input
    void sustainPedal(bool down) { pedal = down; }
    bool holdActive() const { return p.hold || pedal; }

    void noteOn(int note) {
        sustained[note & 127] = false;
        if (p.arpOn) {
            if (physicalHeld == 0 && holdActive()) arpNotes.clear();
            ++physicalHeld;
            if (std::find(arpNotes.begin(), arpNotes.end(), note) == arpNotes.end()) arpNotes.push_back(note);
            std::sort(arpNotes.begin(), arpNotes.end());
            if (arpNotes.size() == 1 && arpCurrent < 0) { arpCounter = 0; arpIndex = -1; } // start immediately
        } else {
            voiceOn(note);
        }
        heldDirect[note & 127] = true;
    }
    void noteOff(int note) {
        heldDirect[note & 127] = false;
        if (p.arpOn) {
            physicalHeld = std::max(0, physicalHeld - 1);
            if (!holdActive()) arpNotes.erase(std::remove(arpNotes.begin(), arpNotes.end(), note), arpNotes.end());
        } else {
            if (holdActive()) sustained[note & 127] = true;
            else voiceOff(note);
        }
    }
    void pitchBend(float norm /* -1..1 */) { bend = norm; }
    void modWheel(float v /* 0..1 */) { wheel = v; }
    void allNotesOff() {
        for (auto& v : voices) v.stop();
        arpNotes.clear(); physicalHeld = 0; arpCurrent = -1;
        for (auto& h : heldDirect) h = false;
        for (auto& h : sustained) h = false;
    }

    // ---- audio
    void render(float* L, float* R, int n) {
        updateBlockState();
        for (int i = 0; i < n; ++i) {
            tickArp();

            // LFO (triangle) with delay
            lfoPhase += lfoHz / fs; if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            const float tri = 4.0f * std::fabs(lfoPhase - 0.5f) - 1.0f;
            // AUTO: the LFO always runs; DELAY TIME counts from the first key of a non-legato phrase.
            // MAN : the LFO only runs while TRIGGER is held; DELAY TIME fades it in after the press.
            bool any = false;
            if (p.lfoTrigMode == 1) any = p.lfoTrigger;
            else for (auto& v : voices) if (v.env.gate) { any = true; break; }
            if (any) { if (!lfoWasActive) lfoElapsed = 0; lfoElapsed += 1.0f / fs; }
            lfoWasActive = any;
            float lfoEnv = 1.0f;
            if (lfoDelaySec > 0.005f) lfoEnv = std::clamp((lfoElapsed - 0.5f * lfoDelaySec) / (0.5f * lfoDelaySec), 0.0f, 1.0f);
            if (p.lfoTrigMode == 1 && !p.lfoTrigger) lfoEnv = 0.0f;
            const float lfo = tri * lfoEnv;
            lastLfo = lfo;

            cutoffSm += (p.cutoff - cutoffSm) * 0.002f;
            levelSm  += (p.vcaLevel - levelSm) * 0.002f;

            const float depth = std::min(1.0f, p.dcoLfo + wheel);
            const float pitch = bend * p.bendRange + lfo * depth * depth * 3.0f
                              + (float) p.transpose + p.tune * 0.5f;
            const float cutoffOct = cutoffSm * 10.3f + bend * p.bendVcf * 4.0f;   // 16 Hz .. ~20 kHz

            float mono = 0.0f;
            for (auto& v : voices)
                if (v.active()) mono += v.render(p, fs, pitch, lfo, p.pwm, cutoffOct);
            mono *= levelSm * 0.65f;

            // HPF (global, post voices)
            float l, r;
            float h = hpfL.process(mono);
            chorus.process(p.chorus, h, l, r);

            // DC block + soft clip + master
            dcL = l - dcxL + 0.9995f * dcL; dcxL = l;
            dcR = r - dcxR + 0.9995f * dcR; dcxR = r;
            L[i] = std::tanh(dcL * 1.2f) * p.master;
            R[i] = std::tanh(dcR * 1.2f) * p.master;
        }
    }

private:
    std::array<Voice, kNumVoices> voices{};
    Chorus chorus;
    Biquad hpfL, hpfR;
    float fs = 48000;
    uint64_t stamp = 0;
    int nextVoice = 0;
    float bend = 0, wheel = 0;
    float lfoPhase = 0, lfoHz = 1, lfoDelaySec = 0, lfoElapsed = 0;
    bool lfoWasActive = false;
    float cutoffSm = 0.7f, levelSm = 0.7f;
    float dcL = 0, dcR = 0, dcxL = 0, dcxR = 0;
    int lastHpf = -1;
    float hostBpm = 0;
    float lastLfo = 0;
    bool heldDirect[128] = {};
    bool sustained[128] = {};
    bool pedal = false, lastHold = false;
    bool lastArpOn = false;

    // arp
    std::vector<int> arpNotes;
    int physicalHeld = 0, arpIndex = -1, arpCurrent = -1, arpDir = 1;
    double arpCounter = 0, arpStepLen = 4800;
    bool arpGateOpen = false;

    void updateBlockState() {
        lfoHz = expMap(p.lfoRate, 0.3f, 20.0f);
        lfoDelaySec = p.lfoDelay * 2.0f;
        for (auto& v : voices) v.env.set(p, fs);
        if (p.hpf != lastHpf) {
            lastHpf = p.hpf;
            switch (p.hpf) {
                case 0:  hpfL.setLowShelf(90.0f, 6.0f, fs); break;
                case 2:  hpfL.setHighpass(240.0f, 0.707f, fs); break;
                case 3:  hpfL.setHighpass(720.0f, 0.707f, fs); break;
                default: hpfL.setFlat(); break;
            }
        }
        // HOLD released: let go of everything the keys aren't holding
        const bool h = holdActive();
        if (lastHold && !h) {
            for (int k = 0; k < 128; ++k) if (sustained[k]) { sustained[k] = false; if (!heldDirect[k]) voiceOff(k); }
            arpNotes.erase(std::remove_if(arpNotes.begin(), arpNotes.end(), [this](int n) { return !heldDirect[n & 127]; }), arpNotes.end());
        }
        lastHold = h;

        // arp on/off transitions
        if (p.arpOn != lastArpOn) {
            for (auto& v : voices) v.stop();
            arpNotes.clear(); physicalHeld = 0; arpCurrent = -1; arpIndex = -1;
            if (p.arpOn) {               // carry held keys into the arp
                for (int k = 0; k < 128; ++k) if (heldDirect[k]) { arpNotes.push_back(k); ++physicalHeld; }
            } else {
                for (int k = 0; k < 128; ++k) if (heldDirect[k]) voiceOn(k);
            }
            lastArpOn = p.arpOn;
        }
        if (p.arpSync && hostBpm > 0) arpStepLen = fs * 60.0 / hostBpm / 4.0;    // 1/16
        else arpStepLen = fs / expMap(p.arpRate, 1.5f, 50.0f);
    }

    void tickArp() {
        if (!p.arpOn) return;
        if (arpNotes.empty()) {
            if (arpCurrent >= 0) { voiceOff(arpCurrent); arpCurrent = -1; }
            arpIndex = -1;
            return;
        }
        arpCounter -= 1.0;
        if (arpGateOpen && arpCounter < arpStepLen * 0.45 && arpCurrent >= 0) { voiceOff(arpCurrent); arpGateOpen = false; }
        if (arpCounter <= 0.0) {
            arpCounter += arpStepLen;
            if (arpCurrent >= 0 && arpGateOpen) voiceOff(arpCurrent);
            // build sequence
            std::vector<int> seq;
            const int octs = p.arpRange + 1;
            for (int o = 0; o < octs; ++o) for (int n : arpNotes) seq.push_back(n + 12 * o);
            if (p.arpMode == 2) std::reverse(seq.begin(), seq.end());
            if (p.arpMode == 1 && seq.size() > 2) {
                for (int k = (int)seq.size() - 2; k >= 1; --k) seq.push_back(seq[(size_t)k]);
            }
            arpIndex = (arpIndex + 1) % (int)seq.size();
            arpCurrent = std::min(127, seq[(size_t)arpIndex]);
            voiceOn(arpCurrent);
            arpGateOpen = true;
        }
    }

    void voiceOn(int note) {
        ++stamp;
        // same note already sounding -> retrigger that voice
        for (auto& v : voices)
            if (v.note == note && v.active()) { v.start(note, stamp, true); return; }
        // rotate through voices (Juno-style cyclic assignment), prefer free ones
        for (int k = 0; k < kNumVoices; ++k) {
            int idx = (nextVoice + k) % kNumVoices;
            if (!voices[(size_t)idx].active()) { voices[(size_t)idx].start(note, stamp, false); nextVoice = (idx + 1) % kNumVoices; return; }
        }
        // steal: oldest released, else oldest
        int best = -1; uint64_t bestAge = UINT64_MAX;
        for (int k = 0; k < kNumVoices; ++k) {
            auto& v = voices[(size_t)k];
            if (!v.env.gate && v.age < bestAge) { bestAge = v.age; best = k; }
        }
        if (best < 0)
            for (int k = 0; k < kNumVoices; ++k) if (voices[(size_t)k].age < bestAge) { bestAge = voices[(size_t)k].age; best = k; }
        voices[(size_t)best].start(note, stamp, true);
    }
    void voiceOff(int note) {
        for (auto& v : voices) if (v.note == note && v.env.gate) v.stop();
    }
};

} // namespace voda
