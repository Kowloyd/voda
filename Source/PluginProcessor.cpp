#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPatches.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
    // Knobs are 0..1 internally, shown 0..10 like a classic slider panel.
    std::unique_ptr<juce::AudioParameterFloat> knob (const juce::String& id, const juce::String& name, float def)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [] (float v, int) { return juce::String (v * 10.0f, 1); }));
    }
    std::unique_ptr<juce::AudioParameterChoice> choice (const juce::String& id, const juce::String& name,
                                                        juce::StringArray items, int def)
    {
        return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def);
    }
    std::unique_ptr<juce::AudioParameterBool> toggle (const juce::String& id, const juce::String& name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
    }

}

APVTS::ParameterLayout VodaProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    // ARP
    l.add (toggle ("arpOn", "Arp On", false));
    l.add (choice ("arpMode", "Arp Mode", { "Up", "Up & Down", "Down" }, 0));
    l.add (choice ("arpRange", "Arp Range", { "1", "2", "3" }, 0));
    l.add (knob   ("arpRate", "Arp Rate", 0.5f));
    l.add (toggle ("arpSync", "Arp Sync 1/16", false));
    // LFO
    l.add (knob ("lfoRate", "LFO Rate", 0.4f));
    l.add (knob ("lfoDelay", "LFO Delay", 0.0f));
    l.add (choice ("lfoTrigMode", "LFO Trig Mode", { "AUTO", "MAN" }, 0));
    l.add (toggle ("lfoTrigger", "LFO Trigger", false));
    // DCO
    l.add (choice ("range", "DCO Range", { "16'", "8'", "4'" }, 1));
    l.add (choice ("octave", "Octave Transpose", { "DOWN", "NORM", "UP" }, 1));
    l.add (knob   ("dcoLfo", "DCO LFO", 0.0f));
    l.add (knob   ("pwm", "PWM", 0.0f));
    l.add (choice ("pwmMode", "PWM Mode", { "ENV", "MAN", "LFO" }, 2));
    l.add (toggle ("pulseOn", "Pulse", false));
    l.add (toggle ("sawOn", "Saw", true));
    l.add (toggle ("subOn", "Sub Osc On", false));
    l.add (knob   ("subLevel", "Sub Osc", 0.0f));
    l.add (knob   ("noiseLevel", "Noise", 0.0f));
    // HPF
    l.add (choice ("hpf", "HPF", { "0 (Boost)", "1 (Flat)", "2", "3" }, 1));
    // VCF
    l.add (knob   ("cutoff", "Cutoff", 0.7f));
    l.add (knob   ("resonance", "Resonance", 0.0f));
    l.add (choice ("envPolarity", "Env Polarity", { "Positive", "Negative" }, 0));
    l.add (knob   ("envAmount", "Env Amount", 0.0f));
    l.add (knob   ("vcfLfo", "VCF LFO", 0.0f));
    l.add (knob   ("kybd", "Key Follow", 0.0f));
    // VCA
    l.add (choice ("vcaMode", "VCA Mode", { "Env", "Gate" }, 0));
    l.add (knob   ("vcaLevel", "VCA Level", 0.7f));
    // ENV
    l.add (knob ("attack", "Attack", 0.0f));
    l.add (knob ("decay", "Decay", 0.3f));
    l.add (knob ("sustain", "Sustain", 0.8f));
    l.add (knob ("release", "Release", 0.25f));
    // CHORUS
    l.add (choice ("chorus", "Chorus", { "Off", "I", "II", "I+II" }, 1));
    // PERFORMANCE
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bendRange", 1 }, "Bend Sens DCO",
                                                        juce::NormalisableRange<float> (0.0f, 12.0f, 1.0f), 2.0f));
    l.add (knob ("bendVcf", "Bend Sens VCF", 0.0f));
    l.add (knob ("master", "Volume", 0.8f));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tune", 1 }, "Tune",
               juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
               juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                   [] (float v, int) { return juce::String (juce::roundToInt (v * 50.0f)) + " ct"; })));
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "transpose", 1 }, "Key Transpose", -12, 12, 0));
    l.add (toggle ("hold", "Hold", false));
    return l;
}

VodaProcessor::VodaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (auto& id : patchParamIds())
        apvts.addParameterListener (id, this);
    initMemory();
    loadSlot (0);
}

VodaProcessor::~VodaProcessor()
{
    for (auto& id : patchParamIds())
        apvts.removeParameterListener (id, this);
}

