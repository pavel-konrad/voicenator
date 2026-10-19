#include "Voice.h"
#include <cmath>

namespace
{
constexpr double twoPi = 6.28318530717958647692;
constexpr int hopsPerFrame = 4;
constexpr float carrierLevel = 2.5f;     // a harmonic of the synth against the buzz of a voice, both flattened

float wrap (double phase)
{
    return (float) (phase - twoPi * std::floor ((phase + juce::MathConstants<double>::pi) / twoPi));
}
}

void Voice::prepare (double sampleRate, int)
{
    fs = sampleRate;
    order = sampleRate > 60000 ? 11 : 10;
    frame = 1 << order;
    hop = frame / hopsPerFrame;
    fft = std::make_unique<juce::dsp::FFT> (order);

    window.resize ((size_t) frame);
    for (int i = 0; i < frame; ++i)
        window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (twoPi * i / frame));
    const auto zero = [] (std::vector<float>& v, int size) { v.assign ((size_t) size, 0.0f); };
    zero (inFifo, frame);
    zero (outFifo, frame);
    zero (outAccum, 2 * frame);
    zero (work, 2 * frame);
    zero (cepstrum, 2 * frame);
    const int bins = frame / 2 + 1;
    for (auto* v : { &lastPhase, &sumPhase, &analysisPhase, &sourcePhase, &magnitude, &frequency, &envelope, &synthMag,
                    &synthFreq, &loudest })
        zero (*v, bins);
    peaks.assign ((size_t) bins, 0);
    rover = frame - hop;
    zero (dryLine, hop);
    dryPos = 0;

    highPass = {};
    peak = {};
    noseFor[0] = noseFor[1] = -1;
    fry = fryTarget = 0;
    fryCount = 0;
    ringPhase = 0;
    for (auto& a : applied)
        a = 0;
}

void Voice::process (float* io, int numSamples)
{
    const auto& s = settings;
    const int delay = frame - hop;

    // nasal, grit and ring go from where the last block left them to the new values, over this block
    const float target[3] = { s.nasal, s.grit, s.ring };
    float from[3], step[3];
    for (int k = 0; k < 3; ++k)
    {
        from[k] = applied[k];
        step[k] = (target[k] - from[k]) / (float) juce::jmax (1, numSamples);
        applied[k] = target[k];
    }

    if (! juce::exactlyEqual (s.nasal, noseFor[0]) || ! juce::exactlyEqual (s.formant, noseFor[1]))
    {
        // the nose rings higher in a smaller head
        const double centre = juce::jlimit (600.0, 5000.0, 1500.0 * std::pow (2.0, s.formant / 24.0));
        const double gainDb = 4 + 14 * s.nasal;
        {
            const double a = std::pow (10.0, gainDb / 40), w = twoPi * centre / fs, alpha = std::sin (w) / (2 * 4.0);
            const double a0 = 1 + alpha / a;
            peak.b0 = (float) ((1 + alpha * a) / a0);
            peak.b1 = peak.a1 = (float) (-2 * std::cos (w) / a0);
            peak.b2 = (float) ((1 - alpha * a) / a0);
            peak.a2 = (float) ((1 - alpha / a) / a0);
        }
        {
            const double w = twoPi * (150.0 + 450.0 * s.nasal) / fs, alpha = std::sin (w) / (2 * 0.7071);
            const double a0 = 1 + alpha, c = std::cos (w);
            highPass.b0 = highPass.b2 = (float) ((1 + c) / 2 / a0);
            highPass.b1 = (float) (-(1 + c) / a0);
            highPass.a1 = (float) (-2 * c / a0);
            highPass.a2 = (float) ((1 - alpha) / a0);
        }
        noseFor[0] = s.nasal;
        noseFor[1] = s.formant;
    }

    for (int i = 0; i < numSamples; ++i)
    {
        inFifo[(size_t) rover] = io[i];
        float y = outFifo[(size_t) (rover - delay)];
        const float early = inFifo[(size_t) (rover - delay)];
        const float dry = dryLine[(size_t) dryPos];
        dryLine[(size_t) dryPos] = early;
        dryPos = (dryPos + 1) % hop;
        if (++rover >= frame)
        {
            rover = delay;
            processFrame();
        }

        const float nasal = from[0] + step[0] * (float) (i + 1);
        const float grit = from[1] + step[1] * (float) (i + 1);
        const float ring = from[2] + step[2] * (float) (i + 1);
        if (nasal > 0)
            y += nasal * (peak.run (highPass.run (y)) - y);
        else
            peak.run (highPass.run (y));    // keep the filters warm, so switching the nose on does not click

        if (grit > 0)
        {
            // the rattle: a new random pull about 70 times a second, smoothed
            if (--fryCount <= 0)
            {
                fryTarget = random.nextFloat() * 2 - 1;
                fryCount = (int) (fs / (55 + 30 * random.nextFloat()));
            }
            fry += (fryTarget - fry) * (float) (twoPi * 40 / fs);
            const float rattled = y * juce::jmax (0.0f, 1 + 1.4f * grit * fry);
            const float drive = 1 + 18 * grit, bias = 0.15f * grit;
            const float clipped = (std::tanh (drive * (rattled + bias)) - std::tanh (drive * bias)) / std::pow (drive, 0.7f);
            y += grit * (clipped - y);
        }

        if (ring > 0)
        {
            ringPhase += s.ringHz / fs;
            ringPhase -= std::floor (ringPhase);
            y *= 1 - ring + ring * (float) std::sin (twoPi * ringPhase);
        }

        io[i] = s.output * (dry + s.mix * (y - dry));
    }
}

