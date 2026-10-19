#pragma once
#include "Creature.h"
#include "PluginProcessor.h"

class VoicenatorLook : public juce::LookAndFeel_V4
{
public:
    VoicenatorLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end,
                           juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// The stage: the creature and the labels pointing at his parts. It is the only part of the editor that moves, so it
// repaints on its own; its background is painted once per size.
class Stage : public juce::Component
{
public:
    explicit Stage (VoicenatorProcessor& p) : proc (p) { setOpaque (true); }
    void paint (juce::Graphics&) override;
    void resized() override { background = {}; }

    float shownLevel = 0;
    double time = 0;

private:
    void paintLabels (juce::Graphics&, const Creature::Parts&);
    float param (const char* id) const { return *proc.state.getRawParameterValue (id); }
    float amount (const char* id) const;

    VoicenatorProcessor& proc;
    Creature creature;
    juce::Image background;
};

class VoicenatorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VoicenatorEditor (VoicenatorProcessor&);
    ~VoicenatorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void poll();    // takes the level; the snapshot tool calls it instead of the timer

private:
    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Box
    {
        const char* name;
        const char* onId;               // nullptr: always on
        std::vector<size_t> knobs;      // into `knobs`
        juce::ToggleButton toggle { "On" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
        juce::Rectangle<float> bounds;
    };

    void timerCallback() override;
    void paintBox (juce::Graphics&, const Box&);
    float param (const char* id) const { return *proc.state.getRawParameterValue (id); }

    VoicenatorProcessor& proc;
    VoicenatorLook look;
    std::array<Knob, 10> knobs;
    std::array<Box, 6> boxes;
    juce::ComboBox preset;
    Stage stage;
    juce::Rectangle<float> header, boxRow;
    std::array<bool, 6> shownOn {};     // the boxes' switches as last painted
    double startedAt = 0;
};