// Panel controls that are NOT part of a patch (like on the hardware): volume, tune,
// key transpose, octave transpose, bend sensitivities, hold and the LFO trigger button.
const juce::StringArray& VodaProcessor::patchParamIds()
{
    static const juce::StringArray ids {
        "arpOn", "arpMode", "arpRange", "arpRate", "arpSync",
        "octave", "lfoRate", "lfoDelay", "lfoTrigMode",
        "range", "dcoLfo", "pwm", "pwmMode", "pulseOn", "sawOn", "subOn", "subLevel", "noiseLevel",
        "hpf", "cutoff", "resonance", "envPolarity", "envAmount", "vcfLfo", "kybd",
        "vcaMode", "vcaLevel", "attack", "decay", "sustain", "release", "chorus" };
    return ids;
}

void VodaProcessor::initMemory()
{
    slots.assign ((size_t) numSlots, {});
    slotNames.clear();
    const auto& ids = patchParamIds();
    for (int s = 0; s < numSlots; ++s)
    {
        std::vector<float> v;
        for (auto& id : ids) v.push_back (apvts.getParameter (id)->getDefaultValue());
        juce::String name = "Init";
        if (s < (int) factoryPatches().size())
        {
            name = factoryPatches()[(size_t) s].name;
            for (auto& [pid, value] : factoryPatches()[(size_t) s].values)
            {
                const int idx = ids.indexOf (pid);
                if (idx >= 0) v[(size_t) idx] = apvts.getParameter (pid)->convertTo0to1 (value);
            }
        }
        slots[(size_t) s] = std::move (v);
        slotNames.add (name);
    }
}

void VodaProcessor::loadSlot (int slot)
{
    if (! juce::isPositiveAndBelow (slot, numSlots)) return;
    currentSlot = slot;
    loading = true;
    const auto& ids = patchParamIds();
    for (int i = 0; i < ids.size(); ++i)
        if (auto* rp = apvts.getParameter (ids[i]))
            rp->setValueNotifyingHost (slots[(size_t) slot][(size_t) i]);
    loading = false;
    manual = false;
    edited = false;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void VodaProcessor::writeSlot (int slot)
{
    if (! juce::isPositiveAndBelow (slot, numSlots)) return;
    const auto& ids = patchParamIds();
    for (int i = 0; i < ids.size(); ++i)
        slots[(size_t) slot][(size_t) i] = apvts.getParameter (ids[i])->getValue();
    if (slotNames[slot] == "Init") slotNames.set (slot, "User");
    currentSlot = slot;
    manual = false;
    edited = false;
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void VodaProcessor::setManual()
{
    // panel = sound (all current knob positions are live); display shows manual mode
    manual = true;
}

void VodaProcessor::parameterChanged (const juce::String&, float)
{
    if (! loading) edited = true;
}

juce::String VodaProcessor::getSlotName (int slot) const
{
    return juce::isPositiveAndBelow (slot, numSlots) ? slotNames[slot] : juce::String();
}

const juce::String VodaProcessor::getProgramName (int index)
{
    if (! juce::isPositiveAndBelow (index, numSlots)) return {};
    return juce::String (index / numPatches + 1) + juce::String (index % numPatches + 1) + " " + slotNames[index];
}

void VodaProcessor::changeProgramName (int index, const juce::String& name)
{
    if (juce::isPositiveAndBelow (index, numSlots)) slotNames.set (index, name);
}

bool VodaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void VodaProcessor::prepareToPlay (double sampleRate, int)
{
    pullParams();
    engine.prepare (sampleRate);
    keyboardState.reset();
}

void VodaProcessor::pullParams()
{
    auto f = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto i = [&] (const char* id) { return (int) std::lround (f (id)); };
    auto b = [&] (const char* id) { return f (id) > 0.5f; };

    auto& p = engine.p;
    p.arpOn = b ("arpOn");     p.arpMode = i ("arpMode");   p.arpRange = i ("arpRange");
    p.arpRate = f ("arpRate"); p.hold = b ("hold");   p.arpSync = b ("arpSync");
    p.lfoRate = f ("lfoRate"); p.lfoDelay = f ("lfoDelay");
    p.lfoTrigMode = i ("lfoTrigMode"); p.lfoTrigger = b ("lfoTrigger");
    p.octave = i ("octave");   p.subOn = b ("subOn");       p.bendVcf = f ("bendVcf");
    p.range = i ("range");     p.dcoLfo = f ("dcoLfo");     p.pwm = f ("pwm");   p.pwmMode = i ("pwmMode");
    p.pulseOn = b ("pulseOn"); p.sawOn = b ("sawOn");       p.subLevel = f ("subLevel"); p.noiseLevel = f ("noiseLevel");
    p.hpf = i ("hpf");
    p.cutoff = f ("cutoff");   p.resonance = f ("resonance"); p.envPolarity = i ("envPolarity");
    p.envAmount = f ("envAmount"); p.vcfLfo = f ("vcfLfo"); p.kybd = f ("kybd");
    p.vcaMode = i ("vcaMode"); p.vcaLevel = f ("vcaLevel");
    p.attack = f ("attack");   p.decay = f ("decay");       p.sustain = f ("sustain"); p.release = f ("release");
    p.chorus = i ("chorus");
    p.bendRange = f ("bendRange");
    p.master = f ("master");
    p.tune = f ("tune");
    p.transpose = i ("transpose");
}

void VodaProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                 engine.noteOn (m.getNoteNumber());
    else if (m.isNoteOff())           engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())        engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isControllerOfType (1)) engine.modWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isSustainPedalOn())    engine.sustainPedal (true);
    else if (m.isSustainPedalOff())   engine.sustainPedal (false);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
}

void VodaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);
    pullParams();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            engine.setHostTempo (pos->getBpm().orFallback (0.0), pos->getBpm().hasValue());

    buffer.clear();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    juce::HeapBlock<float> scratch;
    if (R == nullptr) { scratch.allocate ((size_t) numSamples, true); R = scratch.get(); }

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, numSamples, meta.samplePosition);
        if (t > pos) { engine.render (L + pos, R + pos, t - pos); pos = t; }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples) engine.render (L + pos, R + pos, numSamples - pos);

    if (buffer.getNumChannels() == 1)
        for (int s = 0; s < numSamples; ++s) L[s] = 0.5f * (L[s] + R[s]);

    // meters for the GUI
    float pl = 0, pr = 0;
    for (int s = 0; s < numSamples; ++s) { pl = juce::jmax (pl, std::abs (L[s])); pr = juce::jmax (pr, std::abs (R[s])); }
    meterL.store (pl);
    meterR.store (pr);
    lfoMeter.store (engine.getLfo());
    arpLamp.store (engine.arpStepLamp());
}

// ------------------------------------------------------------------ state
void VodaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("slot", currentSlot, nullptr);
    state.setProperty ("manual", manual.load(), nullptr);
    state.setProperty ("zoom", zoomIndex, nullptr);
    juce::ValueTree mem ("MEMORY");
    for (int s = 0; s < numSlots; ++s)
    {
        juce::StringArray vals;
        for (float v : slots[(size_t) s]) vals.add (juce::String (v, 5));
        juce::ValueTree slot ("SLOT");
        slot.setProperty ("name", slotNames[s], nullptr);
        slot.setProperty ("values", vals.joinIntoString (","), nullptr);
        mem.appendChild (slot, nullptr);
    }
    state.removeChild (state.getChildWithName ("MEMORY"), nullptr);
    state.appendChild (mem, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VodaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);

    auto mem = tree.getChildWithName ("MEMORY");
    for (int s = 0; s < juce::jmin (numSlots, mem.getNumChildren()); ++s)
    {
        auto slot = mem.getChild (s);
        auto vals = juce::StringArray::fromTokens (slot.getProperty ("values").toString(), ",", "");
        if (vals.size() == patchParamIds().size())
            for (int i = 0; i < vals.size(); ++i) slots[(size_t) s][(size_t) i] = vals[i].getFloatValue();
        slotNames.set (s, slot.getProperty ("name", slotNames[s]).toString());
    }
    tree.removeChild (mem, nullptr);
    currentSlot = juce::jlimit (0, numSlots - 1, (int) tree.getProperty ("slot", 0));
    loading = true;
    apvts.replaceState (tree);
    loading = false;
    manual = (bool) tree.getProperty ("manual", false);
    zoomIndex = juce::jlimit (0, 4, (int) tree.getProperty ("zoom", 2));
    edited = false;
}

juce::AudioProcessorEditor* VodaProcessor::createEditor() { return new VodaEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VodaProcessor(); }
