#pragma once
#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <vector>

// The voice changer, mono in and mono out:
//
//   spectral (pitch, formant, synth) -> nose -> grit -> ring -> mix with the dry voice
//
// The spectral part splits each frame of the voice into its envelope (the shape of the mouth and throat: the
// formants) and what is left (the buzz of the vocal cords). The buzz is moved by `pitch`, the envelope by `formant`,
// so a small creature and a high voice are two different knobs. `synth` swaps the buzz for a fixed note: a vocoder.
// It is a phase vocoder of 1024 samples (2048 above 60 kHz) and four hops a frame, so it delays the voice by a frame;
// the dry voice is delayed with it.
class Voice
{
public:
    struct Settings
    {
        float pitch = 0;        // semitones
        float formant = 0;      // semitones
        float synth = 0;        // 0..1, the buzz replaced by the note
        float note = 45;        // MIDI note of the synth
        float nasal = 0;        // 0..1
        float grit = 0;         // 0..1
        float ring = 0;         // 0..1
        float ringHz = 120;
        float mix = 1;          // 0 dry .. 1 wet
        float output = 1;       // linear gain
    };

    void prepare (double sampleRate, int maxBlock);
    void setSettings (const Settings& s) { settings = s; }
    int latency() const { return frame; }

    void process (float* io, int numSamples);   // in place

private:
    void processFrame();
    float nose (float x);
    float shape (float x);

    Settings settings;
    double fs = 48000;

    // spectral
    int order = 10, frame = 1024, hop = 256, rover = 0;
    std::vector<float> dryLine;     // the last hop of the dry voice: the fifo holds it back a hop less than the frames
    int dryPos = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, inFifo, outFifo, outAccum, work, cepstrum;
    std::vector<float> lastPhase, sumPhase, analysisPhase, sourcePhase, magnitude, frequency, envelope;
    std::vector<float> synthMag, synthFreq, loudest;
    std::vector<int> peaks;

    // nose: a high pass under the chest and a narrow peak where the nose rings
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float run (float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    } highPass, peak;
    float noseFor[2] = { -1, -1 };  // the nasal and formant the filters were made for

    // grit: a slow rattle of the voice (vocal fry) and an uneven clipper
    juce::Random random;
    float fry = 0, fryTarget = 0;
    int fryCount = 0;

    double ringPhase = 0;
    float applied[3] = {};          // nasal, grit, ring of the last block, for ramps
};
