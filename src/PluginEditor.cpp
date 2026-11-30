#include "PluginEditor.h"
#include <cmath>

namespace
{
namespace colour
{
const juce::Colour background { 0xff0e110f };
const juce::Colour stage { 0xff1a2119 };
const juce::Colour panel { 0xff161a17 };
const juce::Colour line { 0xff2a322b };
const juce::Colour text { 0xffe6ead8 };
const juce::Colour dim { 0xff858f80 };
const juce::Colour accent { 0xffa6e04a };      // swamp light
const juce::Colour gold { 0xffe9b949 };
const juce::Colour cloak { 0xff3b2a4c };
const juce::Colour mouth { 0xff2a0e13 };
const juce::Colour hot { 0xffff4d2e };
}

juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Avenir Next", size, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions ("Menlo", size, juce::Font::plain));
}

juce::Font title (float size)
{
    return juce::Font (juce::FontOptions ("Futura", size, juce::Font::bold));
}

// the knobs, in the order of `knobs`
const char* const knobIds[] = { "pitch", "formant", "nasal", "grit", "synth", "note", "ring", "ringHz", "mix", "output" };
const char* const knobLabels[] = { "PITCH", "FORMANT", "AMOUNT", "AMOUNT", "AMOUNT", "NOTE", "AMOUNT", "RATE", "MIX", "OUTPUT" };

}

// ----------------------------------------------------------------------------------------------- look and feel

VoicenatorLook::VoicenatorLook()
{
    setColour (juce::Slider::textBoxTextColourId, colour::dim);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, colour::accent.withAlpha (0.4f));
    setColour (juce::TextEditor::textColourId, colour::text);
    setColour (juce::TextEditor::backgroundColourId, colour::panel);
    setColour (juce::TextEditor::focusedOutlineColourId, colour::accent);
    setColour (juce::CaretComponent::caretColourId, colour::accent);
    setColour (juce::ComboBox::backgroundColourId, colour::panel);
    setColour (juce::ComboBox::outlineColourId, colour::line.brighter (0.2f));
    setColour (juce::ComboBox::textColourId, colour::text);
    setColour (juce::ComboBox::arrowColourId, colour::accent);
    setColour (juce::ComboBox::focusedOutlineColourId, colour::accent);
    setColour (juce::PopupMenu::backgroundColourId, colour::panel);
    setColour (juce::PopupMenu::textColourId, colour::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colour::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, colour::background);
}

void VoicenatorLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                                    juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) / 2;
    const auto centre = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const float stroke = 2.5f;
    const float arcRadius = radius - stroke;

    // a knob around zero (pitch, formant) fills from the middle
    const bool bipolar = slider.getMinimum() < 0 && slider.getMaximum() > 0;
    const float from = bipolar ? (start + end) / 2 : start;

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0, start, end, true);
    g.setColour (colour::line);
    g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (slider.isEnabled() ? (slider.isMouseOverOrDragging() ? colour::accent.brighter (0.2f) : colour::accent)
                                    : colour::dim);
    g.strokePath (value, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float body = arcRadius - 6;
    const auto disc = juce::Rectangle<float> (body * 2, body * 2).withCentre (centre);
    g.setGradientFill (juce::ColourGradient (colour::panel.brighter (0.12f), disc.getX(), disc.getY(),
                                             colour::panel.darker (0.2f), disc.getRight(), disc.getBottom(), false));
    g.fillEllipse (disc);
    g.setColour (colour::line.brighter (0.15f));
    g.drawEllipse (disc, 1);

    const auto tip = centre.getPointOnCircumference (body - 4, angle);
    const auto stem = centre.getPointOnCircumference (body * 0.35f, angle);
    g.setColour (colour::text);
    g.drawLine ({ stem, tip }, 2);
}

void VoicenatorLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1);
    const bool on = b.getToggleState();
    const float corner = r.getHeight() / 2;
    if (on)
    {
        g.setColour (colour::accent);
        g.fillRoundedRectangle (r, corner);
    }
    g.setColour (on ? colour::accent : (highlighted ? colour::dim : colour::line.brighter (0.25f)));
    g.drawRoundedRectangle (r, corner, 1.2f);
    g.setColour (on ? colour::background : (highlighted ? colour::text : colour::dim));
    g.setFont (font (10.5f, true).withExtraKerningFactor (0.18f));
    g.drawText (on ? "ON" : "OFF", r, juce::Justification::centred);
}

juce::Label* VoicenatorLook::createSliderTextBox (juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (mono (11));
    l->setJustificationType (juce::Justification::centred);
    l->setColour (juce::Label::textColourId, colour::dim);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::textWhenEditingColourId, colour::text);
    l->setColour (juce::Label::backgroundWhenEditingColourId, colour::panel);
    l->setColour (juce::Label::outlineWhenEditingColourId, colour::accent);
    return l;
}

// ------------------------------------------------------------------------------------------------------- editor

VoicenatorEditor::VoicenatorEditor (VoicenatorProcessor& p)
    : AudioProcessorEditor (p), proc (p), stage (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (stage);
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setLookAndFeel (&look);    // before the text box is made, or it keeps the default look
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.state, knobIds[i], k.slider);
        addAndMakeVisible (k.slider);
    }

    const struct { const char* name; const char* onId; std::vector<size_t> knobs; } layout[] = {
        { "VOICE", nullptr, { 0, 1 } },
        { "NOSE", "nasalOn", { 2 } },
        { "GRIT", "gritOn", { 3 } },
        { "SYNTH", "synthOn", { 4, 5 } },
        { "RING", "ringOn", { 6, 7 } },
        { "RADIO", "radioOn", {} },
        { "OUT", nullptr, { 8, 9 } },
    };
    for (size_t i = 0; i < boxes.size(); ++i)
    {
        auto& b = boxes[i];
        b.name = layout[i].name;
        b.onId = layout[i].onId;
        b.knobs = layout[i].knobs;
        if (b.onId != nullptr)
        {
            b.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.state, b.onId, b.toggle);
            addAndMakeVisible (b.toggle);
        }
    }

    for (int i = 0; i < p.getNumPrograms(); ++i)
        preset.addItem (p.getProgramName (i), i + 1);
    preset.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
    preset.onChange = [this] {
        if (preset.getSelectedId() > 0)
            proc.setCurrentProgram (preset.getSelectedId() - 1);
    };
    addAndMakeVisible (preset);

    startedAt = juce::Time::getMillisecondCounterHiRes();
    setResizable (true, true);
    setResizeLimits (900, 600, 1800, 1300);
    setSize (1020, 660);
    startTimerHz (30);
}

