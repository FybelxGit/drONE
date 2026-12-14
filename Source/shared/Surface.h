#pragma once
// Procedural, lit surface textures. Each material is a height field (fBm value noise) shaded by one
// studio light from the top-left, plus low-frequency colour variation (mottling), fine grain and
// edge wear. This is what gives the panel real unevenness instead of flat vector fills.
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include "DroneLookAndFeel.h"

namespace drone::surf
{
inline float hash (int x, int y, uint32_t seed) noexcept
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float) ((h ^ (h >> 16)) & 0xffffff) / 16777215.0f;
}

inline float noise (float x, float y, uint32_t seed) noexcept
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = x - (float) xi, fy = y - (float) yi;
    const float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    const float a = hash (xi, yi, seed), b = hash (xi + 1, yi, seed), c = hash (xi, yi + 1, seed), d = hash (xi + 1, yi + 1, seed);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}

inline float fbm (float x, float y, int oct, uint32_t seed) noexcept
{
    float s = 0, amp = 0.5f, norm = 0;
    for (int i = 0; i < oct; ++i) { s += amp * noise (x, y, seed + (uint32_t) i * 101u); norm += amp; x *= 2.03f; y *= 2.03f; amp *= 0.5f; }
    return s / norm;
}

enum class Kind { Crinkle, Brushed, Wood, Plastic, Chassis, Felt };

struct Spec
{
    Kind kind = Kind::Crinkle;
    juce::Colour base, alt;          // alt = mottling / grain colour
    float bumpFreq = 0.3f, bumpAmp = 1.0f;
    float mottleFreq = 0.01f, mottleAmt = 0.15f;
    float spec = 0.1f, grain = 0.03f;
    float edgeWear = 0.0f;           // width of chipped / worn edges in px
    juce::Colour wearCol { 0xff6c6b66 };
    uint32_t seed = 1;
};

/** Renders a lit material patch of w×h design px at the given pixel scale. */
inline juce::Image make (int w, int h, float scale, const Spec& s)
{
    const int W = juce::jmax (1, juce::roundToInt ((float) w * scale)), H = juce::jmax (1, juce::roundToInt ((float) h * scale));
    juce::Image img (juce::Image::RGB, W, H, false);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    const float Lx = -0.45f, Ly = -0.62f, Lz = 0.64f;     // light from top-left, above
    const float inv = 1.0f / scale;

    auto height = [&] (float x, float y) -> float
    {
        switch (s.kind)
        {
            case Kind::Crinkle: return fbm (x * s.bumpFreq, y * s.bumpFreq, 3, s.seed);
            case Kind::Brushed: return fbm (x * s.bumpFreq * 0.02f, y * s.bumpFreq * 3.0f, 3, s.seed) * 0.7f + noise (x * 0.9f, y * 2.5f, s.seed + 7) * 0.3f;
            case Kind::Wood:    return fbm (x * s.bumpFreq * 0.6f, y * s.bumpFreq * 0.03f, 4, s.seed);
            case Kind::Plastic: return fbm (x * s.bumpFreq, y * s.bumpFreq, 2, s.seed);
            case Kind::Chassis: return fbm (x * s.bumpFreq, y * s.bumpFreq, 2, s.seed) + (hash ((int) (x * 0.7f), (int) (y * 0.7f), s.seed + 3) > 0.985f ? -0.6f : 0.0f);
            case Kind::Felt:    return fbm (x * s.bumpFreq, y * s.bumpFreq, 4, s.seed);
        }
        return 0.0f;
    };

    for (int py = 0; py < H; ++py)
        for (int px = 0; px < W; ++px)
        {
            const float x = (float) px * inv, y = (float) py * inv, e = 0.7f;
            const float hx = (height (x + e, y) - height (x - e, y)) * s.bumpAmp;
            const float hy = (height (x, y + e) - height (x, y - e)) * s.bumpAmp;
            float nx = -hx, ny = -hy, nz = 0.25f;
            const float nl = 1.0f / std::sqrt (nx * nx + ny * ny + nz * nz);
            nx *= nl; ny *= nl; nz *= nl;
            const float diff = juce::jlimit (0.0f, 1.0f, nx * Lx + ny * Ly + nz * Lz);
            // reflection towards the viewer (0,0,1)
            const float rz = 2.0f * diff * nz - Lz;
            const float spec = std::pow (juce::jmax (0.0f, rz), 18.0f) * s.spec;

            float m = fbm (x * s.mottleFreq, y * s.mottleFreq, 3, s.seed + 50);
            juce::Colour c = s.base.interpolatedWith (s.alt, juce::jlimit (0.0f, 1.0f, (m - 0.35f) * 2.0f * s.mottleAmt * 3.0f));
            if (s.kind == Kind::Wood)
            {   // growth rings: bands along the grain with figure
                const float t = fbm (x * 0.012f, y * 0.0018f, 3, s.seed + 9) * 14.0f + x * 0.05f;
                const float band = 0.5f + 0.5f * std::sin (t * 6.2831f);
                c = s.base.interpolatedWith (s.alt, std::pow (band, 3.0f) * 0.8f + m * 0.2f);
            }
            float shade = 1.0f + 0.95f * (diff - Lz);   // flat surface = unchanged colour, bumps lit / shadowed
            // edge wear: chipped paint / polished corners, irregular via noise
            if (s.edgeWear > 0.0f)
            {
                const float d = juce::jmin (juce::jmin (x, (float) w - x), juce::jmin (y, (float) h - y));
                const float lim = s.edgeWear * (0.3f + 1.4f * fbm (x * 0.15f, y * 0.15f, 3, s.seed + 77));
                if (d < lim) c = c.interpolatedWith (s.wearCol, juce::jlimit (0.0f, 1.0f, (lim - d) / juce::jmax (0.5f, lim) * 1.6f));
            }
            const float gr = (hash (px, py, s.seed + 999) - 0.5f) * s.grain;
            auto ch = [&] (float v) { return (juce::uint8) juce::jlimit (0, 255, (int) std::lround ((v * shade + spec + gr) * 255.0f)); };
            bd.setPixelColour (px, py, juce::Colour (ch (c.getFloatRed()), ch (c.getFloatGreen()), ch (c.getFloatBlue())));
        }
    return img;
}

