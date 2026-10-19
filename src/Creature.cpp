#include "Creature.h"
#include "RobotMesh.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace
{
constexpr double twoPi = 6.28318530717958647692;
constexpr float cameraDistance = 11.0f;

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

V pivotOf (int which) { const auto& p = robot::pivots[which]; return { p.x, p.y, p.z }; }
V axisOf (int which) { const auto& p = robot::pivots[which]; return { p.ax, p.ay, p.az }; }

// turns about the vertical axis through `centre`
V yawAbout (V p, V centre, float angle)
{
    const float c = std::cos (angle), s = std::sin (angle);
    const V d = p - centre;
    return centre + V { d.x * c + d.z * s, d.y, -d.x * s + d.z * c };
}

// a fixed pseudo-random number in -1..1 for a vertex: where the tin dents
float noiseOf (int i)
{
    auto h = (unsigned) i * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return (float) (h & 0xffff) / 32767.5f - 1;
}

const juce::Colour accent { 0xffa6e04a };
const juce::Colour hot { 0xffff4d2e };
}

Creature::Parts Creature::paint (juce::Graphics& g, juce::Rectangle<float> area) const
{
    using namespace robot;
    const float lift = 0.32f * juce::jlimit (-0.6f, 1.0f, pitch);          // the head up on its neck, or down
    const float size = 1 - 0.15f * formant;
    const float lensOut = 0.32f * nasal;
    const float antennaLength = 0.7f + 0.9f * synth;
    const float spin = ring * (float) (twoPi * std::fmod (time * juce::jlimit (0.05, 1.2, ringHz / 150.0), 1.0));
    const float look = 0.35f * (float) std::sin (0.37 * time) + spin;
    const float sway = 0.03f * (float) std::sin (0.9 * time);
    const float yaw = 0.32f + 0.12f * (float) std::sin (0.21 * time);
    const float tilt = 0.13f;
    const float bob = 0.02f * (float) std::sin (1.3 * time);
    const float level = juce::jlimit (0.0f, 1.0f, mouth);

    const V headCentre = pivotOf (part::Head);
    const V neckBase = pivotOf (part::Neck) - V { 0, 0.15f, 0 };
    const auto isHead = [] (int which) { return which == part::Head || which == part::Lens || which == part::Antenna || which == part::Bulb; };

    // a point of a part, moved as that part moves, then with the robot, then turned to the camera
    const auto move = [&] (V p, int which, int index) {
        if (which == part::Lens)
        {
            const V root = pivotOf (part::Lens), axis = axisOf (part::Lens);
            if ((p - root).dot (axis) > 0.05f)
                p = p + axis * lensOut;
        }
        else if (which == part::Antenna || which == part::Bulb)
        {
            const V root = pivotOf (part::Antenna), axis = axisOf (part::Antenna);
            const float along = (p - root).dot (axis);
            if (which == part::Bulb || along > 0.08f)
                p = p + axis * (along * (antennaLength - 1));
        }
        else if (which == part::Neck)
        {
            if (p.y > neckBase.y + 0.01f)
                p.y += lift + 0.12f;     // the neck shows a little even at rest
        }
        else if (which == part::Body && index >= 0 && grit > 0.001f)
        {
            // grit dents the side of the can
            const float r = std::hypot (p.x, p.z);
            if (r > 0.9f && r < 1.08f && p.y > -0.86f && p.y < 0.5f)
            {
                const float k = 1 - 0.07f * grit * (0.5f + 0.5f * noiseOf (index));
                p.x *= k;
                p.z *= k;
            }
        }
        if (isHead (which))
        {
            p.y += lift + 0.12f;
            p = yawAbout (p, headCentre, look);
        }
        const V feet = pivotOf (part::Body);
        p = feet + (p - feet) * size;
        // the robot rocks a little on its feet
        const float cs = std::cos (sway), ss = std::sin (sway);
        p = { p.x * cs - (p.y - feet.y) * ss, feet.y + p.x * ss + (p.y - feet.y) * cs, p.z };
        p.y += bob;
        const float cy = std::cos (yaw), sy = std::sin (yaw), cx = std::cos (tilt), sx = std::sin (tilt);
        p = { p.x * cy + p.z * sy, p.y, -p.x * sy + p.z * cy };
        p = { p.x, p.y * cx - p.z * sx, p.y * sx + p.z * cx };
        return p;
    };

    // the feet stand near the bottom of the area; the head and the antenna have room above to rise
    const float k = area.getHeight() / 5.4f;
    const auto centre = area.getCentre().translated (0, 0.88f * k);
    const auto project = [&] (V p) {
        const float f = cameraDistance / (cameraDistance - p.z);
        return juce::Point<float> (centre.x + p.x * k * f, centre.y - p.y * k * f);
    };

    // the palette: tin warms and darkens for a low formant; the slats are a level meter
    const float blinkLight = 0.55f + 0.45f * (float) std::sin (twoPi * 2.2 * time);
    const juce::Colour tin = formant >= 0 ? juce::Colour (0xffa29e95).interpolatedWith (juce::Colour (0xffb8bcbc), formant)
                                          : juce::Colour (0xffa29e95).interpolatedWith (juce::Colour (0xff7e7466), -formant);
    juce::Colour palette[material::count];
    palette[material::Tin] = tin;
    palette[material::TinDark] = tin.darker (0.45f);
    palette[material::Graphite] = juce::Colour (0xff2a2b2e);
    palette[material::Brass] = juce::Colour (0xffb89052);
    palette[material::Glass] = juce::Colour (0xff101418).interpolatedWith (hot.darker (0.4f), grit);
    palette[material::Grille] = juce::Colour (0xff17181a);
    palette[material::Light] = accent;
    const juce::Colour slatOn[] = { accent, accent, accent, juce::Colour (0xffe9b949), hot };
    for (int i = 0; i < 5; ++i)
    {
        const float on = juce::jlimit (0.0f, 1.0f, (level - (float) i / 5) * 5);
        palette[material::Slat0 + i] = juce::Colour (0xff303235).interpolatedWith (slatOn[i], on);
    }
    // what lights itself: lit slats, the lights; the glint of the lens burns with grit
    const auto lightOf = [&] (int m, int which) -> std::optional<juce::Colour> {
        if (m == material::Light)
        {
            if (which == part::Lens)
                return juce::Colour (0xffe8ecef).interpolatedWith (hot, grit);
            if (which == part::Bulb)
                return synth > 0.001f ? accent.interpolatedWith (juce::Colours::white, 0.35f * blinkLight) : juce::Colour (0xff3d4a2c);
            return accent.withMultipliedBrightness (0.55f + 0.45f * std::max (synth * blinkLight, 0.4f));
        }
        if (m >= material::Slat0 && m <= material::Slat4 && level > (float) (m - material::Slat0) / 5)
            return palette[m];
        return std::nullopt;
    };

    const int numVertices = (int) (sizeof (vertices) / sizeof (vertices[0]));
    world.resize ((size_t) numVertices * 3);
    for (int i = 0; i < numVertices; ++i)
    {
        const auto& v = vertices[i];
        const V p = move ({ v.x, v.y, v.z }, v.part, i);
        world[(size_t) i * 3] = p.x;
        world[(size_t) i * 3 + 1] = p.y;
        world[(size_t) i * 3 + 2] = p.z;
    }
    const auto at = [&] (int i) { return V { world[(size_t) i * 3], world[(size_t) i * 3 + 1], world[(size_t) i * 3 + 2] }; };

    const V light = V { -0.5f, 0.7f, 0.55f }.normalised();
    const V half = (light + V { 0, 0, 1 }).normalised();     // between the light and the eye: the shine
    const V camera { 0, 0, cameraDistance };
    visible.clear();
    for (const auto& t : triangles)
    {
        const int which = vertices[t.a].part;
        const V a = at (t.a), b = at (t.b), c = at (t.c);
        V n = (b - a).cross (c - a).normalised();
        const V mid = (a + b + c) * (1.0f / 3);
        if (n.dot (camera - mid) <= 0)
        {
            if (t.material != material::Brass)  // the eye's ring is thin: both sides
                continue;
            n = n * -1;
        }
        juce::Colour colour;
        if (auto lit = lightOf (t.material, which))
        {
            colour = *lit;
        }
        else
        {
            const float diffuse = std::max (0.0f, n.dot (light));
            const float rim = std::pow (1 - std::max (0.0f, n.z), 3.0f);
            const bool metal = t.material == material::Tin || t.material == material::Brass;
            const float shine = metal ? std::pow (std::max (0.0f, half.dot (n)), 24.0f) : 0.0f;
            colour = palette[t.material].withMultipliedBrightness (0.35f + 0.75f * diffuse)
                         .interpolatedWith (accent, 0.18f * rim)
                         .interpolatedWith (juce::Colours::white, 0.35f * shine);
        }
        // small parts sit on bigger faces; by their middle alone they could sink into them, so they come forward
        float bias = 0;
        if (t.material == material::Grille || t.material == material::Brass)
            bias = 0.12f;
        if (t.material >= material::Slat0 || t.material == material::Light || t.material == material::Glass)
            bias = 0.25f;
        if (which == part::Lens)
            bias = std::max (bias, 0.2f);
        visible.push_back ({ mid.z + bias, project (a), project (b), project (c), colour });
    }
    std::sort (visible.begin(), visible.end(), [] (const Face& x, const Face& y) { return x.depth < y.depth; });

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

    // glows over: the antenna's light with the synth, the lens with grit
    const auto glow = [&] (V p, int which, juce::Colour colour, float radius) {
        const auto c = project (move (p, which, -1));
        g.setGradientFill (juce::ColourGradient (colour, c.x, c.y, colour.withAlpha (0.0f), c.x + radius * k, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (2 * radius * k, 2 * radius * k).withCentre (c));
    };
    const V bulbAt = pivotOf (part::Antenna) + axisOf (part::Antenna) * 0.82f;
    const V lensAt = pivotOf (part::Lens) + axisOf (part::Lens) * 0.12f;
    if (synth > 0.001f)
        glow (bulbAt, part::Bulb, accent.withAlpha (0.45f * blinkLight * synth), 0.35f);
    if (grit > 0.001f)
        glow (lensAt, part::Lens, hot.withAlpha (0.5f * grit), 0.4f);

    Parts parts;
    parts.pitch = project (move (headCentre + V { 0.98f, 0.03f, 0.0f }, part::Head, -1));
    parts.formant = project (move ({ -1.0f, -0.2f, 0.0f }, part::Body, -1));
    parts.nose = project (move (lensAt, part::Lens, -1));
    parts.grit = project (move ({ 0.62f, -0.45f, 0.78f }, part::Body, -1));
    parts.synth = project (move (bulbAt, part::Bulb, -1));
    parts.ring = project (move (headCentre + V { -0.55f, 0.75f, 0.2f }, part::Head, -1));
    return parts;
}
