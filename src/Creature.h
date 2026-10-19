#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

// The creature: an old tin-can robot from tools/robot.py, drawn by a small renderer of its own (flat-shaded triangles,
// back to front). Each part follows the sound:
//   head      pitch: rises on its neck when high, sinks when low
//   can       formant: smaller and paler for higher formants, bigger and warmer for lower
//   lens      nose: comes out of the head
//   tin       grit: dents, and the lens burns
//   antenna   synth: grows, its light blinks
//   head      ring: spins round
//   grille    the output: its slats are a level meter
class Creature
{
public:
    float pitch = 0, formant = 0;           // -1..1
    float nasal = 0, grit = 0, synth = 0, ring = 0, ringHz = 90;
    float mouth = 0;                        // 0..1
    double time = 0;                        // seconds: breathing, turning, blinking, swinging

    // where the parts are on screen, for the labels
    struct Parts { juce::Point<float> pitch, formant, nose, grit, synth, ring; };
    Parts paint (juce::Graphics&, juce::Rectangle<float> area) const;

private:
    struct Face { float depth; juce::Point<float> a, b, c; juce::Colour colour; };
    mutable std::vector<float> world;      // x, y, z per vertex, after the parts moved and the head turned
    mutable std::vector<Face> visible;
};
