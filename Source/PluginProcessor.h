#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class VodaProcessor : public juce::AudioProcessor,
                          private juce::AudioProcessorValueTreeState::Listener
{
public:
    static constexpr int numBanks = 7, numPatches = 8, numSlots = numBanks * numPatches;

    VodaProcessor();
    ~VodaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VODA"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    // host programs = the 56 memory slots
    int getNumPrograms() override { return numSlots; }
    int getCurrentProgram() override { return currentSlot; }
    void setCurrentProgram (int index) override { loadSlot (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& name) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- patch memory (BANK / PATCH / WRITE / MANUAL)
    void loadSlot (int slot);
    void writeSlot (int slot);
    void setManual();
    juce::String getSlotName (int slot) const;
    bool isManual() const   { return manual.load(); }
    bool isEdited() const   { return edited.load(); }
    static const juce::StringArray& patchParamIds();   // parameters stored in a patch

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    // read by the editor's meters / lamps
    std::atomic<float> meterL { 0.0f }, meterR { 0.0f }, lfoMeter { 0.0f };
    std::atomic<bool>  arpLamp { false };

    int zoomIndex = 2;   // GUI zoom (index into 50/75/100/125/150 %), saved with the state

    // test hook: render without a host
    voda::Engine& getEngine() { return engine; }

private:
    void pullParams();
    void handleMidi (const juce::MidiMessage& m);
    void parameterChanged (const juce::String&, float) override;
    void initMemory();

    voda::Engine engine;
    int currentSlot = 0;
    std::atomic<bool> manual { false }, edited { false };
    bool loading = false;
    std::vector<std::vector<float>> slots;   // normalised values, patchParamIds() order
    juce::StringArray slotNames;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VodaProcessor)
};
