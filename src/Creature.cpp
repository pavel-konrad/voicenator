#include "Creature.h"
#include "GoblinMesh.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr double twoPi = 6.28318530717958647692;
constexpr float cameraDistance = 9.0f;

struct V
{
    float x = 0, y = 0, z = 0;
    V operator+ (V o) const { return { x + o.x, y + o.y, z + o.z }; }
    V operator- (V o) const { return { x - o.x, y - o.y, z - o.z }; }
    V operator* (float k) const { return { x * k, y * k, z * k }; }
    float dot (V o) const { return x * o.x + y * o.y + z * o.z; }
    V cross (V o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
    V normalised() const { const float l = std::sqrt (dot (*this)); return l > 0 ? *this * (1 / l) : *this; }
};

V pivotOf (int which) { const auto& p = goblin::pivots[which]; return { p.x, p.y, p.z }; }
V axisOf (int which) { const auto& p = goblin::pivots[which]; return { p.ax, p.ay, p.az }; }

// turns about the axis pointing at the viewer
V roll (V d, float angle)
{
    const float c = std::cos (angle), s = std::sin (angle);
    return { d.x * c - d.y * s, d.x * s + d.y * c, d.z };
}

// stretches along an axis and across it, from a point
V stretch (V p, V from, V axis, float along, float across)
{
    const V d = p - from;
    const float a = d.dot (axis);
    return from + axis * (a * along) + (d - axis * a) * across;
}

const juce::Colour accent { 0xffa6e04a };
}

