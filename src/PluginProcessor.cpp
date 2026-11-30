#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String noteName (int n, int)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[n % 12]) + juce::String (n / 12 - 1);
}

juce::String gainToDb (float gain, int)
{
    const float db = juce::Decibels::gainToDecibels (gain);
    return juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) + " dB";   // no "-0.0"
}

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    using namespace juce;
    const auto asSemitones = AudioParameterFloatAttributes()
                                 .withStringFromValueFunction ([] (float v, int) {
                                     const float r = std::round (v * 10) / 10;
                                     return (r > 0 ? "+" : "") + juce::String (std::abs (r) < 0.05f ? 0.0f : r, 1) + " st";
                                 })
                                 .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); });
    const auto asPercent = AudioParameterFloatAttributes()
                               .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100)) + " %"; })
                               .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.0f; });
    const auto asHz = AudioParameterFloatAttributes()
                          .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; })
                          .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); });
    const auto asDb = AudioParameterFloatAttributes()
                          .withStringFromValueFunction (gainToDb)
                          .withValueFromStringFunction ([] (const String& t) { return juce::Decibels::decibelsToGain (t.getFloatValue()); });

    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Pitch",
                                                  NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, asSemitones));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "formant", 1 }, "Formant",
                                                  NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, asSemitones));

    // the four boxes after the voice: on or off, and how much
    const auto box = [&] (const char* id, const char* name, float amount) {
        l.add (std::make_unique<AudioParameterBool> (ParameterID { juce::String (id) + "On", 1 }, juce::String (name) + " on", false));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f),
                                                      amount, asPercent));
    };
    box ("nasal", "Nose", 0.6f);
    box ("grit", "Grit", 0.35f);
    box ("synth", "Synth", 1.0f);
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "note", 1 }, "Synth note", 24, 84, 45,
                                                AudioParameterIntAttributes().withStringFromValueFunction (noteName)));
    box ("ring", "Ring", 0.4f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "ringHz", 1 }, "Ring rate",
                                                  NormalisableRange<float> (20.0f, 2000.0f, 0.0f, 0.35f), 90.0f, asHz));

    // the voice through a village loudspeaker: a switch only, to automate where the announcement is
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "radioOn", 1 }, "Radio on", false));

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f),
                                                  1.0f, asPercent));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                  NormalisableRange<float> (0.0f, 4.0f, 0.0f, 0.4f), 1.0f, asDb));
    return l;
}

// A preset sets every sound parameter: what it does not name goes back to its default.
struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        { "Init", {} },
        { "Goblin", { { "pitch", 5 }, { "formant", 6 }, { "nasalOn", 1 }, { "nasal", 0.55f }, { "gritOn", 1 }, { "grit", 0.3f } } },
        { "Shrill", { { "pitch", 7 }, { "formant", 3 }, { "nasalOn", 1 }, { "nasal", 1.0f } } },
        { "Chipmunk", { { "pitch", 12 }, { "formant", 10 } } },
        { "Ogre", { { "pitch", -6 }, { "formant", -5 }, { "gritOn", 1 }, { "grit", 0.5f } } },
        { "Robot", { { "synthOn", 1 }, { "note", 45 }, { "ringOn", 1 }, { "ring", 0.3f }, { "ringHz", 60 } } },
        { "Goblin robot", { { "formant", 6 }, { "synthOn", 1 }, { "note", 64 }, { "nasalOn", 1 }, { "nasal", 0.5f },
                            { "gritOn", 1 }, { "grit", 0.2f } } },
    };
    return list;
}
}

int VoicenatorProcessor::getNumPrograms()
{
    return (int) presets().size();
}

const juce::String VoicenatorProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? presets()[(size_t) index].name : "";
}

void VoicenatorProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;
    program = index;
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && ranged->paramID != "output")
            ranged->setValueNotifyingHost (ranged->getDefaultValue());
    for (const auto& [id, value] : presets()[(size_t) index].values)
    {
        auto* p = state.getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    }
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

VoicenatorProcessor::VoicenatorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "Voicenator", makeLayout())
{
}

bool VoicenatorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
           && layouts.getMainOutputChannelSet() == in;
}

void VoicenatorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    voice.prepare (sampleRate, samplesPerBlock);
    radio.prepare (sampleRate);
    setLatencySamples (voice.latency());
    mono.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    follower = 0;
    release = (float) std::exp (-1.0 / (0.08 * sampleRate));
}

void VoicenatorProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = audio.getNumSamples();
    const int channels = audio.getNumChannels();
    if (channels == 0)
        return;
    if ((size_t) n > mono.size())
        mono.resize ((size_t) n);   // only if the host breaks its promise about the block size

    const auto get = [this] (const char* id) { return state.getRawParameterValue (id)->load(); };
    const auto amount = [&] (const char* id) { return get ((juce::String (id) + "On").toRawUTF8()) > 0.5f ? get (id) : 0.0f; };
    Voice::Settings s;
    s.pitch = get ("pitch");
    s.formant = get ("formant");
    s.nasal = amount ("nasal");
    s.grit = amount ("grit");
    s.synth = amount ("synth");
    s.note = get ("note");
    s.ring = amount ("ring");
    s.ringHz = get ("ringHz");
    s.mix = get ("mix");
    s.output = get ("output");
    voice.setSettings (s);

    for (int i = 0; i < n; ++i)
    {
        float x = 0;
        for (int c = 0; c < channels; ++c)
            x += audio.getReadPointer (c)[i];
        mono[(size_t) i] = x / (float) channels;
    }
    voice.process (mono.data(), n);
    radio.process (mono.data(), n, get ("radioOn") > 0.5f);
    for (int c = 0; c < channels; ++c)
        audio.copyFrom (c, 0, mono.data(), n);

    for (int i = 0; i < n; ++i)
        follower = juce::jmax (std::abs (mono[(size_t) i]), follower * release);
    level = follower;
}

juce::AudioProcessorEditor* VoicenatorProcessor::createEditor()
{
    return new VoicenatorEditor (*this);
}

void VoicenatorProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto tree = state.copyState();
    tree.setProperty ("program", program, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, data);
}

void VoicenatorProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        program = tree.getProperty ("program", 0);
        state.replaceState (tree);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VoicenatorProcessor();
}
