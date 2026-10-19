#pragma once
#include "Voice.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

// Grimble: a voice changer. Speak into it and a small green creature answers: pitch and formant apart, a nose,
// grit, a synth that sings your words on one note, a ring modulator. The editor draws the creature, and every knob
// changes him.
class GrimbleProcessor : public juce::AudioProcessor
{
public:
    GrimbleProcessor();

    const juce::String getName() const override { return "Grimble"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;     // the presets
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation (juce::MemoryBlock& data) override;
    void setStateInformation (const void* data, int size) override;

    juce::AudioProcessorValueTreeState state;
    std::atomic<float> level { 0 };     // of the output, followed: the creature's mouth

private:
    Voice voice;
    std::vector<float> mono;
    float follower = 0, release = 0.999f;
    int program = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrimbleProcessor)
};