/** Draws a material patch into the design-space rectangle r. */
inline void fill (juce::Graphics& g, juce::Rectangle<float> r, float scale, Spec s)
{
    auto img = make ((int) std::ceil (r.getWidth()), (int) std::ceil (r.getHeight()), scale, s);
    g.drawImage (img, r.withSize (std::ceil (r.getWidth()), std::ceil (r.getHeight())));
}

// ---- material presets (deliberately subtle: the look comes from light, not from noise) ----
inline Spec crinkle (uint32_t seed, float wear = 1.2f)      // satin black powder coat on steel
{
    Spec s; s.kind = Kind::Crinkle; s.base = juce::Colour (0xff1c1b1a); s.alt = juce::Colour (0xff22201e);
    s.bumpFreq = 0.9f; s.bumpAmp = 0.30f; s.mottleFreq = 0.006f; s.mottleAmt = 0.12f; s.spec = 0.02f; s.grain = 0.012f;
    s.edgeWear = wear; s.wearCol = juce::Colour (0xff4a4844); s.seed = seed;
    s.base = juce::Colour (currentSkin().crinkle); s.alt = juce::Colour (currentSkin().crinkleAlt);
    if (s.base.getPerceivedBrightness() > 0.35f)
    {   // light panels (Ivory, Arctic): smooth matt paint instead of a coarse crinkle
        s.bumpAmp *= 0.12f; s.mottleAmt *= 0.3f; s.grain *= 0.25f; s.edgeWear = 0.0f; s.bumpFreq *= 0.6f;
    }
    return s;
}
inline Spec brushed (uint32_t seed)
{
    Spec s; s.kind = Kind::Brushed; s.base = juce::Colour (0xffbfbdb6); s.alt = juce::Colour (0xffb0ada4);
    s.bumpFreq = 1.0f; s.bumpAmp = 0.07f; s.mottleFreq = 0.01f; s.mottleAmt = 0.06f; s.spec = 0.04f; s.grain = 0.012f;
    s.edgeWear = 0.0f; s.seed = seed;
    s.base = juce::Colour (currentSkin().brushed); s.alt = juce::Colour (currentSkin().brushedAlt);
    return s;
}
inline Spec wood (uint32_t seed)
{
    Spec s; s.kind = Kind::Wood; s.base = juce::Colour (0xff86502a); s.alt = juce::Colour (0xff4a2610);
    s.bumpFreq = 0.6f; s.bumpAmp = 0.25f; s.mottleFreq = 0.02f; s.mottleAmt = 0.2f; s.spec = 0.0f; s.grain = 0.015f;
    s.edgeWear = 0.0f; s.seed = seed;
    s.base = juce::Colour (currentSkin().wood); s.alt = juce::Colour (currentSkin().woodAlt);
    return s;
}
inline Spec plastic (uint32_t seed)
{
    Spec s; s.kind = Kind::Plastic; s.base = juce::Colour (0xffdcd6c5); s.alt = juce::Colour (0xffcdbf9d);
    s.bumpFreq = 0.8f; s.bumpAmp = 0.008f; s.mottleFreq = 0.004f; s.mottleAmt = 0.05f; s.spec = 0.0f; s.grain = 0.003f;   // smooth matt casing
    s.edgeWear = 0.0f; s.seed = seed;
    s.base = juce::Colour (currentSkin().scope); s.alt = juce::Colour (currentSkin().scopeAlt);
    return s;
}
inline Spec chassis (uint32_t seed)
{
    Spec s; s.kind = Kind::Chassis; s.base = juce::Colour (currentSkin().chassis); s.alt = juce::Colour (0xff161514);
    s.bumpFreq = 0.4f; s.bumpAmp = 0.2f; s.mottleFreq = 0.01f; s.mottleAmt = 0.15f; s.spec = 0.0f; s.grain = 0.012f; s.seed = seed; return s;
}
inline Spec felt (uint32_t seed)
{
    Spec s; s.kind = Kind::Felt; s.base = juce::Colour (0xff4a0d09); s.alt = juce::Colour (0xff2a0705);
    s.bumpFreq = 1.4f; s.bumpAmp = 1.0f; s.mottleFreq = 0.05f; s.mottleAmt = 0.3f; s.spec = 0.0f; s.grain = 0.04f; s.seed = seed; return s;
}
} // namespace drone::surf