Creature::Parts Creature::paint (juce::Graphics& g, juce::Rectangle<float> area) const
{
    using namespace goblin;
    const float open = 1 + 1.6f * juce::jlimit (0.0f, 1.0f, mouth);
    const float blink = std::fmod (time, 3.7) > 3.58 ? 0.1f : 1.0f;
    const float headScale = 1 - 0.14f * formant;
    const float earLength = 1 + 0.38f * pitch, earLift = 0.5f * pitch;
    const float swing = 0.45f * (float) std::sin (twoPi * juce::jlimit (0.4, 5.0, ringHz / 25.0) * time);
    const float yaw = 0.24f * (float) std::sin (0.43 * time) + 0.06f * (float) std::sin (1.07 * time);
    const float tilt = 0.06f + 0.05f * (float) std::sin (0.31 * time);
    const float bob = 0.03f * (float) std::sin (1.4 * time);

    const auto hidden = [&] (int which) {
        return ((which == part::Antenna || which == part::Bulb) && synth <= 0.001f)
               || ((which == part::RingLeft || which == part::RingRight) && ring <= 0.001f);
    };

    // a point of a part, moved as that part moves, then with the head, then turned to the camera
    const auto move = [&] (V p, int which) {
        if (which == part::EarLeft || which == part::EarRight || which == part::RingLeft || which == part::RingRight)
        {
            const bool right = which == part::EarRight || which == part::RingRight;
            const int ear = right ? part::EarRight : part::EarLeft;
            const V root = pivotOf (ear), axis = axisOf (ear);
            const auto earMove = [&] (V q) { return root + roll (stretch (q, root, axis, earLength, 1) - root, (right ? 1 : -1) * earLift); };
            if (which == ear)
            {
                p = earMove (p);
            }
            else
            {
                const V hook = pivotOf (which);
                const float size = juce::jlimit (0.0f, 1.0f, ring * 3);
                p = earMove (hook) + roll (p - hook, right ? swing : -swing) * size;
            }
        }
        else if (which == part::Nose)
        {
            p = stretch (p, pivotOf (part::Nose), axisOf (part::Nose), 1 + 0.75f * nasal, 1 + 0.4f * nasal);
        }
        else if (which == part::Mouth)
        {
            p = stretch (p, pivotOf (part::Mouth), axisOf (part::Mouth), open, 1);
        }
        else if (which == part::Jaw)
        {
            p = p + axisOf (part::Mouth) * (0.16f * (open - 1));
        }
        else if (which == part::Antenna || which == part::Bulb)
        {
            p = pivotOf (part::Antenna) + (p - pivotOf (part::Antenna)) * synth;
        }
        else if (which == part::Eyes || which == part::Pupils)
        {
            p.y = pivotOf (part::Eyes).y + (p.y - pivotOf (part::Eyes).y) * blink;
        }
        if (which != part::Body)
        {
            const V neck { 0, -1.0f, 0 };
            p = neck + (p - neck) * headScale;
        }
        p.y += bob;
        // turn: yaw about y, then a little nod about x
        const float cy = std::cos (yaw), sy = std::sin (yaw), cx = std::cos (tilt), sx = std::sin (tilt);
        p = { p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy };
        p = { p.x, p.y * cx - p.z * sx, p.y * sx + p.z * cx };
        return p;
    };

    const float k = area.getHeight() / 4.3f;
    const auto centre = area.getCentre().translated (0, -0.05f * k);
    const auto project = [&] (V p) {
        const float f = cameraDistance / (cameraDistance - p.z);
        return juce::Point<float> (centre.x + p.x * k * f, centre.y - p.y * k * f);
    };

    // the palette, from the sound
    const juce::Colour skin = formant >= 0 ? juce::Colour (0xff79a544).interpolatedWith (juce::Colour (0xff98c94f), formant)
                                           : juce::Colour (0xff79a544).interpolatedWith (juce::Colour (0xff4c6136), -formant);
    const float blinkLight = 0.55f + 0.45f * (float) std::sin (twoPi * 2.2 * time);
    juce::Colour palette[material::count];
    palette[material::Skin] = skin;
    palette[material::SkinDark] = skin.darker (0.7f);
    palette[material::InnerEar] = juce::Colour (0xffb86d5c);
    palette[material::Eye] = juce::Colour (0xfff0d264).interpolatedWith (juce::Colour (0xffff4d2e), juce::jlimit (0.0f, 1.0f, grit * 1.3f));
    palette[material::Pupil] = juce::Colour (0xff0a0a0a);
    palette[material::Mouth] = juce::Colour (0xff2a0e13);
    palette[material::Tooth] = juce::Colour (0xffeee6c4);
    palette[material::Cloak] = juce::Colour (0xff4a3560);
    palette[material::Gold] = juce::Colour (0xffe9b949);
    palette[material::Metal] = juce::Colour (0xff9aa3a8);
    palette[material::Light] = accent.interpolatedWith (juce::Colours::white, 0.35f * blinkLight);
    palette[material::NoseTip] = skin.interpolatedWith (juce::Colour (0xffd2563f), 0.8f * nasal);
    palette[material::Tongue] = juce::Colour (0xffa2363a);
    const auto glows = [&] (int m) { return m == material::Light || (m == material::Eye && grit > 0.001f); };

    const int numVertices = (int) (sizeof (vertices) / sizeof (vertices[0]));
    world.resize ((size_t) numVertices * 3);
    for (int i = 0; i < numVertices; ++i)
    {
        const auto& v = vertices[i];
        const V p = move ({ v.x, v.y, v.z }, v.part);
        world[(size_t) i * 3] = p.x;
        world[(size_t) i * 3 + 1] = p.y;
        world[(size_t) i * 3 + 2] = p.z;
    }
    const auto at = [&] (int i) { return V { world[(size_t) i * 3], world[(size_t) i * 3 + 1], world[(size_t) i * 3 + 2] }; };

    const V light = V { -0.45f, 0.65f, 0.62f }.normalised();
    const V camera { 0, 0, cameraDistance };
    visible.clear();
    for (const auto& t : triangles)
    {
        const int which = vertices[t.a].part;
        if (hidden (which))
            continue;
        const V a = at (t.a), b = at (t.b), c = at (t.c);
        V n = (b - a).cross (c - a).normalised();
        const V mid = (a + b + c) * (1.0f / 3);
        if (n.dot (camera - mid) <= 0)
        {
            if (t.material != material::Gold)     // the earrings are thin: both sides
                continue;
            n = n * -1;
        }
        auto colour = palette[t.material];
        if (glows (t.material))
        {
            colour = colour.brighter (0.15f);
        }
        else
        {
            const float diffuse = std::max (0.0f, n.dot (light));
            const float rim = std::pow (1 - std::max (0.0f, n.z), 3.0f);
            colour = colour.withMultipliedBrightness (0.38f + 0.75f * diffuse)
                         .interpolatedWith (accent, 0.28f * rim);
        }
        // small features sit on the surface; drawn back to front by their middle they could sink into a big face of
        // the head, so they come a little forward
        float bias = 0;
        switch (t.material)
        {
            case material::Eye: case material::Mouth: bias = 0.25f; break;
            case material::Pupil: case material::Tooth: case material::Tongue: bias = 0.35f; break;
            case material::SkinDark: case material::NoseTip: case material::InnerEar: bias = 0.15f; break;
            default: break;
        }
        if (which == part::Nose)
            bias = std::max (bias, 0.2f);
        visible.push_back ({ mid.z + bias, project (a), project (b), project (c), colour });
    }
    std::sort (visible.begin(), visible.end(), [] (const Face& x, const Face& y) { return x.depth < y.depth; });

    // glows behind: the eyes when they burn, the antenna's light
    if (grit > 0.001f)
        for (float side : { -1.0f, 1.0f })
        {
            const auto e = project (move ({ 0.31f * side, 0.16f, 0.9f }, part::Eyes));
            g.setColour (juce::Colour (0xffff4d2e).withAlpha (0.35f * grit));
            g.fillEllipse (juce::Rectangle<float> (0.55f * k, 0.4f * k).withCentre (e));
        }

    // each face a little bigger than it is, half a pixel out from its middle: antialiased edges of neighbours
    // would otherwise leave hairline seams between them (cheaper than stroking every face)
    juce::Path tri;
    for (const auto& f : visible)
    {
        const auto mid = (f.a + f.b + f.c) / 3.0f;
        const auto grow = [&] (juce::Point<float> p) {
            const auto d = p - mid;
            const float l = d.getDistanceFromOrigin();
            return l > 0 ? p + d * (0.6f / l) : p;
        };
        tri.clear();
        tri.addTriangle (grow (f.a), grow (f.b), grow (f.c));
        g.setColour (f.colour);
        g.fillPath (tri);
    }

    if (synth > 0.001f)
    {
        const auto bulb = project (move (pivotOf (part::Antenna) + axisOf (part::Antenna) * 0.9f, part::Bulb));
        g.setColour (accent.withAlpha (0.22f * blinkLight * synth));
        g.fillEllipse (juce::Rectangle<float> (0.7f * k, 0.7f * k).withCentre (bulb));
    }

    Parts parts;
    parts.ear = project (move (pivotOf (part::EarRight) + axisOf (part::EarRight) * 1.2f, part::EarRight));
    parts.head = project (move ({ -0.85f, 0.65f, 0.35f }, part::Head));
    parts.nose = project (move (pivotOf (part::Nose) + axisOf (part::Nose) * 0.62f, part::Nose));
    parts.eye = project (move ({ -0.42f, 0.2f, 0.85f }, part::Eyes));
    parts.antenna = synth > 0.001f ? project (move (pivotOf (part::Antenna) + axisOf (part::Antenna) * 0.9f, part::Bulb))
                                   : project (move ({ 0.25f, 1.15f, 0 }, part::Head));
    parts.earring = ring > 0.001f ? project (move (pivotOf (part::RingRight) + V { 0, -0.16f, 0 }, part::RingRight))
                                  : project (move (pivotOf (part::RingRight), part::EarRight));
    return parts;
}
