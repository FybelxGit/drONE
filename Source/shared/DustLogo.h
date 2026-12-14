#pragma once
// The drONE logo dissolving into dust from left to right: the right end of the word breaks up into
// grains that drift away. amount 0 = solid logo, 1 = strongly dissolved. Used in the top bar (fixed
// amount) and in the Lite editors (follows the drONE knob, the grains drift over time).
#include <juce_gui_basics/juce_gui_basics.h>
#include "DroneLookAndFeel.h"

namespace drone
{
class DustLogo
{
public:
    DustLogo (float height, bool fx, juce::Colour ink, float scale = 2.0f) : h (height), isFx (fx), colour (ink), sc (scale) { build(); }

    float getWidth() const { return width; }

    void draw (juce::Graphics& g, juce::Point<float> topLeft, float amount, double time) const
    {
        amount = juce::jlimit (0.0f, 1.0f, amount);
        juce::Image img = base.createCopy();
        const float front = 1.0f - (0.25f + 0.6f * amount);            // where the dissolving starts (fraction of the width)
        const float grow = std::min (1.0f, amount * 4.0f);             // amount 0 = the complete logo
        juce::Graphics::ScopedSaveState ss (g);
        {
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
            for (auto& p : grains)
            {
                const float k = (p.u - front) / (1.0f - front);
                if (k <= 0.0f || p.r1 > std::pow (k, 1.1f) * (0.4f + 0.7f * amount) * grow) continue;
                for (int dy = 0; dy < 2; ++dy) for (int dx = 0; dx < 2; ++dx)
                {
                    const int x = p.x + dx, y = p.y + dy;
                    if (x < bd.width && y < bd.height) bd.setPixelColour (x, y, juce::Colours::transparentBlack);
                }
            }
        }
        g.drawImage (img, juce::Rectangle<float> (topLeft.x, topLeft.y, width, h));
        // the grains that left the letters, drifting right and slightly up, fading out
        for (auto& p : grains)
        {
            const float k = (p.u - front) / (1.0f - front);
            if (k <= 0.0f || p.r1 > std::pow (k, 1.1f) * (0.4f + 0.7f * amount) * grow) continue;
            const float drift = (float) std::fmod (time * (0.05 + 0.08 * p.r2) + p.r3, 1.0);    // 0..1, loops
            const float travel = (8.0f + 70.0f * k * k + 40.0f * p.r2) * (0.35f + 0.65f * amount) * (0.4f + 0.6f * drift) * (h / 30.0f);
            const float px = topLeft.x + (float) p.x / sc + travel;
            const float py = topLeft.y + (float) p.y / sc - travel * (0.12f + 0.25f * (p.r3 - 0.5f)) + std::sin ((float) time * 1.3f + p.r2 * 9.0f) * 0.8f;
            const float a = juce::jlimit (0.0f, 1.0f, (1.0f - 0.85f * drift) * (1.0f - 0.5f * k));
            const float s = juce::jmax (0.5f, (1.3f - 0.8f * drift) * (h / 30.0f) * (0.6f + 0.6f * p.r1));
            g.setColour (colour.withAlpha (a));
            g.fillRect (px, py, s, s);
        }
    }

private:
    void build()
    {
        auto f1 = DroneLookAndFeel::font (h * 0.85f, false), f2 = DroneLookAndFeel::font (h * 0.85f, true);
        const float d = h * 0.6f;
        float w = juce::GlyphArrangement::getStringWidth (f1, "dr") + 2.0f + d + 3.0f + juce::GlyphArrangement::getStringWidth (f2, "NE") + 8.0f;
        if (isFx) w += h * 1.05f + 4.0f;
        width = w;
        base = juce::Image (juce::Image::ARGB, juce::roundToInt (w * sc), juce::roundToInt (h * sc), true);
        {
            juce::Graphics g (base);
            g.addTransform (juce::AffineTransform::scale (sc));
            float x = 0.0f;
            g.setColour (colour); g.setFont (f1);
            g.drawText ("dr", juce::Rectangle<float> (x, 0, h * 1.2f, h), juce::Justification::centredLeft);
            x += juce::GlyphArrangement::getStringWidth (f1, "dr") + 2.0f;
            const auto ring = juce::Rectangle<float> (d, d).withCentre ({ x + d * 0.5f, h * 0.55f });
            g.drawEllipse (ring, juce::jmax (1.6f, h * 0.08f));
            g.fillEllipse (juce::Rectangle<float> (d * 0.2f, d * 0.2f).withCentre (ring.getCentre()));
            x += d + 3.0f;
            g.setFont (f2);
            g.drawText ("NE", juce::Rectangle<float> (x, 0, h * 2, h), juce::Justification::centredLeft);
            x += juce::GlyphArrangement::getStringWidth (f2, "NE") + 8.0f;
            if (isFx)
            {
                const auto box = juce::Rectangle<float> (x, h * 0.2f, h * 1.05f, h * 0.6f);
                g.drawRect (box, juce::jmax (1.0f, h * 0.05f));
                g.setFont (DroneLookAndFeel::font (h * 0.42f, true));
                g.drawText ("FX", box, juce::Justification::centred);
            }
        }
        // grains: every second pixel of the lettering, with a few random numbers each
        juce::Random r (1234);
        const juce::Image::BitmapData bd (base, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < bd.height; y += 2)
            for (int x = 0; x < bd.width; x += 2)
                if (bd.getPixelColour (x, y).getAlpha() > 110)
                    grains.push_back ({ x, y, (float) x / (float) bd.width, r.nextFloat(), r.nextFloat(), r.nextFloat() });
    }

    struct Grain { int x, y; float u, r1, r2, r3; };
    float h, width = 0; bool isFx; juce::Colour colour; float sc;
    juce::Image base;
    std::vector<Grain> grains;
};
} // namespace drone
