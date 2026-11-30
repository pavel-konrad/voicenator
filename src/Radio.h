#pragma once
#include <cmath>
#include <vector>

// The voice through a village loudspeaker (a horn on a pole): only the middle of the voice (a band of about
// 350 Hz .. 3.2 kHz, the horn ringing near 1.8 kHz), a cheap amplifier driven a little too hard, and the echo the
// street throws back (about a quarter of a second, a few repeats, each darker). One switch, no knobs: the values
// are fixed where it sounds like the announcement and not like a telephone.
//
// It always runs, and the switch fades between the voice and the radio over 30 ms, so switching (or automating
// the switch in the host) does not click and the echo is already full when it comes in.
class Radio
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& f : highPass)
            f.highPass (fs, 350, 0.707);
        for (auto& f : lowPass)
            f.lowPass (fs, 3200, 0.707);
        horn.peak (fs, 1800, 1.2, 6);
        for (auto& f : afterDrive)
            f.lowPass (fs, 3800, 0.707);
        echoTone.lowPass (fs, 2400, 0.707);
        echo.assign ((size_t) (fs * 0.5) + 1, 0.0f);
        echoPos = 0;
        echoLength = (int) (fs * 0.23);
        fadeStep = (float) (1.0 / (0.03 * fs));
    }

    // in place; `on` is where the fade goes
    void process (float* io, int numSamples, bool on)
    {
        const float target = on ? 1.0f : 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float x = io[i];
            float band = x;
            for (auto& f : highPass)
                band = f.run (band);
            for (auto& f : lowPass)
                band = f.run (band);
            band = horn.run (band);

            // the amplifier's distortion makes new highs, which the horn cannot play
            float driven = std::tanh (band * drive) / std::tanh (drive);
            for (auto& f : afterDrive)
                driven = f.run (driven);

            int read = echoPos - echoLength;
            if (read < 0)
                read += (int) echo.size();
            const float back = echo[(size_t) read];
            echo[(size_t) echoPos] = driven + feedback * echoTone.run (back);
            if (++echoPos == (int) echo.size())
                echoPos = 0;

            const float radio = makeUp * (driven + echoLevel * back);
            if (std::abs (fade - target) > 0.0f)
                fade = target > fade ? std::fmin (target, fade + fadeStep) : std::fmax (target, fade - fadeStep);
            io[i] = x + fade * (radio - x);
        }
    }

    // how long the echo rings after the voice stops
    static constexpr double tailSeconds = 1.5;

private:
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
        void set (double c0, double c1, double c2, double d0, double d1, double d2)
        {
            b0 = (float) (c0 / d0); b1 = (float) (c1 / d0); b2 = (float) (c2 / d0);
            a1 = (float) (d1 / d0); a2 = (float) (d2 / d0);
            z1 = z2 = 0;
        }
        void highPass (double rate, double hz, double q)
        {
            const double w = 2 * pi * hz / rate, c = std::cos (w), alpha = std::sin (w) / (2 * q);
            set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha);
        }
        void lowPass (double rate, double hz, double q)
        {
            const double w = 2 * pi * hz / rate, c = std::cos (w), alpha = std::sin (w) / (2 * q);
            set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha);
        }
        void peak (double rate, double hz, double q, double gainDb)
        {
            const double a = std::pow (10.0, gainDb / 40), w = 2 * pi * hz / rate, c = std::cos (w),
                         alpha = std::sin (w) / (2 * q);
            set (1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a);
        }
    };
    static constexpr double pi = 3.14159265358979323846;
    static constexpr float drive = 3.0f, feedback = 0.38f, echoLevel = 0.45f, makeUp = 0.8f;

    double fs = 48000;
    Biquad highPass[2], lowPass[2], horn, afterDrive[2], echoTone;
    std::vector<float> echo;
    int echoPos = 0, echoLength = 1;
    float fade = 0, fadeStep = 0.001f;
};
