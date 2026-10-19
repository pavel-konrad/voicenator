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
const juce::Colour skin { 0xff79a544 };
const juce::Colour skinLow { 0xff4c6136 };      // a low formant: a bigger, older, darker head
const juce::Colour skinHigh { 0xff98c94f };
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

constexpr double twoPi = 6.28318530717958647692;

// the knobs, in the order of `knobs`
const char* const knobIds[] = { "pitch", "formant", "nasal", "grit", "synth", "note", "ring", "ringHz", "mix", "output" };
const char* const knobLabels[] = { "PITCH", "FORMANT", "AMOUNT", "AMOUNT", "AMOUNT", "NOTE", "AMOUNT", "RATE", "MIX", "OUTPUT" };

juce::Point<float> quad (juce::Point<float> a, juce::Point<float> c, juce::Point<float> b, float t)
{
    const float s = 1 - t;
    return a * (s * s) + c * (2 * s * t) + b * (t * t);
}
}

// ----------------------------------------------------------------------------------------------- look and feel

GrimbleLook::GrimbleLook()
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

void GrimbleLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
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

void GrimbleLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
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

juce::Label* GrimbleLook::createSliderTextBox (juce::Slider& slider)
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

// ---------------------------------------------------------------------------------------------------- creature

Creature::Parts Creature::paint (juce::Graphics& g, juce::Rectangle<float> area) const
{
    using P = juce::Point<float>;
    const float u = juce::jmin (area.getHeight() / 9.6f, area.getWidth() / 13.0f);
    const float hs = 1 - 0.14f * formant;
    const float W = 2.55f * u * hs, H = 2.95f * u * hs;
    const float bob = 0.05f * u * (float) std::sin (time * 1.4);
    const P c (area.getCentreX(), area.getY() + area.getHeight() * 0.44f + bob);
    const auto at = [&] (float x, float y) { return c + P (x, y); };
    Parts parts;

    const auto skinAt = formant >= 0 ? colour::skin.interpolatedWith (colour::skinHigh, formant)
                                     : colour::skin.interpolatedWith (colour::skinLow, -formant);
    const auto outline = skinAt.darker (1.4f);
    const float stroke = juce::jmax (1.0f, 0.06f * u);

    // the cloak, down to the bottom of the stage
    {
        juce::Path p;
        const float bottom = area.getBottom() + 2;
        p.startNewSubPath (at (-0.36f * W, 0.72f * H));
        p.quadraticTo (at (-0.55f * W, H + 0.5f * u), at (-1.7f * W, H + 1.5f * u));
        p.lineTo (c.x - 2.0f * W, bottom);
        p.lineTo (c.x + 2.0f * W, bottom);
        p.lineTo (at (1.7f * W, H + 1.5f * u));
        p.quadraticTo (at (0.55f * W, H + 0.5f * u), at (0.36f * W, 0.72f * H));
        p.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour::cloak.brighter (0.25f), c.x, c.y + H, colour::cloak.darker (0.6f),
                                                 c.x, bottom, false));
        g.fillPath (p);
        g.setColour (colour::cloak.darker (0.8f));
        g.strokePath (p, juce::PathStrokeType (stroke));
        // the clasp
        const auto clasp = juce::Rectangle<float> (0.5f * u, 0.5f * u).withCentre (at (0, H + 0.42f * u));
        g.setColour (colour::gold);
        g.fillEllipse (clasp);
        g.setColour (colour::gold.darker (0.8f));
        g.drawEllipse (clasp, stroke);
    }

    // the ears, behind the head: pitch makes them long and lifts them
    const float earLen = u * (1.85f + 0.8f * pitch) * hs;
    const float earLift = u * (0.45f + 1.25f * pitch);
    for (int side = -1; side <= 1; side += 2)
    {
        const float s = (float) side;
        const P top = at (s * 0.78f * W, -0.42f * H), low = at (s * 0.84f * W, 0.14f * H);
        const P tip = at (s * (W + earLen), -0.12f * H - earLift);
        const P upper = at (s * (W + earLen * 0.45f), -0.58f * H - earLift * 0.55f);
        const P lower = at (s * (W + earLen * 0.5f), 0.08f * H - earLift * 0.25f);
        juce::Path ear;
        ear.startNewSubPath (top);
        ear.quadraticTo (upper, tip);
        ear.quadraticTo (lower, low);
        ear.closeSubPath();
        g.setGradientFill (juce::ColourGradient (skinAt.brighter (0.1f), top.x, top.y, skinAt.darker (0.35f), tip.x, tip.y, false));
        g.fillPath (ear);
        g.setColour (outline);
        g.strokePath (ear, juce::PathStrokeType (stroke));

        const P mid = (top + low) * 0.5f;
        const auto in = [&] (P p, float k) { return mid + (p - mid) * k + P (s * 0.1f * W, 0); };
        juce::Path inner;
        inner.startNewSubPath (in (top, 0.6f));
        inner.quadraticTo (in (upper, 0.78f), in (tip, 0.8f));
        inner.quadraticTo (in (lower, 0.78f), in (low, 0.6f));
        inner.closeSubPath();
        g.setColour (juce::Colour (0xffb86d5c).withAlpha (0.55f));
        g.fillPath (inner);

        if (side > 0)
            parts.ear = tip;

        // ring: a gold earring that swings at the ring's rate
        if (ring > 0.001f)
        {
            const P hook = quad (low, lower, tip, 0.22f) + P (0, 0.05f * u);
            const double swing = juce::jlimit (0.4, 5.0, ringHz / 25.0);
            const float angle = 0.4f * (float) std::sin (twoPi * swing * time + side);
            const float r = 0.34f * u;
            const P centre = hook + P (std::sin (angle) * r, std::cos (angle) * r);
            g.setColour (colour::gold.withAlpha (juce::jlimit (0.0f, 1.0f, ring * 2)));
            g.drawEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (centre), juce::jmax (1.5f, 0.11f * u));
            if (side > 0)
                parts.earring = centre + P (r, 0);
        }
        else if (side > 0)
        {
            parts.earring = quad (low, lower, tip, 0.22f) + P (0, 0.4f * u);
        }
    }

    // the head
    juce::Path head;
    head.startNewSubPath (at (0, -H));
    head.cubicTo (at (0.62f * W, -H), at (W, -0.75f * H), at (W, -0.25f * H));
    head.cubicTo (at (W, 0.25f * H), at (0.72f * W, 0.6f * H), at (0.42f * W, 0.82f * H));
    head.cubicTo (at (0.3f * W, 0.95f * H), at (0.12f * W, H), at (0, H));
    head.cubicTo (at (-0.12f * W, H), at (-0.3f * W, 0.95f * H), at (-0.42f * W, 0.82f * H));
    head.cubicTo (at (-0.72f * W, 0.6f * H), at (-W, 0.25f * H), at (-W, -0.25f * H));
    head.cubicTo (at (-W, -0.75f * H), at (-0.62f * W, -H), at (0, -H));
    head.closeSubPath();
    g.setGradientFill (juce::ColourGradient (skinAt.brighter (0.25f), c.x - 0.4f * W, c.y - 0.8f * H,
                                             skinAt.darker (0.45f), c.x + 0.6f * W, c.y + H, true));
    g.fillPath (head);
    g.setColour (outline);
    g.strokePath (head, juce::PathStrokeType (stroke));
    parts.head = at (-0.92f * W, -0.62f * H);

    // wrinkles, warts, a tuft
    g.setColour (outline.withAlpha (0.35f));
    for (int k = 0; k < 3; ++k)
    {
        juce::Path wrinkle;
        const float y = -0.66f * H + (float) k * 0.08f * H;
        const float half = (0.28f - 0.05f * (float) k) * W;
        wrinkle.startNewSubPath (at (-half, y));
        wrinkle.quadraticTo (at (0, y - 0.05f * H), at (half, y));
        g.strokePath (wrinkle, juce::PathStrokeType (stroke * 0.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (skinAt.darker (0.6f));
    g.fillEllipse (juce::Rectangle<float> (0.16f * u, 0.16f * u).withCentre (at (0.6f * W, -0.52f * H)));
    g.fillEllipse (juce::Rectangle<float> (0.11f * u, 0.11f * u).withCentre (at (-0.55f * W, 0.32f * H)));
    g.setColour (outline);
    for (int k = -1; k <= 1; ++k)
    {
        juce::Path hair;
        const P root = at ((float) k * 0.06f * W, -0.98f * H);
        hair.startNewSubPath (root);
        hair.quadraticTo (root + P ((float) k * 0.3f * u, -0.5f * u), root + P ((float) k * 0.55f * u + 0.2f * u, -0.75f * u));
        g.strokePath (hair, juce::PathStrokeType (stroke * 1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // synth: an antenna grows out of his head, its light blinks
    if (synth > 0.001f)
    {
        const P base = at (0.22f * W, -0.95f * H);
        const P top = base + P (0.25f * u * synth, -1.5f * u * synth);
        g.setColour (juce::Colour (0xff9aa3a8));
        g.drawLine ({ base, top }, juce::jmax (1.5f, 0.08f * u));
        g.setColour (juce::Colour (0xff6d7579));
        g.fillRoundedRectangle (juce::Rectangle<float> (0.4f * u, 0.16f * u).withCentre (base), 0.05f * u);
        const float blink = 0.55f + 0.45f * (float) std::sin (twoPi * 2.2 * time);
        const float r = 0.2f * u * (0.5f + 0.5f * synth);
        g.setColour (colour::accent.withAlpha (0.25f * blink));
        g.fillEllipse (juce::Rectangle<float> (5 * r, 5 * r).withCentre (top));
        g.setColour (colour::accent.interpolatedWith (juce::Colours::white, 0.3f * blink));
        g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (top));
        parts.antenna = top;
    }
    else
    {
        parts.antenna = at (0.22f * W, -1.05f * H);
    }

    // the eyes: grit makes them burn
    const double blinkPhase = std::fmod (time, 3.7);
    const float open = blinkPhase > 3.58 ? 0.12f : 1.0f;
    for (int side = -1; side <= 1; side += 2)
    {
        const float s = (float) side;
        const P e = at (s * 0.36f * W, -0.1f * H);
        const float w = 0.36f * W, h = 0.2f * H * open;
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillEllipse (juce::Rectangle<float> (w * 1.35f, 0.3f * H).withCentre (e + P (0, 0.01f * H)));

        const P outer = e + P (s * w / 2, -0.07f * H), inner = e + P (-s * w / 2, 0.03f * H);
        juce::Path eye;
        eye.startNewSubPath (inner);
        eye.quadraticTo (e + P (0, -h), outer);
        eye.quadraticTo (e + P (0, h * 0.9f), inner);
        eye.closeSubPath();
        const auto white = juce::Colour (0xfff0d264).interpolatedWith (colour::hot, juce::jlimit (0.0f, 1.0f, grit * 1.3f));
        if (grit > 0.001f)
        {
            g.setColour (colour::hot.withAlpha (0.3f * grit));
            g.fillEllipse (juce::Rectangle<float> (w * 1.6f, 0.4f * H).withCentre (e));
        }
        g.setColour (white);
        g.fillPath (eye);
        {
            juce::Graphics::ScopedSaveState keep (g);
            g.reduceClipRegion (eye);
            g.setColour (juce::Colours::black);
            g.fillEllipse (juce::Rectangle<float> (0.085f * W, 0.26f * H).withCentre (e + P (-s * 0.02f * W, 0)));
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.fillEllipse (juce::Rectangle<float> (0.05f * W, 0.05f * W).withCentre (e + P (-s * 0.05f * W, -0.04f * H)));
        }
        g.setColour (outline);
        g.strokePath (eye, juce::PathStrokeType (stroke));
        // the brow, low at the nose: evil
        g.drawLine ({ at (s * 0.1f * W, -0.22f * H), at (s * 0.64f * W, -0.37f * H) }, juce::jmax (2.0f, 0.17f * u));
        if (side < 0)
            parts.eye = outer;
    }

    // the mouth, under the nose: opens with the output
    const float y0 = 0.6f * H;
    const P left = at (-0.44f * W, y0 - 0.08f * H), right = at (0.44f * W, y0 - 0.08f * H);
    const P upperCtrl = at (0, y0 + 0.1f * H);
    const float gap = (0.03f + 0.24f * juce::jlimit (0.0f, 1.0f, mouth)) * H;
    const P lowerCtrl = at (0, y0 + 0.1f * H + 2 * gap);
    juce::Path lips;
    lips.startNewSubPath (left);
    lips.quadraticTo (upperCtrl, right);
    lips.quadraticTo (lowerCtrl, left);
    lips.closeSubPath();
    g.setColour (colour::mouth);
    g.fillPath (lips);
    {
        juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (lips);
        g.setColour (juce::Colour (0xffa2363a));
        g.fillEllipse (juce::Rectangle<float> (0.45f * W, 0.25f * H).withCentre (quad (left, lowerCtrl, right, 0.5f)));
        // crooked upper teeth
        g.setColour (juce::Colour (0xffe9e1bf));
        const float teeth[][3] = { { 0.3f, 0.07f, 0.1f }, { 0.43f, 0.05f, 0.07f }, { 0.62f, 0.06f, 0.11f } };
        for (const auto& t : teeth)
        {
            const P root = quad (left, upperCtrl, right, t[0]);
            juce::Path tooth;
            tooth.addTriangle (root + P (-t[1] * W, -0.02f * H), root + P (t[1] * W, -0.02f * H), root + P (0.01f * W, t[2] * H));
            g.fillPath (tooth);
        }
    }
    g.setColour (juce::Colour (0xffeee6c4));
    for (float t : { 0.27f, 0.74f })    // two fangs from below, over the lip
    {
        const P root = quad (left, lowerCtrl, right, t) + P (0, 0.02f * H);
        juce::Path fang;
        fang.addTriangle (root + P (-0.055f * W, 0), root + P (0.055f * W, 0), root + P (0.01f * W, -0.17f * H));
        g.fillPath (fang);
        g.setColour (outline.withAlpha (0.5f));
        g.strokePath (fang, juce::PathStrokeType (stroke * 0.6f));
        g.setColour (juce::Colour (0xffeee6c4));
    }
    g.setColour (outline);
    g.strokePath (lips, juce::PathStrokeType (stroke));

    // stubble from grit
    if (grit > 0.001f)
    {
        juce::Random dots (7);
        g.setColour (outline.withAlpha (0.55f * grit));
        for (int k = 0; k < 40; ++k)
        {
            const float x = (dots.nextFloat() * 2 - 1) * 0.42f * W;
            const float y = (0.68f + 0.27f * dots.nextFloat()) * H * (1 - 0.6f * std::abs (x) / W);
            g.fillEllipse (juce::Rectangle<float> (0.05f * u, 0.05f * u).withCentre (at (x, y)));
        }
    }

    // the nose, over the mouth: the nose knob makes it long and red
    const float tipY = (0.2f + 0.15f * nasal) * H;
    const float r = 0.13f * W * (1 + 0.45f * nasal);
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.fillEllipse (juce::Rectangle<float> (2.6f * r, 1.3f * r).withCentre (at (0.02f * W, tipY + 0.95f * r)));
    juce::Path bridge;
    bridge.startNewSubPath (at (-0.05f * W, -0.16f * H));
    bridge.quadraticTo (at (-0.1f * W, tipY * 0.5f), at (-0.8f * r, tipY - 0.2f * r));
    bridge.lineTo (at (0.8f * r, tipY - 0.2f * r));
    bridge.quadraticTo (at (0.13f * W, tipY * 0.45f), at (0.05f * W, -0.16f * H));
    bridge.closeSubPath();
    g.setGradientFill (juce::ColourGradient (skinAt.brighter (0.3f), c.x - 0.1f * W, c.y, skinAt.darker (0.35f), c.x + 0.12f * W,
                                             c.y + tipY, false));
    g.fillPath (bridge);
    g.setColour (outline.withAlpha (0.7f));
    g.strokePath (bridge, juce::PathStrokeType (stroke));
    const auto bulb = juce::Rectangle<float> (2.1f * r, 1.75f * r).withCentre (at (0.03f * W, tipY));
    const auto noseColour = skinAt.interpolatedWith (juce::Colour (0xffd2563f), 0.75f * nasal);
    g.setGradientFill (juce::ColourGradient (noseColour.brighter (0.3f), bulb.getX(), bulb.getY(), noseColour.darker (0.3f),
                                             bulb.getRight(), bulb.getBottom(), false));
    g.fillEllipse (bulb);
    g.setColour (outline);
    g.drawEllipse (bulb, stroke);
    g.setColour (colour::mouth.withAlpha (0.8f));
    for (float s : { -1.0f, 1.0f })
        g.fillEllipse (juce::Rectangle<float> (0.45f * r, 0.3f * r).withCentre (bulb.getCentre() + P (s * 0.38f * r, 0.42f * r)));
    parts.nose = bulb.getCentre() + P (r, 0);

    return parts;
}

// ------------------------------------------------------------------------------------------------------- editor

GrimbleEditor::GrimbleEditor (GrimbleProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&look);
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
    setResizeLimits (820, 600, 1800, 1300);
    setSize (940, 660);
    startTimerHz (60);
}

GrimbleEditor::~GrimbleEditor()
{
    for (auto& k : knobs)
        k.slider.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

float GrimbleEditor::amount (const char* id) const
{
    return param ((juce::String (id) + "On").toRawUTF8()) > 0.5f ? param (id) : 0.0f;
}

void GrimbleEditor::poll()
{
    shownLevel += (proc.level.load() - shownLevel) * 0.5f;
}

void GrimbleEditor::timerCallback()
{
    poll();
    time = (juce::Time::getMillisecondCounterHiRes() - startedAt) / 1000.0;
    repaint();
}

void GrimbleEditor::resized()
{
    auto b = getLocalBounds().toFloat();
    header = b.removeFromTop (64).reduced (22, 0);
    boxRow = b.removeFromBottom (176).reduced (22, 0).withTrimmedBottom (18);
    stage = b.reduced (22, 4);

    preset.setBounds (header.withSizeKeepingCentre (header.getWidth(), 26).removeFromRight (190).toNearestInt());

    const auto widthOf = [] (const Box& box) { return box.knobs.size() == 1 ? 1.45f : (float) box.knobs.size(); };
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
        if (box.onId != nullptr)
            box.toggle.setBounds (juce::Rectangle<float> (44, 20).withPosition (box.bounds.getRight() - 54, box.bounds.getY() + 10)
                                      .toNearestInt());
        auto inner = box.bounds.reduced (6, 0).withTrimmedTop (54).withTrimmedBottom (8);
        const float cell = juce::jmin (inner.getWidth() / (float) box.knobs.size(), unit);
        inner = inner.withSizeKeepingCentre (cell * (float) box.knobs.size(), inner.getHeight());
        for (auto k : box.knobs)
            knobs[k].slider.setBounds (inner.removeFromLeft (cell).toNearestInt());
    }
}

void GrimbleEditor::paintBox (juce::Graphics& g, const Box& box)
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

void GrimbleEditor::paintLabels (juce::Graphics& g, const Creature::Parts& parts)
{
    const auto valueOf = [this] (const char* id) {
        auto* p = proc.state.getParameter (id);
        return p->getCurrentValueAsText();
    };
    struct Label { const char* name; juce::String value; juce::Point<float> to; bool left, on; float y; };
    const Label labels[] = {
        { "FORMANT", valueOf ("formant"), parts.head, true, true, 0.18f },
        { "SYNTH", valueOf ("note"), parts.antenna, true, amount ("synth") > 0, 0.03f },
        { "GRIT", valueOf ("grit"), parts.eye, true, amount ("grit") > 0, 0.42f },
        { "PITCH", valueOf ("pitch"), parts.ear, false, true, 0.12f },
        { "RING", valueOf ("ringHz"), parts.earring, false, amount ("ring") > 0, 0.34f },
        { "NOSE", valueOf ("nasal"), parts.nose, false, amount ("nasal") > 0, 0.56f },
    };
    for (const auto& l : labels)
    {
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

void GrimbleEditor::paint (juce::Graphics& g)
{
    g.fillAll (colour::background);

    // header
    g.setFont (title (30));
    g.setColour (colour::accent);
    g.drawText ("GRIMBLE", header.withTrimmedTop (4), juce::Justification::centredLeft);
    g.setFont (font (11, true).withExtraKerningFactor (0.3f));
    g.setColour (colour::dim);
    g.drawText ("VOICE GOBLIN", header.withTrimmedLeft (168).withTrimmedTop (8), juce::Justification::centredLeft);

    // the stage: a spot of swamp light behind him
    g.setColour (colour::stage);
    g.fillRoundedRectangle (stage, 10);
    {
        juce::Graphics::ScopedSaveState keep (g);
        juce::Path clip;
        clip.addRoundedRectangle (stage, 10);
        g.reduceClipRegion (clip);
        const auto spot = stage.getCentre().translated (0, -stage.getHeight() * 0.05f);
        g.setGradientFill (juce::ColourGradient (colour::accent.withAlpha (0.16f), spot.x, spot.y, colour::accent.withAlpha (0.0f),
                                                 spot.x + stage.getHeight() * 0.62f, spot.y, true));
        g.fillRect (stage);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillEllipse (juce::Rectangle<float> (stage.getHeight() * 1.1f, stage.getHeight() * 0.12f)
                           .withCentre ({ stage.getCentreX(), stage.getBottom() - 6 }));

        Creature creature;
        creature.pitch = param ("pitch") / 24.0f;
        creature.formant = param ("formant") / 12.0f;
        creature.nasal = amount ("nasal");
        creature.grit = amount ("grit");
        creature.synth = amount ("synth");
        creature.ring = amount ("ring");
        creature.ringHz = param ("ringHz");
        creature.mouth = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (shownLevel, -80.0f) + 48) / 40);
        creature.time = time;
        const auto parts = creature.paint (g, stage.reduced (150, 8));
        paintLabels (g, parts);
    }
    g.setColour (colour::line);
    g.drawRoundedRectangle (stage.reduced (0.5f), 10, 1);

    for (const auto& box : boxes)
        paintBox (g, box);
}
