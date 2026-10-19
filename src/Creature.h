#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

// The creature: the low-poly head from tools/goblin.py, drawn by a small renderer of its own (flat-shaded triangles,
// back to front). Each part follows the sound:
//   ears      pitch: long and up when high, hanging when low
//   head      formant: a smaller head for higher formants, a bigger and darker one for lower
//   nose      nose: longer, bigger and redder
//   eyes      grit: they burn
//   antenna   synth: grows out of his head, its light blinks
//   earrings  ring: swing at the ring's rate
//   mouth     the output: opens as he speaks
class Creature
{
public:
    float pitch = 0, formant = 0;           // -1..1
    float nasal = 0, grit = 0, synth = 0, ring = 0, ringHz = 90;
    float mouth = 0;                        // 0..1
    double time = 0;                        // seconds: breathing, turning, blinking, swinging

    // where the parts are on screen, for the labels
    struct Parts { juce::Point<float> ear, head, nose, eye, antenna, earring; };
    Parts paint (juce::Graphics&, juce::Rectangle<float> area) const;

private:
    struct Face { float depth; juce::Point<float> a, b, c; juce::Colour colour; };
    mutable std::vector<float> world;      // x, y, z per vertex, after the parts moved and the head turned
    mutable std::vector<Face> visible;
};
