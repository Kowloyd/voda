// Offline test: renders a few patches to WAV without any plugin host.
// Build: g++ -O2 -std=c++17 -I../Source render_test.cpp -o render_test
#include "Engine.h"
#include <cstdio>
#include <cstring>
#include <string>

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    const uint32_t n = (uint32_t)L.size(), dataBytes = n * 4;
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + dataBytes); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(2); u32((uint32_t)sr); u32((uint32_t)sr * 4); u16(4); u16(16);
    std::fwrite("data", 1, 4, f); u32(dataBytes);
    for (uint32_t i = 0; i < n; ++i) {
        int16_t l = (int16_t)std::clamp(L[i] * 32767.0f, -32768.0f, 32767.0f);
        int16_t r = (int16_t)std::clamp(R[i] * 32767.0f, -32768.0f, 32767.0f);
        std::fwrite(&l, 2, 1, f); std::fwrite(&r, 2, 1, f);
    }
    std::fclose(f);
}

int main() {
    const int sr = 48000, block = 256;
    voda::Engine e;

    std::vector<float> L, R;
    auto run = [&](float seconds) {
        int total = (int)(seconds * sr);
        std::vector<float> l(block), r(block);
        for (int i = 0; i < total; i += block) {
            int n = std::min(block, total - i);
            e.render(l.data(), r.data(), n);
            L.insert(L.end(), l.begin(), l.begin() + n);
            R.insert(R.end(), r.begin(), r.begin() + n);
        }
    };

    // 1) Pad chord: saw + pulse PWM, chorus II, slow env
    e.p = {}; e.p.pulseOn = true; e.p.pwm = 0.6f; e.p.subOn = true; e.p.subLevel = 0.3f; e.p.cutoff = 0.55f;
    e.p.envAmount = 0.3f; e.p.attack = 0.5f; e.p.release = 0.55f; e.p.chorus = 2; e.p.lfoRate = 0.3f;
    e.prepare(sr);
    for (int n : {48, 55, 60, 64}) e.noteOn(n);
    run(2.5f); for (int n : {48, 55, 60, 64}) e.noteOff(n); run(1.5f);

    // 2) Bass: saw + sub, resonance, env sweep, 16'
    e.p = {}; e.p.range = 0; e.p.subOn = true; e.p.subLevel = 0.8f; e.p.cutoff = 0.25f; e.p.resonance = 0.6f;
    e.p.envAmount = 0.55f; e.p.decay = 0.3f; e.p.sustain = 0.2f; e.p.release = 0.15f; e.p.chorus = 0;
    for (int k = 0; k < 8; ++k) { int n = (k % 2) ? 43 : 36; e.noteOn(n); run(0.18f); e.noteOff(n); run(0.07f); }
    run(0.5f);

    // 3) Arpeggio, up&down, 2 octaves, chorus I+II
    e.p = {}; e.p.arpOn = true; e.p.arpMode = 1; e.p.arpRange = 1; e.p.arpRate = 0.55f; e.p.pulseOn = true;
    e.p.sawOn = false; e.p.pwm = 0.3f; e.p.pwmMode = 1; e.p.cutoff = 0.45f; e.p.resonance = 0.4f;
    e.p.envAmount = 0.4f; e.p.decay = 0.25f; e.p.sustain = 0.0f; e.p.chorus = 3;
    run(0.01f);
    for (int n : {57, 60, 64}) e.noteOn(n);
    run(3.0f); for (int n : {57, 60, 64}) e.noteOff(n); run(1.0f);

    // 4) Self-oscillating filter sweep with noise
    e.p = {}; e.p.sawOn = false; e.p.noiseLevel = 0.5f; e.p.resonance = 0.97f; e.p.cutoff = 0.3f;
    e.p.vcfLfo = 0.4f; e.p.lfoRate = 0.2f; e.p.chorus = 1; e.p.vcaMode = 1;
    e.noteOn(60); run(3.0f); e.noteOff(60); run(0.5f);

    float peak = 0; double rms = 0; bool bad = false;
    for (size_t i = 0; i < L.size(); ++i) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) bad = true;
        peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
        rms += (double)L[i] * L[i];
    }
    rms = std::sqrt(rms / (double)L.size());
    std::printf("samples=%zu peak=%.3f rms=%.4f nan=%d\n", L.size(), peak, rms, bad);
    writeWav("voda_demo.wav", L, R, sr);
    return bad ? 1 : 0;
}
