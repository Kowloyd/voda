#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// Retro-industrial rack-unit GUI: olive rack ears with chrome handles, cream front panel,
// large bakelite knobs, rotary selectors, illuminated push buttons, LED patch display, analog meters.
namespace retro
{
    class Knob : public juce::Slider
    {
    public:
        Knob (const juce::String& label, bool large = false, juce::StringArray scale = {});
        void paint (juce::Graphics&) override;
        juce::String label;
        bool large;
        juce::StringArray scale;   // printed legends, evenly spread (default 0..10)
    };

    class Selector : public juce::Slider
    {
    public:
        Selector (const juce::String& label, const juce::StringArray& positions);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void selectNext();
        juce::String label;
        juce::StringArray positions;
        juce::Point<float> knobCentre() const;
        float angleFor (int index) const;
    private:
        float knobRadius() const;
        float spread() const;
    };

    // momentary, bound to a bool parameter (LFO TRIGGER)
    class PushButton : public juce::Slider
    {
    public:
        explicit PushButton (const juce::String& label);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override {}
        void mouseUp (const juce::MouseEvent&) override;
        juce::String label;
    };

    // latching, bound to a bool parameter, with lamp (HOLD)
    class LatchButton : public juce::Slider
    {
    public:
        explicit LatchButton (const juce::String& label);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override {}
        void mouseUp (const juce::MouseEvent&) override {}
        juce::String label;
    };

    // not bound to a parameter (WRITE / MANUAL)
    class ActionButton : public juce::Component
    {
    public:
        explicit ActionButton (const juce::String& label);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void setLit (bool);
        std::function<void()> onClick;
        juce::String label;
        bool lit = false, pressed = false;
    };

    class LedDisplay : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
        void set (const juce::String& twoChars, bool dot, bool visible);
        juce::String text { "11" };
        bool dot = false, visible = true;
    };

    class Lamp : public juce::Component
    {
    public:
        Lamp (const juce::String& label, juce::Colour lens);
        void paint (juce::Graphics&) override;
        void setOn (bool);
        juce::String label;
        juce::Colour lens;
        bool on = false;
    };

    class Meter : public juce::Component
    {
    public:
        Meter (const juce::String& title, bool bipolar);
        void paint (juce::Graphics&) override;
        void setTarget (float v);
        void tick();
        float getValue() const { return value; }
        juce::String title;
        bool bipolar;
    private:
        float target = 0, value = 0, velocity = 0;
    };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawBubble (juce::Graphics&, juce::BubbleComponent&, const juce::Point<float>& tip,
                         const juce::Rectangle<float>& body) override;
        juce::Font getSliderPopupFont (juce::Slider&) override;
    };
}

class Chassis : public juce::Component
{
public:
    static constexpr int designW = 2412, designH = 1333;   // 19" x 6U (482.6 x 266.7 mm)
    explicit Chassis (VodaProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void updateLive();

    struct Item
    {
        juce::String section;
        int col, row, colSpan, rowSpan;
        std::unique_ptr<juce::Component> comp;
        juce::Slider* slider = nullptr;   // bound control, if any
        juce::String paramId;
    };
    std::vector<Item> items;              // public for the test suite

    retro::Selector* bankSel = nullptr;
    retro::Selector* patchSel = nullptr;
    retro::ActionButton* writeBtn = nullptr;
    retro::ActionButton* manualBtn = nullptr;
    retro::LedDisplay* display = nullptr;
    retro::Selector* zoomSel = nullptr;
    std::function<void (int zoomIndex)> onZoom;
    bool writeArmed = false;
    retro::Meter outMeter { "OUTPUT", false }, lfoMeter { "LFO", true };

private:
    struct SectionInfo { juce::String title; juce::Rectangle<int> bounds; };

    template <typename T> T* add (const juce::String& section, int col, int row, std::unique_ptr<T> c,
                                  const juce::String& paramId = {}, int colSpan = 1, int rowSpan = 1);
    void layoutRow (const juce::StringArray& order, juce::Rectangle<int> rowArea);
    void renderBackground();
    void memorySelectorsChanged();
    int selectedSlot() const;

    VodaProcessor& proc;
    std::vector<SectionInfo> sectionBoxes;
    std::map<juce::String, std::vector<int>> colWidths;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;

    retro::Lamp powerLamp { "POWER", juce::Colour (0xffffa53a) };
    retro::Lamp* arpLamp = nullptr;
    juce::Rectangle<int> rackRect, panelRect, nameplate, slotNameBox, meterBox;
    juce::Image background;
    bool syncing = false;
    int blink = 0;
};

class VodaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VodaEditor (VodaProcessor&);
    ~VodaEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;
    Chassis& getChassis() { return chassis; }
    static constexpr int baseWidth = 1600;                 // 100 %
    static constexpr float zoomLevels[5] = { 0.5f, 0.75f, 1.0f, 1.25f, 1.5f };

private:
    void timerCallback() override;
    void applyZoom (int index);
    retro::LookAndFeel lnf;
    Chassis chassis;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VodaEditor)
};
