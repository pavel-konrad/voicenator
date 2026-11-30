// Plays a WAV file through the plugin, as a host would, and saves a picture of the editor at a given moment:
//   voicenator_snapshot FILE.wav OUT.png [--at SECONDS] [--width W] [--height H] [--scale S]
//                    [--preset N] [--set PARAM=VALUE ...] [--render OUT.wav] [--bench FRAMES]
// --set takes the parameter's own value (pitch=5, nasalOn=1); --render saves what the plugin plays, the whole file
// when --at is not given, without the plugin's delay. OUT.png "-" saves no picture. --bench paints the stage (what repaints
// every frame) that many times and prints the time a frame takes.
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf (stderr, "usage: voicenator_snapshot FILE.wav OUT.png [--at S] [--preset N] [--set P=V] [--render OUT.wav]\n");
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI gui;
    double at = -1, scale = 2;
    int width = 1020, height = 660, preset = -1, bench = 0;
    juce::StringArray sets;
    juce::String render;
    for (int i = 3; i + 1 < argc; i += 2)
    {
        const juce::String opt (argv[i]), value (argv[i + 1]);
        if (opt == "--at") at = value.getDoubleValue();
        else if (opt == "--width") width = value.getIntValue();
        else if (opt == "--height") height = value.getIntValue();
        else if (opt == "--scale") scale = value.getDoubleValue();
        else if (opt == "--set") sets.add (value);
        else if (opt == "--preset") preset = value.getIntValue();
        else if (opt == "--render") render = value;
        else if (opt == "--bench") bench = value.getIntValue();
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (juce::File (argv[1])));
    if (reader == nullptr)
    {
        std::fprintf (stderr, "cannot read %s\n", argv[1]);
        return 1;
    }

    VoicenatorProcessor proc;
    if (preset >= 0)
        proc.setCurrentProgram (preset);
    for (const auto& kv : sets)
    {
        auto* param = proc.state.getParameter (kv.upToFirstOccurrenceOf ("=", false, false));
        if (param == nullptr)
        {
            std::fprintf (stderr, "no parameter %s\n", kv.toRawUTF8());
            return 2;
        }
        param->setValueNotifyingHost (param->convertTo0to1 (kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
    }
    const int block = 256;
    proc.setPlayConfigDetails (1, 1, reader->sampleRate, block);
    proc.prepareToPlay (reader->sampleRate, block);
    const int delay = proc.getLatencySamples();
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    auto* view = dynamic_cast<VoicenatorEditor*> (editor.get());
    view->setSize (width, height);

    juce::AudioBuffer<float> audio (1, block);
    juce::MidiBuffer midi;
    const auto length = reader->lengthInSamples;
    const auto total = at < 0 ? length + delay : juce::jmin ((juce::int64) (at * reader->sampleRate), length);
    juce::AudioBuffer<float> rendered (1, render.isEmpty() ? 0 : (int) total);
    for (juce::int64 pos = 0; pos < total; pos += block)
    {
        const int n = (int) juce::jmin ((juce::int64) block, total - pos);
        audio.setSize (1, n, false, false, true);
        audio.clear();
        if (pos < length)
            reader->read (&audio, 0, (int) juce::jmin ((juce::int64) n, length - pos), pos, true, false);
        proc.processBlock (audio, midi);
        view->poll();
        if (rendered.getNumSamples() > 0)
            rendered.copyFrom (0, (int) pos, audio, 0, 0, n);
    }

    if (bench > 0)
    {
        // what repaints every frame is the stage
        juce::Component* stage = nullptr;
        for (auto* c : view->getChildren())
            if (dynamic_cast<Stage*> (c) != nullptr)
                stage = c;
        juce::Image frame (juce::Image::ARGB, stage->getWidth(), stage->getHeight(), true);
        const double started = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < bench; ++i)
        {
            juce::Graphics g (frame);
            stage->paintEntireComponent (g, true);
        }
        std::printf ("%.2f ms a frame\n", (juce::Time::getMillisecondCounterHiRes() - started) / bench);
    }
    if (juce::String (argv[2]) != "-")
    {
        const auto image = view->createComponentSnapshot (view->getLocalBounds(), true, (float) scale);
        juce::File out (argv[2]);
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        if (! stream.openedOk() || ! png.writeImageToStream (image, stream))
        {
            std::fprintf (stderr, "cannot write %s\n", argv[2]);
            return 1;
        }
    }
    if (render.isNotEmpty())
    {
        const int kept = rendered.getNumSamples() - delay;
        juce::AudioBuffer<float> aligned (1, juce::jmax (0, kept));
        if (kept > 0)
            aligned.copyFrom (0, 0, rendered, 0, delay, kept);
        const float peak = aligned.getMagnitude (0, aligned.getNumSamples());
        const float rms = aligned.getRMSLevel (0, 0, aligned.getNumSamples());
        std::printf ("peak %.3f rms %.4f\n", peak, rms);
        if (peak > 0.98f)
        {
            // a WAV file clips above 0 dB, a host does not: bring a hot render down, and say so
            aligned.applyGain (0.9f / peak);
            std::printf ("normalised by %.1f dB\n", juce::Decibels::gainToDecibels (0.9f / peak));
        }
        juce::File wavFile (render);
        wavFile.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (
            wav.createWriterFor (new juce::FileOutputStream (wavFile), reader->sampleRate, 1, 24, {}, 0));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (aligned, 0, aligned.getNumSamples()))
        {
            std::fprintf (stderr, "cannot write %s\n", render.toRawUTF8());
            return 1;
        }
    }
    editor.reset();
    return 0;
}