VoicenatorEditor::~VoicenatorEditor()
{
    for (auto& k : knobs)
        k.slider.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void VoicenatorEditor::poll()
{
    stage.shownLevel += (proc.level.load() - stage.shownLevel) * 0.5f;
}

void VoicenatorEditor::timerCallback()
{
    poll();
    stage.time = (juce::Time::getMillisecondCounterHiRes() - startedAt) / 1000.0;
    stage.repaint();

    // a box lights up when its switch is on: repaint the row only when one changed
    for (size_t i = 0; i < boxes.size(); ++i)
    {
        const bool on = boxes[i].onId != nullptr && param (boxes[i].onId) > 0.5f;
        if (on != shownOn[i])
        {
            shownOn[i] = on;
            repaint (boxRow.toNearestInt());
        }
    }
    if (preset.getSelectedId() != proc.getCurrentProgram() + 1)
        preset.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
}

void VoicenatorEditor::resized()
{
    auto b = getLocalBounds().toFloat();
    header = b.removeFromTop (64).reduced (22, 0);
    boxRow = b.removeFromBottom (176).reduced (22, 0).withTrimmedBottom (18);
    stage.setBounds (b.reduced (22, 4).toNearestInt());

    preset.setBounds (header.withSizeKeepingCentre (header.getWidth(), 26).removeFromRight (190).toNearestInt());

    const auto widthOf = [] (const Box& box) { return box.knobs.size() <= 1 ? 1.45f : (float) box.knobs.size(); };
    float units = 0;
    for (const auto& box : boxes)
        units += widthOf (box);
    const float gap = 10;
    const float unit = (boxRow.getWidth() - gap * (float) (boxes.size() - 1)) / units;
    auto row = boxRow;
    for (auto& box : boxes)
    {
        box.bounds = row.removeFromLeft (unit * widthOf (box));
        row.removeFromLeft (gap);
        if (box.onId != nullptr && box.knobs.empty())   // a switch only: in the middle of the box, where a knob would be
            box.toggle.setBounds (juce::Rectangle<float> (72, 30).withCentre (box.bounds.withTrimmedTop (40).getCentre()).toNearestInt());
        else if (box.onId != nullptr)
            box.toggle.setBounds (juce::Rectangle<float> (44, 20).withPosition (box.bounds.getRight() - 54, box.bounds.getY() + 10)
                                      .toNearestInt());
        if (box.knobs.empty())
            continue;
        auto inner = box.bounds.reduced (6, 0).withTrimmedTop (54).withTrimmedBottom (8);
        const float cell = juce::jmin (inner.getWidth() / (float) box.knobs.size(), unit);
        inner = inner.withSizeKeepingCentre (cell * (float) box.knobs.size(), inner.getHeight());
        for (auto k : box.knobs)
            knobs[k].slider.setBounds (inner.removeFromLeft (cell).toNearestInt());
    }
}

void VoicenatorEditor::paintBox (juce::Graphics& g, const Box& box)
{
    const bool on = box.onId == nullptr || param (box.onId) > 0.5f;
    const auto r = box.bounds;
    g.setColour (colour::panel);
    g.fillRoundedRectangle (r, 8);
    g.setColour (box.onId != nullptr && on ? colour::accent.withAlpha (0.55f) : colour::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 8, 1);

    g.setFont (font (11, true).withExtraKerningFactor (0.25f));
    g.setColour (on ? colour::text : colour::dim);
    g.drawText (box.name, r.reduced (12, 0).withTrimmedTop (12).withHeight (16), juce::Justification::centredLeft);

    g.setFont (font (9.5f, true).withExtraKerningFactor (0.2f));
    g.setColour (colour::dim);
    for (auto k : box.knobs)
    {
        const auto kb = knobs[k].slider.getBounds().toFloat();
        g.drawText (knobLabels[k], kb.withY (r.getY() + 36).withHeight (14), juce::Justification::centred);
    }
}

float Stage::amount (const char* id) const
{
    return param ((juce::String (id) + "On").toRawUTF8()) > 0.5f ? param (id) : 0.0f;
}

void Stage::paintLabels (juce::Graphics& g, const Creature::Parts& parts)
{
    const auto valueOf = [this] (const char* id) {
        auto* p = proc.state.getParameter (id);
        return p->getCurrentValueAsText();
    };
    struct Label { const char* name; juce::String value; juce::Point<float> to; bool left, on; float y; };
    const Label labels[] = {
        { "FORMANT", valueOf ("formant"), parts.formant, true, true, 0.18f },
        { "SYNTH", valueOf ("note"), parts.synth, true, amount ("synth") > 0, 0.03f },
        { "GRIT", valueOf ("grit"), parts.grit, true, amount ("grit") > 0, 0.42f },
        { "PITCH", valueOf ("pitch"), parts.pitch, false, true, 0.12f },
        { "RING", valueOf ("ringHz"), parts.ring, false, amount ("ring") > 0, 0.34f },
        { "NOSE", valueOf ("nasal"), parts.nose, false, amount ("nasal") > 0, 0.56f },
    };
    for (const auto& l : labels)
    {
        const auto stage = getLocalBounds().toFloat();
        const float x = l.left ? stage.getX() + 18 : stage.getRight() - 128;
        const float y = stage.getY() + stage.getHeight() * l.y + 12;
        const auto box = juce::Rectangle<float> (110, 34).withPosition (x, y);
        const auto anchor = juce::Point<float> (l.left ? box.getRight() + 4 : box.getX() - 4, box.getY() + 9);
        const auto colourOf = l.on ? colour::accent : colour::dim.withAlpha (0.6f);

        juce::Path leader;
        leader.startNewSubPath (anchor);
        leader.lineTo (anchor.x + (l.left ? 14.0f : -14.0f), anchor.y);
        leader.lineTo (l.to);
        g.setColour (colourOf.withAlpha (l.on ? 0.55f : 0.35f));
        const float dashes[] = { 3, 3 };
        juce::PathStrokeType (1).createDashedStroke (leader, leader, dashes, 2);
        g.fillPath (leader);
        g.setColour (colourOf);
        g.fillEllipse (juce::Rectangle<float> (5, 5).withCentre (l.to));

        const auto just = l.left ? juce::Justification::centredRight : juce::Justification::centredLeft;
        g.setFont (font (10.5f, true).withExtraKerningFactor (0.22f));
        g.setColour (l.on ? colour::text : colour::dim);
        g.drawText (l.name, box.withHeight (16), just);
        g.setFont (mono (11));
        g.setColour (l.on ? colour::accent : colour::dim);
        g.drawText (l.on ? l.value : juce::String ("off"), box.withTrimmedTop (16).withHeight (16), just);
    }
}

void VoicenatorEditor::paint (juce::Graphics& g)
{
    g.fillAll (colour::background);

    // header
    const auto name = title (30);
    g.setFont (name);
    g.setColour (colour::accent);
    g.drawText ("VOICENATOR", header.withTrimmedTop (4), juce::Justification::centredLeft);
    g.setFont (font (11, true).withExtraKerningFactor (0.3f));
    g.setColour (colour::dim);
    const float after = juce::GlyphArrangement::getStringWidth (name, "VOICENATOR") + 24;
    g.drawText ("VOICE CHANGER", header.withTrimmedLeft (after).withTrimmedTop (8), juce::Justification::centredLeft);

    for (const auto& box : boxes)
        paintBox (g, box);
}

void Stage::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (background.isNull())
    {
        // a spot of swamp light behind him and his shadow, painted once per size, at the screen's scale
        const float scale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();
        background = juce::Image (juce::Image::RGB, juce::roundToInt (r.getWidth() * scale), juce::roundToInt (r.getHeight() * scale), true);
        juce::Graphics b (background);
        b.addTransform (juce::AffineTransform::scale (scale));
        b.fillAll (colour::background);
        juce::Path clip;
        clip.addRoundedRectangle (r, 10);
        b.reduceClipRegion (clip);
        b.fillAll (colour::stage);
        const auto spot = r.getCentre().translated (0, -r.getHeight() * 0.05f);
        b.setGradientFill (juce::ColourGradient (colour::accent.withAlpha (0.16f), spot.x, spot.y, colour::accent.withAlpha (0.0f),
                                                 spot.x + r.getHeight() * 0.62f, spot.y, true));
        b.fillRect (r);
        b.setColour (juce::Colours::black.withAlpha (0.3f));
        b.fillEllipse (juce::Rectangle<float> (r.getHeight() * 1.1f, r.getHeight() * 0.12f).withCentre ({ r.getCentreX(), r.getBottom() - 6 }));
    }
    g.drawImage (background, r);

    {
        juce::Graphics::ScopedSaveState keep (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, 10);
        g.reduceClipRegion (clip);
        creature.pitch = param ("pitch") / 24.0f;
        creature.formant = param ("formant") / 12.0f;
        creature.nasal = amount ("nasal");
        creature.grit = amount ("grit");
        creature.synth = amount ("synth");
        creature.ring = amount ("ring");
        creature.ringHz = param ("ringHz");
        creature.mouth = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (shownLevel, -80.0f) + 48) / 40);
        creature.time = time;
        paintLabels (g, creature.paint (g, r.reduced (150, 8)));
    }
    g.setColour (colour::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 10, 1);
}
