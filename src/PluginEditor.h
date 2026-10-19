#pragma once
#include "PluginProcessor.h"

class GrimbleLook : public juce::LookAndFeel_V4
{
public:
    GrimbleLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end,
                           juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// The creature, drawn from the sound: what each part of him shows.
//   ears      pitch: long and up when high, hanging when low
//   head      formant: a smaller head for higher formants, a bigger and darker one for lower
//   nose      nose: longer and redder
//   eyes      grit: they burn
//   antenna   synth: grows out of his head, its light blinks
//   earrings  ring: swing at the ring's rate
//   mouth     the output: opens as he speaks
struct Creature
{
    float pitch = 0, formant = 0;           // -1..1
    float nasal = 0, grit = 0, synth = 0, ring = 0, ringHz = 90;
    float mouth = 0;                        // 0..1
    double time = 0;                        // seconds, for breathing, blinking and swinging

    struct Parts { juce::Point<float> ear, head, nose, eye, antenna, earring; };
    Parts paint (juce::Graphics&, juce::Rectangle<float> area) const;    // returns where the parts are, for labels
};

class GrimbleEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GrimbleEditor (GrimbleProcessor&);
    ~GrimbleEditor() override;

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
    void paintLabels (juce::Graphics&, const Creature::Parts&);
    float param (const char* id) const { return *proc.state.getRawParameterValue (id); }
    float amount (const char* id) const;

    GrimbleProcessor& proc;
    GrimbleLook look;
    std::array<Knob, 10> knobs;
    std::array<Box, 6> boxes;
    juce::ComboBox preset;
    juce::Rectangle<float> header, stage, boxRow;
    float shownLevel = 0;
    double startedAt = 0, time = 0;
};
