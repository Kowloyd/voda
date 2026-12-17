// VODA — automated proof that every panel control works.
//
//  1. GUI  -> parameter : every knob/selector/button on the panel is turned through the GUI
//                         and the bound plugin parameter must follow.
//  2. param -> sound    : for every parameter two renders are made through the real
//                         processBlock(); a measured property of the sound must move the
//                         expected way (pitch, brightness, level, attack time, stereo width ...).
//  3. selectors         : every position of every multi-position selector gives a distinct sound.
//  4. VU meters         : processor peak = buffer peak, needle follows level, LFO meter swings.
//  5. memory            : factory patches, WRITE/MANUAL/BANK/PATCH, save/restore of the state.
//
// Build (see README):  cmake --build build --target VodaTests  &&  ./VodaTests  [report.md]
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <functional>
#include <map>

using namespace juce;

namespace
{
constexpr double fs = 48000.0;
constexpr int block = 512;

struct Render { std::vector<float> L, R; };

struct Scenario
{
    std::map<String, float> set;          // real-unit values
    std::vector<int> notes { 48 };
    double length = 1.5, offAt = 1.0;
    float bend = 0.0f;                    // -1..1 pitch wheel
    double hostBpm = 0.0;
};

void setParam (VodaProcessor& p, const String& id, float realValue)
{
    auto* rp = p.apvts.getParameter (id);
    jassert (rp != nullptr);
    rp->setValueNotifyingHost (rp->convertTo0to1 (realValue));
}

void resetToDefaults (VodaProcessor& p)
{
    for (auto* prm : p.getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    setParam (p, "chorus", 0);              // isolate each test from the chorus unless it asks for it
}

Render render (const Scenario& sc)
{
    auto proc = std::make_unique<VodaProcessor>();   // fresh instance = deterministic start
    resetToDefaults (*proc);
    for (auto& [k, v] : sc.set) setParam (*proc, k, v);
    proc->prepareToPlay (fs, block);
    if (sc.hostBpm > 0) proc->getEngine().setHostTempo (sc.hostBpm, true);

    Render r;
    AudioBuffer<float> buf (2, block);
    const int total = (int) (sc.length * fs), offSample = (int) (sc.offAt * fs);
    for (int pos = 0; pos < total; pos += block)
    {
        MidiBuffer midi;
        if (pos == 0)
        {
            if (sc.bend != 0.0f) midi.addEvent (MidiMessage::pitchWheel (1, jlimit (0, 16383, (int) (8192 + sc.bend * 8191))), 0);
            for (int n : sc.notes) midi.addEvent (MidiMessage::noteOn (1, n, (uint8) 100), 0);
        }
        if (offSample >= pos && offSample < pos + block)
            for (int n : sc.notes) midi.addEvent (MidiMessage::noteOff (1, n), offSample - pos);
        proc->processBlock (buf, midi);
        for (int i = 0; i < block; ++i) { r.L.push_back (buf.getSample (0, i)); r.R.push_back (buf.getSample (1, i)); }
    }
    return r;
}

// ------------------------------------------------------------------ measurements
std::vector<float> mono (const Render& r, double t0 = 0, double t1 = 1e9)
{
    std::vector<float> m;
    const size_t a = (size_t) (t0 * fs), b = std::min (r.L.size(), (size_t) (t1 * fs));
    for (size_t i = a; i < b; ++i) m.push_back (0.5f * (r.L[i] + r.R[i]));
    return m;
}
double rms (const std::vector<float>& x)
{
    double s = 0; for (float v : x) s += (double) v * v;
    return x.empty() ? 0 : std::sqrt (s / (double) x.size());
}
double brightness (const std::vector<float>& x)   // high-frequency content: rms(dx)/rms(x)
{
    if (x.size() < 2) return 0;
    double d = 0; for (size_t i = 1; i < x.size(); ++i) { double v = x[i] - x[i - 1]; d += v * v; }
    const double base = rms (x);
    return base < 1e-9 ? 0 : std::sqrt (d / (double) (x.size() - 1)) / base;
}
double pitchOf (const std::vector<float>& x)     // normalised autocorrelation pitch, Hz
{
    const int n = (int) std::min<size_t> (x.size(), 4096);
    if (n < 1024) return 0;
    const int maxLag = std::min (n / 2, (int) (fs / 25));
    std::vector<double> c ((size_t) maxLag + 2, 0.0);
    for (int lag = 1; lag <= maxLag + 1; ++lag)
    {
        double s = 0, e1 = 0, e2 = 0;
        for (int i = 0; i + lag < n; ++i) { s += x[(size_t) i] * x[(size_t) (i + lag)]; e1 += x[(size_t) i] * x[(size_t) i]; e2 += x[(size_t) (i + lag)] * x[(size_t) (i + lag)]; }
        c[(size_t) lag - 1] = s / std::sqrt (e1 * e2 + 1e-12);
    }
    auto C = [&] (int lag) { return c[(size_t) lag - 1]; };
    int start = 1;
    while (start < maxLag && C (start) > 0.2) ++start;           // leave the zero-lag hump
    double mx = -1;
    for (int lag = start; lag <= maxLag; ++lag) mx = std::max (mx, C (lag));
    if (mx < 0.3) return 0;
    for (int lag = start + 1; lag < maxLag; ++lag)                // earliest peak near the maximum
        if (C (lag) >= 0.9 * mx && C (lag) >= C (lag - 1) && C (lag) >= C (lag + 1))
        {
            const double a = C (lag - 1), b = C (lag), cc = C (lag + 1);
            const double den = a - 2 * b + cc;
            const double off = std::abs (den) > 1e-12 ? 0.5 * (a - cc) / den : 0.0;
            return fs / ((double) lag + off);
        }
    return 0;
}
std::vector<double> frames (const std::vector<float>& x, int hop, std::function<double (const std::vector<float>&)> f, int win = 0)
{
    std::vector<double> out;
    if (win == 0) win = hop;
    for (size_t i = 0; i + (size_t) win <= x.size(); i += (size_t) hop)
        out.push_back (f (std::vector<float> (x.begin() + (long) i, x.begin() + (long) i + win)));
    return out;
}
double stdev (const std::vector<double>& v)
{
    if (v.empty()) return 0;
    double m = 0; for (double a : v) m += a; m /= (double) v.size();
    double s = 0; for (double a : v) s += (a - m) * (a - m);
    return std::sqrt (s / (double) v.size());
}
double attackTime (const Render& r)
{
    auto env = frames (mono (r), 240, rms);
    double peak = 0; for (double e : env) peak = std::max (peak, e);
    for (size_t i = 0; i < env.size(); ++i) if (env[i] >= 0.9 * peak) return (double) i * 240 / fs;
    return 0;
}
double releaseTail (const Render& r, double offAt)
{
    auto env = frames (mono (r, offAt), 240, rms);
    if (env.empty()) return 0;
    const double ref = env[0];
    for (size_t i = 0; i < env.size(); ++i) if (env[i] < 0.05 * ref) return (double) i * 240 / fs;
    return (double) env.size() * 240 / fs;
}
double stereoWidth (const Render& r)
{
    double d = 0, s = 0;
    for (size_t i = 0; i < r.L.size(); ++i) { double a = r.L[i] - r.R[i], b = r.L[i] + r.R[i]; d += a * a; s += b * b; }
    return s < 1e-12 ? 0 : std::sqrt (d / s);
}
int onsets (const Render& r)       // notes started: envelope crosses 50 % after falling under 25 %
{
    auto env = frames (mono (r), 480, rms);
    double peak = 0; for (double e : env) peak = std::max (peak, e);
    int n = 0; bool armed = true;
    for (double e : env)
    {
        if (armed && e > 0.5 * peak) { ++n; armed = false; }
        if (! armed && e < 0.25 * peak) armed = true;
    }
    return n;
}
double pitchWobble (const Render& r, double t0, double t1)
{
    auto x = mono (r, t0, t1);
    auto p = frames (x, 1024, pitchOf, 2048);
    std::vector<double> semis;
    for (double f : p) if (f > 0) semis.push_back (12.0 * std::log2 (f / 440.0));
    return stdev (semis);
}
double modRate (const Render& r)   // how often the pitch crosses its mean, per second / 2
{
    auto x = mono (r, 0.2, 1.0);
    auto p = frames (x, 256, pitchOf, 2048);
    double m = 0; int n = 0; for (double f : p) if (f > 0) { m += f; ++n; }
    if (n == 0) return 0;
    m /= n;
    int crossings = 0;
    for (size_t i = 1; i < p.size(); ++i) if ((p[i] - m) * (p[i - 1] - m) < 0) ++crossings;
    return crossings / 2.0 / 0.8;
}
double difference (const Render& a, const Render& b)
{
    double d = 0, e = 0;
    for (size_t i = 0; i < std::min (a.L.size(), b.L.size()); ++i)
    {
        d += std::pow (a.L[i] - b.L[i], 2) + std::pow (a.R[i] - b.R[i], 2);
        e += std::pow (a.L[i], 2) + std::pow (b.L[i], 2) + std::pow (a.R[i], 2) + std::pow (b.R[i], 2);
    }
    return e < 1e-12 ? 0 : std::sqrt (d / e);
}

// ------------------------------------------------------------------ report
struct Report
{
    String md;
    int pass = 0, fail = 0;
    void line (const String& s) { md << s << "\n"; std::printf ("%s\n", s.toRawUTF8()); }
    void check (bool ok, const String& row) { (ok ? pass : fail)++; line ("| " + String (ok ? "PASS" : "**FAIL**") + " " + row); }
};

String fmt (double v) { return std::abs (v) >= 100 ? String (v, 1) : String (v, 3); }
}

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);   // unbuffered: a crash log shows the exact test
    ScopedJuceInitialiser_GUI gui;
    Report rep;
    rep.line ("# VODA - test izvjestaj");
    rep.line ("");

    // ================================================================ 1. GUI -> parameter
    {
        VodaProcessor proc;
        proc.prepareToPlay (fs, block);
        std::unique_ptr<VodaEditor> ed (dynamic_cast<VodaEditor*> (proc.createEditor()));
        auto& ch = ed->getChassis();
        rep.line ("## 1. Kontrola na panelu -> parametar plugina");
        rep.line ("");
        rep.line ("| Rezultat | Kontrola | Parametar | na minimumu | na maksimumu |");
        rep.line ("|---|---|---|---|---|");
        int bound = 0;
        for (auto& it : ch.items)
        {
            if (it.slider == nullptr || it.paramId.isEmpty()) continue;
            ++bound;
            auto* rp = proc.apvts.getParameter (it.paramId);
            it.slider->setValue (it.slider->getMinimum(), sendNotificationSync);
            const String atMin = rp->getCurrentValueAsText();
            const float v0 = rp->getValue();
            it.slider->setValue (it.slider->getMaximum(), sendNotificationSync);
            const String atMax = rp->getCurrentValueAsText();
            const float v1 = rp->getValue();
            const bool ok = v0 < 0.001f && v1 > 0.999f;
            String label = it.section + " / ";
            if (auto* k = dynamic_cast<retro::Knob*> (it.slider)) label << k->label;
            else if (auto* s = dynamic_cast<retro::Selector*> (it.slider)) label << s->label;
            else if (auto* b = dynamic_cast<retro::PushButton*> (it.slider)) label << b->label;
            else if (auto* l = dynamic_cast<retro::LatchButton*> (it.slider)) label << l->label;
            rep.check (ok, "| " + label + " | `" + it.paramId + "` | " + atMin + " | " + atMax + " |");
        }
        // every parameter must be on the panel
        StringArray onPanel;
        for (auto& it : ch.items) if (it.paramId.isNotEmpty()) onPanel.add (it.paramId);
        StringArray missing;
        for (auto* prm : proc.getParameters())
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
                if (! onPanel.contains (rp->getParameterID())) missing.add (rp->getParameterID());
        rep.line ("");
        rep.check (missing.isEmpty(), "| svi parametri imaju kontrolu na panelu (" + String (bound) + " kontrola)"
                                      + (missing.isEmpty() ? String() : " nedostaju: " + missing.joinIntoString (", ")) + " | | | |");
        rep.line ("");
    }

    // ================================================================ 2. parameter -> sound
    struct T { String id, what; Scenario base; float lo, hi; std::function<double (const Render&)> m; int expect; String unit; };
    auto P = [] (std::map<String, float> s, std::vector<int> notes = { 48 }) { Scenario sc; sc.set = s; sc.notes = notes; return sc; };
    auto pitch = [] (const Render& r) { return pitchOf (mono (r, 0.3, 0.6)); };
    auto level = [] (const Render& r) { return rms (mono (r, 0.2, 0.9)); };
    auto bright = [] (const Render& r) { return brightness (mono (r, 0.2, 0.9)); };
    auto brightEarly = [] (const Render& r) { return brightness (mono (r, 0.02, 0.12)); };

    std::vector<T> tests {
        { "arpOn", "broj nota (onseta)", P ({}, { 48, 52, 55 }), 0, 1, [] (const Render& r) { return (double) onsets (r); }, +1, "" },
        { "arpMode", "visina prvog koraka", P ({ { "arpOn", 1 } }, { 48, 52, 55 }), 0, 2, [] (const Render& r) { return pitchOf (mono (r, 0.0, 0.06)); }, +1, "Hz" },
        { "arpRange", "najvisa nota u sekvenci", P ({ { "arpOn", 1 }, { "arpRate", 0.8f } }, { 48, 52, 55 }), 0, 2,
            [] (const Render& r) { double mx = 0; for (double f : frames (mono (r, 0, 1.0), 1024, pitchOf, 2048)) mx = std::max (mx, f); return mx; }, +1, "Hz" },
        { "arpRate", "broj koraka", P ({ { "arpOn", 1 } }, { 48, 55 }), 0.2f, 0.8f, [] (const Render& r) { return (double) onsets (r); }, +1, "" },
        { "lfoRate", "brzina vibrata", P ({ { "dcoLfo", 1 } }), 0.25f, 0.6f, modRate, +1, "Hz" },
        { "lfoDelay", "vibrato u prvih 0.4 s", P ({ { "dcoLfo", 1 }, { "lfoRate", 0.6f } }), 0, 1,
            [] (const Render& r) { return pitchWobble (r, 0.0, 0.4); }, -1, "polut." },
        { "lfoTrigMode", "vibrato (bez TRIGGER-a)", P ({ { "dcoLfo", 1 }, { "lfoRate", 0.6f } }), 0, 1,
            [] (const Render& r) { return pitchWobble (r, 0.1, 0.9); }, -1, "polut." },
        { "lfoTrigger", "vibrato u MAN modu", P ({ { "dcoLfo", 1 }, { "lfoRate", 0.6f }, { "lfoTrigMode", 1 } }), 0, 1,
            [] (const Render& r) { return pitchWobble (r, 0.1, 0.9); }, +1, "polut." },
        { "range", "visina tona (16' -> 4')", P ({}), 0, 2, pitch, +1, "Hz" },
        { "octave", "visina tona (DOWN -> UP)", P ({}), 0, 2, pitch, +1, "Hz" },
        { "dcoLfo", "dubina vibrata", P ({ { "lfoRate", 0.6f } }), 0, 1, [] (const Render& r) { return pitchWobble (r, 0.1, 0.9); }, +1, "polut." },
        { "pwm", "boja (sirina pulsa)", P ({ { "sawOn", 0 }, { "pulseOn", 1 }, { "pwmMode", 1 }, { "cutoff", 1 } }), 0, 0.9f, bright, +1, "" },
        { "pwmMode", "promjena boje kroz vrijeme", P ({ { "sawOn", 0 }, { "pulseOn", 1 }, { "pwm", 0.8f }, { "lfoRate", 0.5f }, { "cutoff", 1 } }), 1, 2,
            [] (const Render& r) { return stdev (frames (mono (r, 0.1, 0.9), 1200, brightness)); }, +1, "" },
        { "pulseOn", "nivo (samo puls)", P ({ { "sawOn", 0 } }), 0, 1, level, +1, "rms" },
        { "sawOn", "nivo (samo testera)", P ({}), 0, 1, level, +1, "rms" },
        { "subOn", "nivo suba", P ({ { "sawOn", 0 }, { "subLevel", 1 } }), 0, 1, level, +1, "rms" },
        { "subLevel", "nivo suba", P ({ { "sawOn", 0 }, { "subOn", 1 } }), 0, 1, level, +1, "rms" },
        { "noiseLevel", "nivo suma", P ({ { "sawOn", 0 } }), 0, 1, level, +1, "rms" },
        { "hpf", "visoki tonovi / ukupno (0 -> 3)", P ({}, { 36 }), 0, 3, bright, +1, "" },
        { "cutoff", "svjetlina", P ({}), 0.3f, 0.8f, bright, +1, "" },
        { "resonance", "samooscilacija filtera (bez oscilatora)", P ({ { "sawOn", 0 }, { "noiseLevel", 0.003f }, { "cutoff", 0.55f } }), 0, 1, level, +1, "rms" },
        { "envPolarity", "svjetlina na pocetku tona", P ({ { "envAmount", 0.6f }, { "cutoff", 0.5f }, { "decay", 0.5f }, { "sustain", 0 } }), 0, 1, brightEarly, -1, "" },
        { "envAmount", "svjetlina na pocetku tona", P ({ { "cutoff", 0.3f }, { "decay", 0.5f }, { "sustain", 0 } }), 0, 0.8f, brightEarly, +1, "" },
        { "vcfLfo", "pulsiranje svjetline", P ({ { "cutoff", 0.45f }, { "lfoRate", 0.45f } }), 0, 1,
            [] (const Render& r) { return stdev (frames (mono (r, 0.1, 0.9), 1200, brightness)); }, +1, "" },
        { "kybd", "nivo visoke note iznad cutoffa", P ({ { "cutoff", 0.4f } }, { 84 }), 0, 1, level, +1, "rms" },
        { "vcaMode", "nivo u prvih 30 ms (spori attack)", P ({ { "attack", 0.8f } }), 0, 1, [] (const Render& r) { return rms (mono (r, 0.0, 0.03)); }, +1, "rms" },
        { "vcaLevel", "nivo", P ({}), 0.2f, 1, level, +1, "rms" },
        { "attack", "vrijeme do 90 %", P ({}), 0, 0.6f, attackTime, +1, "s" },
        { "decay", "nivo 0.3-0.8 s (sustain 0)", P ({ { "sustain", 0 } }), 0.3f, 0.7f, [] (const Render& r) { return rms (mono (r, 0.3, 0.8)); }, +1, "rms" },
        { "sustain", "nivo dok se drzi", P ({}), 0.2f, 1, level, +1, "rms" },
        { "release", "trajanje repa", P ({}), 0.2f, 0.6f, [] (const Render& r) { return releaseTail (r, 1.0); }, +1, "s" },
        { "chorus", "stereo sirina (OFF -> I)", P ({}), 0, 1, stereoWidth, +1, "" },
        { "master", "izlazni nivo", P ({}), 0.3f, 1, level, +1, "rms" },
        { "tune", "visina tona (-50 -> +50 centi)", P ({}), -1, 1, pitch, +1, "Hz" },
        { "transpose", "visina tona (-12 -> +12)", P ({}), -12, 12, pitch, +1, "Hz" },
        { "hold", "nivo poslije pustanja tipke", [] { Scenario s; s.offAt = 0.3; return s; }(), 0, 1,
            [] (const Render& r) { return rms (mono (r, 0.9, 1.4)); }, +1, "rms" },
    };
    // pitch-bend dependent tests
    { Scenario s; s.bend = 1.0f; tests.push_back ({ "bendRange", "visina tona sa bendom na max", s, 0, 12, pitch, +1, "Hz" }); }
    { Scenario s; s.bend = 1.0f; s.set = { { "cutoff", 0.35f } }; tests.push_back ({ "bendVcf", "svjetlina sa bendom na max", s, 0, 1, bright, +1, "" }); }
    { Scenario s; s.notes = { 48, 55 }; s.set = { { "arpOn", 1 }, { "arpRate", 0.3f } }; s.hostBpm = 300;
      tests.push_back ({ "arpSync", "broj koraka (INT -> HOST 300 BPM)", s, 0, 1, [] (const Render& r) { return (double) onsets (r); }, +1, "" }); }

    rep.line ("## 2. Parametar -> zvuk (svaki parametar, dva rendera kroz processBlock)");
    rep.line ("");
    rep.line ("| Rezultat | Parametar | Sta se mjeri | vrijednost A | vrijednost B | izmjereno A | izmjereno B | razlika signala |");
    rep.line ("|---|---|---|---|---|---|---|---|");
    StringArray tested;
    for (auto& t : tests)
    {
        std::printf ("  ... %s\n", t.id.toRawUTF8());
        Scenario a = t.base, b = t.base;
        a.set[t.id] = t.lo; b.set[t.id] = t.hi;
        auto ra = render (a), rb = render (b);
        const double ma = t.m (ra), mb = t.m (rb), d = difference (ra, rb);
        bool ok = d > 0.01;
        if (t.expect > 0) ok = ok && mb > ma * 1.04 + 1e-6;
        if (t.expect < 0) ok = ok && mb < ma * 0.96 - 1e-9;
        tested.add (t.id);
        rep.check (ok, "| `" + t.id + "` | " + t.what + " | " + fmt (t.lo) + " | " + fmt (t.hi) + " | " + fmt (ma) + " " + t.unit
                       + " | " + fmt (mb) + " " + t.unit + " | " + String (d * 100.0, 1) + " % |");
    }
    {
        VodaProcessor proc;
        StringArray untested;
        for (auto* prm : proc.getParameters())
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
                if (! tested.contains (rp->getParameterID())) untested.add (rp->getParameterID());
        rep.line ("");
        rep.check (untested.isEmpty(), "| svaki parametar ima zvucni test" + (untested.isEmpty() ? String() : ": nedostaju " + untested.joinIntoString (", ")) + " | | | | | | |");
    }
    rep.line ("");

    // ================================================================ 3. every selector position is distinct
    rep.line ("## 3. Svaka pozicija svakog selektora daje drugaciji zvuk");
    rep.line ("");
    rep.line ("| Rezultat | Selektor | pozicije | najmanja razlika izmedju dvije pozicije |");
    rep.line ("|---|---|---|---|");
    struct S { String id; Scenario base; };
    std::vector<S> sels {
        { "arpMode", P ({ { "arpOn", 1 } }, { 48, 52, 55 }) }, { "arpRange", P ({ { "arpOn", 1 }, { "arpRate", 0.8f } }, { 48, 52, 55 }) },
        { "range", P ({}) }, { "octave", P ({}) }, { "pwmMode", P ({ { "sawOn", 0 }, { "pulseOn", 1 }, { "pwm", 0.8f }, { "lfoRate", 0.5f } }) },
        { "hpf", P ({}, { 36 }) }, { "chorus", P ({}) }, { "envPolarity", P ({ { "envAmount", 0.6f }, { "cutoff", 0.5f } }) },
        { "vcaMode", P ({ { "attack", 0.6f } }) }, { "lfoTrigMode", P ({ { "dcoLfo", 1 } }) } };
    for (auto& s : sels)
    {
        VodaProcessor tmp;
        auto* rp = dynamic_cast<RangedAudioParameter*> (tmp.apvts.getParameter (s.id));
        const int n = (int) rp->getNormalisableRange().getRange().getLength() + 1;
        std::vector<Render> rs;
        for (int i = 0; i < n; ++i) { Scenario sc = s.base; sc.set[s.id] = (float) i; rs.push_back (render (sc)); }
        double minD = 1e9;
        for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) minD = std::min (minD, difference (rs[(size_t) i], rs[(size_t) j]));
        rep.check (minD > 0.01, "| `" + s.id + "` | " + String (n) + " | " + String (minD * 100.0, 1) + " % |");
    }
    rep.line ("");

    // ================================================================ 4. VU meters
    rep.line ("## 4. VU metri");
    rep.line ("");
    rep.line ("| Rezultat | Provjera | izmjereno |");
    rep.line ("|---|---|---|");
    {
        VodaProcessor proc;
        resetToDefaults (proc);
        proc.prepareToPlay (fs, block);
        AudioBuffer<float> buf (2, block);
        MidiBuffer none;
        proc.processBlock (buf, none);
        rep.check (proc.meterL.load() < 1e-6f, "| tisina -> OUTPUT metar na nuli | " + String (proc.meterL.load(), 6) + " |");

        MidiBuffer on; on.addEvent (MidiMessage::noteOn (1, 48, (uint8) 100), 0);
        float worst = 0; int blocks = 0;
        for (int b = 0; b < 60; ++b)
        {
            proc.processBlock (buf, b == 0 ? on : none);
            const float truePeak = jmax (buf.getMagnitude (0, 0, block), buf.getMagnitude (1, 0, block));
            worst = jmax (worst, std::abs (truePeak - jmax (proc.meterL.load(), proc.meterR.load())));
            ++blocks;
        }
        rep.check (worst < 1e-6f, "| OUTPUT metar = stvarni vrh signala u svakom bloku (" + String (blocks) + " blokova) | max greska " + String (worst, 8) + " |");

        // level sweep: needle angle must rise with volume
        std::unique_ptr<VodaEditor> ed (dynamic_cast<VodaEditor*> (proc.createEditor()));
        auto& chs = ed->getChassis();
        StringArray readings; bool rising = true; float prev = -1;
        for (float vol : { 0.1f, 0.3f, 0.6f, 1.0f })
        {
            setParam (proc, "master", vol);
            float peak = 0;
            for (int b = 0; b < 20; ++b) { proc.processBlock (buf, none); peak = jmax (peak, proc.meterL.load()); }
            for (int k = 0; k < 80; ++k) chs.updateLive();     // let the needle settle
            const float needle = chs.outMeter.getValue();
            readings.add ("vol " + String (vol, 1) + ": vrh " + String (Decibels::gainToDecibels (peak), 1) + " dB, kazaljka " + String (needle, 3));
            rising = rising && needle > prev; prev = needle;
        }
        rep.check (rising, "| OUTPUT kazaljka raste sa jacinom | " + readings.joinIntoString ("; ") + " |");

        // needle ballistics: must settle to the target
        const float expected = std::sqrt (jlimit (0.0f, 1.6f, jmax (proc.meterL.load(), proc.meterR.load())) / 1.4125f);
        rep.check (std::abs (chs.outMeter.getValue() - expected) < 0.05f,
                   "| kazaljka se smiri na tacnu vrijednost | ocekivano " + String (expected, 3) + ", kazaljka " + String (chs.outMeter.getValue(), 3) + " |");

        // LFO meter swings both ways at the LFO rate
        setParam (proc, "lfoRate", 0.5f);
        float mn = 1, mx = -1; int signChanges = 0; float last = 0;
        for (int b = 0; b < 200; ++b)
        {
            proc.processBlock (buf, none);
            const float v = proc.lfoMeter.load();
            if (b > 0 && v * last < 0) ++signChanges;
            last = v; mn = jmin (mn, v); mx = jmax (mx, v);
        }
        const double secs = 200.0 * block / fs, hz = std::exp (std::log (0.3) + 0.5 * (std::log (20.0) - std::log (0.3)));
        rep.check (mn < -0.9f && mx > 0.9f && std::abs (signChanges / 2.0 / secs - hz) < 0.5,
                   "| LFO metar ide od - do + brzinom LFO-a | min " + String (mn, 2) + ", max " + String (mx, 2) + ", "
                   + String (signChanges / 2.0 / secs, 2) + " Hz (ocekivano " + String (hz, 2) + " Hz) |");

        // render meter faces at three levels for the visual check
        for (auto [lvl, name] : std::vector<std::pair<float, const char*>> { { 0.03f, "low" }, { 0.35f, "mid" }, { 1.3f, "hot" } })
        {
            proc.meterL = lvl; proc.meterR = lvl;
            for (int k = 0; k < 80; ++k) chs.updateLive();
            // software image: CI machines have no GPU for Direct2D/Metal snapshots
            Image img (Image::ARGB, chs.outMeter.getWidth(), chs.outMeter.getHeight(), true, SoftwareImageType());
            { Graphics g (img); chs.outMeter.paintEntireComponent (g, true); }
            File f (File::getCurrentWorkingDirectory().getChildFile (String ("meter_") + name + ".png"));
            f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
        }
    }
    rep.line ("");

    // ================================================================ 5. memory
    rep.line ("## 5. Memorija (BANK / PATCH / WRITE / MANUAL)");
    rep.line ("");
    rep.line ("| Rezultat | Provjera | detalj |");
    rep.line ("|---|---|---|");
    {
        VodaProcessor proc;
        proc.prepareToPlay (fs, block);
        rep.check (proc.getNumPrograms() == 56, "| 56 patcheva (7 banki x 8) | " + String (proc.getNumPrograms()) + " |");
        StringArray names;
        for (int i : { 0, 7, 8, 30, 55 }) names.add (proc.getProgramName (i));
        rep.check (proc.getProgramName (0) == "11 Strings 1" && proc.getProgramName (55) == "78 Synthesizer Drum",
                   "| fabricki patchevi iz uputstva | " + names.joinIntoString (", ") + " |");
        proc.loadSlot (8);   // 21 Piano 1: FREQ 1, ENV 7, KYBD 4, A0 D8 S1.5 R3, chorus OFF
        auto v = [&] (const char* id) { return proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getValue()); };
        rep.check (std::abs (v ("cutoff") - 0.1f) < 1e-3f && std::abs (v ("envAmount") - 0.7f) < 1e-3f && std::abs (v ("decay") - 0.8f) < 1e-3f && v ("chorus") == 0,
                   "| 21 Piano 1 ucitan tacno po tabeli | FREQ " + String (v ("cutoff") * 10, 1) + ", ENV " + String (v ("envAmount") * 10, 1)
                   + ", D " + String (v ("decay") * 10, 1) + ", chorus " + String ((int) v ("chorus")) + " |");

        std::unique_ptr<VodaEditor> ed (dynamic_cast<VodaEditor*> (proc.createEditor()));
        auto& chs = ed->getChassis();
        chs.updateLive();
        rep.check (chs.display->text == "21", "| LED displej pokazuje patch | \"" + chs.display->text + "\" |");

        chs.bankSel->setValue (4, sendNotificationSync);   // bank 5
        chs.patchSel->setValue (7, sendNotificationSync);  // patch 8 -> 58 PWM Chorus
        chs.updateLive();
        rep.check (proc.getCurrentProgram() == 39 && chs.display->text == "58",
                   "| BANK 5 + PATCH 8 ucitava 58 | " + proc.getProgramName (proc.getCurrentProgram()) + ", displej \"" + chs.display->text + "\" |");

        setParam (proc, "cutoff", 0.123f);
        chs.updateLive();
        rep.check (proc.isEdited() && chs.display->dot, "| promjena knoba pali tacku na displeju (edited) | dot=" + String ((int) chs.display->dot) + " |");

        chs.writeBtn->onClick();                         // arm WRITE
        chs.bankSel->setValue (6, sendNotificationSync); // target 77, must NOT load while armed
        chs.patchSel->setValue (6, sendNotificationSync);
        const bool notLoaded = std::abs (v ("cutoff") - 0.123f) < 1e-3f;
        chs.writeBtn->onClick();                         // confirm
        proc.loadSlot (0);
        proc.loadSlot (54);
        rep.check (notLoaded && std::abs (v ("cutoff") - 0.123f) < 2e-3f,
                   "| WRITE -> izbor 77 -> WRITE snima, i patch se vraca tacno | FREQ poslije ponovnog ucitavanja " + String (v ("cutoff") * 10, 2) + " |");

        chs.manualBtn->onClick();
        chs.updateLive();
        rep.check (proc.isManual() && chs.display->text == "--", "| MANUAL -> displej \"--\" | \"" + chs.display->text + "\" |");

        MemoryBlock state;
        proc.getStateInformation (state);
        VodaProcessor other;
        other.setStateInformation (state.getData(), (int) state.getSize());
        other.loadSlot (54);
        const float restored = other.apvts.getParameter ("cutoff")->convertFrom0to1 (other.apvts.getParameter ("cutoff")->getValue());
        rep.check (std::abs (restored - 0.123f) < 2e-3f, "| snimljeni patch prezivi save/load projekta | FREQ " + String (restored * 10, 2) + " |");

        // HOLD from sustain pedal (CC64)
        AudioBuffer<float> buf (2, block);
        resetToDefaults (proc); proc.prepareToPlay (fs, block);
        MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 64, 127), 0); m.addEvent (MidiMessage::noteOn (1, 48, (uint8) 100), 0);
        proc.processBlock (buf, m);
        MidiBuffer off; off.addEvent (MidiMessage::noteOff (1, 48), 0);
        proc.processBlock (buf, off);
        MidiBuffer none; float lvl = 0;
        for (int b = 0; b < 40; ++b) { proc.processBlock (buf, none); lvl = buf.getMagnitude (0, 0, block); }
        rep.check (lvl > 0.05f, "| sustain pedala (CC64) drzi ton kao HOLD | nivo 0.4 s poslije note-off: " + String (lvl, 3) + " |");
    }

    rep.line ("");
    rep.line ("**Ukupno: " + String (rep.pass) + " PASS, " + String (rep.fail) + " FAIL**");
    if (argc > 1)
    {
        File out (File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        out.replaceWithText (rep.md);
    }
    return rep.fail == 0 ? 0 : 1;
}