void Voice::processFrame()
{
    const auto& s = settings;
    const int half = frame / 2;
    const double expected = twoPi / hopsPerFrame;   // how far the phase of bin 1 moves in a hop

    // analysis: magnitude and true frequency (in bins) of each bin
    std::fill (work.begin(), work.end(), 0.0f);
    for (int i = 0; i < frame; ++i)
        work[(size_t) i] = inFifo[(size_t) i] * window[(size_t) i];
    fft->performRealOnlyForwardTransform (work.data());
    for (int k = 0; k <= half; ++k)
    {
        const float re = work[(size_t) (2 * k)], im = work[(size_t) (2 * k + 1)];
        const float phase = std::atan2 (im, re);
        const float moved = wrap (phase - lastPhase[(size_t) k] - k * expected);
        lastPhase[(size_t) k] = phase;
        analysisPhase[(size_t) k] = phase;
        magnitude[(size_t) k] = std::sqrt (re * re + im * im);
        frequency[(size_t) k] = (float) (k + hopsPerFrame * moved / twoPi);
    }

    // the envelope: the log spectrum without its fine ripple (the harmonics), through the cepstrum
    std::fill (cepstrum.begin(), cepstrum.end(), 0.0f);
    for (int k = 0; k <= half; ++k)
    {
        const float v = std::log (juce::jmax (magnitude[(size_t) k], 1e-9f));
        cepstrum[(size_t) k] = v;
        if (k > 0 && k < half)
            cepstrum[(size_t) (frame - k)] = v;
    }
    fft->performRealOnlyForwardTransform (cepstrum.data());
    const int lifter = juce::jmax (8, (int) (fs * 0.001));  // 1 ms: below the period of any voice
    for (int q = 0; q < frame; ++q)
        work[(size_t) q] = q <= lifter || q >= frame - lifter ? cepstrum[(size_t) (2 * q)] : 0.0f;
    std::fill (cepstrum.begin(), cepstrum.end(), 0.0f);
    std::copy (work.begin(), work.begin() + frame, cepstrum.begin());
    fft->performRealOnlyForwardTransform (cepstrum.data());
    for (int k = 0; k <= half; ++k)
        envelope[(size_t) k] = std::exp (cepstrum[(size_t) (2 * k)] / (float) frame);

    // the buzz (the spectrum over its envelope), moved by the pitch; the synth's harmonics beside it
    std::fill (synthMag.begin(), synthMag.end(), 0.0f);
    std::fill (synthFreq.begin(), synthFreq.end(), 0.0f);
    std::fill (loudest.begin(), loudest.end(), 0.0f);
    // into the bin `at`, sounding at `bin` (in bins: between them)
    const auto put = [&] (double at, double bin, float mag, float phase) {
        const int k = (int) std::lround (at);
        if (k < 0 || k > half || mag <= 0)
            return;
        synthMag[(size_t) k] += mag;
        if (mag > loudest[(size_t) k])
        {
            loudest[(size_t) k] = mag;
            synthFreq[(size_t) k] = (float) bin;
            sourcePhase[(size_t) k] = phase;
        }
    };
    const double pitch = std::pow (2.0, s.pitch / 12.0);
    const float voice = 1 - s.synth;
    if (voice > 0)
        for (int k = 0; k <= half; ++k)
            put (k * pitch, frequency[(size_t) k] * pitch, voice * magnitude[(size_t) k] / envelope[(size_t) k], analysisPhase[(size_t) k]);
    if (s.synth > 0)
    {
        const double f0 = 440.0 * std::pow (2.0, (s.note - 69.0) / 12.0) * frame / fs;
        for (int h = 1; h * f0 < half; ++h)
            put (h * f0, h * f0, s.synth * carrierLevel, 0.0f);
    }

    // phases: each peak moves on at its own frequency, and the bins around it keep the distance to it they had in
    // the voice (phase locking), so a harmonic keeps its shape instead of smearing into a metallic ring
    int numPeaks = 0;
    for (int k = 0; k <= half; ++k)
        if (synthMag[(size_t) k] > 0 && (k == 0 || synthMag[(size_t) k] > synthMag[(size_t) (k - 1)])
            && (k == half || synthMag[(size_t) k] >= synthMag[(size_t) (k + 1)]))
            peaks[(size_t) numPeaks++] = k;
    for (int i = 0; i < numPeaks; ++i)
    {
        const int p = peaks[(size_t) i];
        sumPhase[(size_t) p] = wrap (sumPhase[(size_t) p] + twoPi * (synthFreq[(size_t) p] - (float) p) / hopsPerFrame
                                     + p * expected);
        const int lo = i == 0 ? 0 : (peaks[(size_t) (i - 1)] + p) / 2 + 1;
        const int hi = i == numPeaks - 1 ? half : (p + peaks[(size_t) (i + 1)]) / 2;
        for (int k = lo; k <= hi; ++k)
            if (k != p)
                sumPhase[(size_t) k] = wrap (sumPhase[(size_t) p] + sourcePhase[(size_t) k] - sourcePhase[(size_t) p]);
    }

    // the envelope moved by the formant: a smaller head, higher formants
    const double formant = std::pow (2.0, s.formant / 12.0);
    std::fill (work.begin(), work.end(), 0.0f);
    for (int k = 0; k <= half; ++k)
    {
        const double from = k / formant;
        const int a = (int) from;
        const float t = (float) (from - a);
        const float env = a >= half ? envelope[(size_t) half]
                                    : envelope[(size_t) a] * (1 - t) + envelope[(size_t) (a + 1)] * t;
        const float mag = synthMag[(size_t) k] * env;
        const float re = mag * std::cos (sumPhase[(size_t) k]), im = mag * std::sin (sumPhase[(size_t) k]);
        work[(size_t) (2 * k)] = re;
        work[(size_t) (2 * k + 1)] = im;
        if (k > 0 && k < half)
        {
            work[(size_t) (2 * (frame - k))] = re;
            work[(size_t) (2 * (frame - k) + 1)] = -im;
        }
    }
    fft->performRealOnlyInverseTransform (work.data());

    // overlap-add: four Hann windows squared add up to 1.5
    const float gain = 1.0f / 1.5f;
    for (int i = 0; i < frame; ++i)
        outAccum[(size_t) i] += gain * window[(size_t) i] * work[(size_t) i];
    std::copy (outAccum.begin(), outAccum.begin() + hop, outFifo.begin());
    std::copy (outAccum.begin() + hop, outAccum.begin() + hop + frame, outAccum.begin());
    std::copy (inFifo.begin() + hop, inFifo.end(), inFifo.begin());
}
