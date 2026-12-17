#pragma once
// Small hardware keys that carry a printed symbol instead of a word:
//   Stop     square: cuts every sound and tail at once
//   Library  three book spines and a leaning one: opens the full preset library
//   Dice     a die; rolls (tumbles, shows changing faces) when clicked
//   Fold     chevron up under a bar: fold this module away
//   Lock     padlock, closed and red while the button is on (the window keeps its settings when the dice rolls)
//   Copy     two sheets: copy / paste the window's settings
#include <juce_gui_basics/juce_gui_basics.h>
#include "DroneLookAndFeel.h"
#include <array>
#include <cmath>

namespace drone
{
class IconButton : public juce::Button, private juce::Timer
{
public:
    enum class Kind { Stop, Library, Dice, Fold, Lock, Copy, Undo, Redo, Save };

    IconButton (Kind k, const juce::String& name, const juce::String& tip) : juce::Button (name), kind (k)
    {
        getProperties().set ("style", "small");
        setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    /** symbol colour; default: the key's print colour */
    void setInk (juce::Colour c) { ink = c; hasInk = true; repaint(); }

    /** start the dice animation (Dice only) */
    void roll()
    {
        rollStart = juce::Time::getMillisecondCounterHiRes();
        rolling = true;
        startTimerHz (60);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto& lf = getLookAndFeel();
        lf.drawButtonBackground (g, *this, findColour (juce::TextButton::buttonColourId), over, down);
        const auto* dl = dynamic_cast<DroneLookAndFeel*> (&lf);
        juce::Colour key = dl ? dl->pal.keyInk : juce::Colour (0xff38362f);
        if (dl != nullptr && dl->series())
        {   // Ink / Mythic: printed on the ground the key sits on (inverted when the key is lit)
            key = dl->inkFor (*this);
            if (getToggleState() && getClickingTogglesState() && dl->pal.series == 1)
                key = key.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff141614) : juce::Colour (0xfff4f3ef);
        }
        const juce::Colour col = hasInk ? ink : key;
        // the cap face (as drawn by the "small" style: 3 px front wall at the bottom, face shifts when pressed)
        auto face = getLocalBounds().toFloat().withTrimmedBottom (3.0f).translated (0, down ? 1.5f : 0.0f);
        const auto c = face.getCentre();
        const float s = std::min (face.getWidth(), face.getHeight());
        g.setColour (col);
        switch (kind)
        {
            case Kind::Stop:
            {
                const float a = s * 0.46f;
                g.fillRoundedRectangle (juce::Rectangle<float> (a, a).withCentre (c), a * 0.14f);
                break;
            }
            case Kind::Library:
            {
                const float h = s * 0.56f, w = s * 0.11f, gap = s * 0.07f, x0 = c.x - (3 * w + 2 * gap + h * 0.42f) * 0.5f, y0 = c.y - h * 0.5f;
                for (int i = 0; i < 3; ++i) g.fillRect (x0 + (float) i * (w + gap), y0, w, h);
                juce::Path lean;   // a fourth book leaning against them
                lean.addRectangle (0, 0, w, h);
                g.fillPath (lean, juce::AffineTransform::rotation (-0.42f).translated (x0 + 3 * (w + gap) + h * 0.06f, y0 + h * 0.06f));
                break;
            }
            case Kind::Fold:
            {
                const float w = s * 0.62f;
                g.fillRect (juce::Rectangle<float> (w, juce::jmax (1.5f, s * 0.11f)).withCentre ({ c.x, c.y - s * 0.24f }));
                juce::Path chev;
                chev.startNewSubPath (c.x - w * 0.42f, c.y + s * 0.26f);
                chev.lineTo (c.x, c.y - s * 0.06f);
                chev.lineTo (c.x + w * 0.42f, c.y + s * 0.26f);
                g.strokePath (chev, juce::PathStrokeType (juce::jmax (1.6f, s * 0.13f), juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
                break;
            }
            case Kind::Lock:
            {   // small padlock, fits the key with room to spare (open: shackle lifted, but still inside the face)
                const bool on = getToggleState();
                if (on) g.setColour (juce::Colour (0xffc22a18));
                const float k = s * 0.62f;
                const float bw = k * 0.62f, bh = k * 0.46f;
                const auto body = juce::Rectangle<float> (bw, bh).withCentre ({ c.x, c.y + k * 0.24f });
                g.fillRoundedRectangle (body, k * 0.06f);
                const float r = bw * 0.30f, lift = on ? 0.0f : k * 0.10f;
                const float topC = body.getY() - k * 0.30f - lift;   // centre of the shackle arc
                juce::Path shackle;
                shackle.startNewSubPath (c.x - r, body.getY());
                shackle.lineTo (c.x - r, topC);
                shackle.addCentredArc (c.x, topC, r, r, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi);
                shackle.lineTo (c.x + r, on ? body.getY() : body.getY() - k * 0.16f);
                g.strokePath (shackle, juce::PathStrokeType (juce::jmax (1.2f, k * 0.11f)));
                break;
            }
            case Kind::Copy:
            {
                const float w = s * 0.30f, h = s * 0.38f, o = s * 0.10f;
                const auto back = juce::Rectangle<float> (w, h).withCentre ({ c.x - o * 0.5f, c.y - o * 0.5f });
                g.drawRect (back, juce::jmax (1.0f, s * 0.06f));
                g.fillRect (back.translated (o, o));
                break;
            }
            case Kind::Dice:
                drawDie (g, c, s * 0.66f, col);
                break;
            case Kind::Undo:
            case Kind::Redo:
            {   // a curved arrow turning back (undo) or forward (redo)
                const float r = s * 0.24f, sx = kind == Kind::Undo ? 1.0f : -1.0f;
                const float a0 = -juce::MathConstants<float>::halfPi * 0.6f, a1 = juce::MathConstants<float>::pi * 1.15f;
                juce::Path arc;
                arc.addCentredArc (c.x, c.y + s * 0.03f, r, r, 0.0f, sx > 0 ? a0 : -a0, sx > 0 ? a1 : -a1, true);
                g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.4f, s * 0.075f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                // arrow head at the start of the arc, pointing back
                const float ax = c.x + std::sin (sx > 0 ? a0 : -a0) * r, ay = c.y + s * 0.03f - std::cos (sx > 0 ? a0 : -a0) * r;
                const float hs = s * 0.13f;
                juce::Path head;
                head.addTriangle (ax - sx * hs * 1.3f, ay, ax + sx * hs * 0.4f, ay - hs * 1.1f, ax + sx * hs * 0.4f, ay + hs * 1.1f);
                g.fillPath (head);
                break;
            }
            case Kind::Save:
            {   // arrow down into a tray
                const float w = s * 0.44f, lw = juce::jmax (1.4f, s * 0.075f);
                g.drawLine (c.x, c.y - s * 0.26f, c.x, c.y + s * 0.06f, lw);
                juce::Path head;
                head.addTriangle (c.x - s * 0.14f, c.y + s * 0.0f, c.x + s * 0.14f, c.y + s * 0.0f, c.x, c.y + s * 0.15f);
                g.fillPath (head);
                juce::Path tray;
                tray.startNewSubPath (c.x - w * 0.5f, c.y + s * 0.10f);
                tray.lineTo (c.x - w * 0.5f, c.y + s * 0.24f);
                tray.lineTo (c.x + w * 0.5f, c.y + s * 0.24f);
                tray.lineTo (c.x + w * 0.5f, c.y + s * 0.10f);
                g.strokePath (tray, juce::PathStrokeType (lw, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
                break;
            }
        }
    }

    /** a die seen from above: `face` pips, turned by `angle`, scaled by `zoom` */
    static void drawDieFace (juce::Graphics& g, juce::Point<float> c, float size, int face, float angle, juce::Colour ink, juce::Colour body)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::rotation (angle, c.x, c.y));
        const auto r = juce::Rectangle<float> (size, size).withCentre (c);
        g.setColour (body); g.fillRoundedRectangle (r, size * 0.2f);
        g.setColour (ink); g.drawRoundedRectangle (r, size * 0.2f, juce::jmax (1.0f, size * 0.08f));
        static const int pips[7][6][2] = {
            {}, { { 1, 1 } }, { { 0, 0 }, { 2, 2 } }, { { 0, 0 }, { 1, 1 }, { 2, 2 } },
            { { 0, 0 }, { 2, 0 }, { 0, 2 }, { 2, 2 } }, { { 0, 0 }, { 2, 0 }, { 1, 1 }, { 0, 2 }, { 2, 2 } },
            { { 0, 0 }, { 2, 0 }, { 0, 1 }, { 2, 1 }, { 0, 2 }, { 2, 2 } } };
        const float step = size * 0.27f, d = juce::jmax (1.6f, size * 0.17f);
        for (int i = 0; i < face; ++i)
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ c.x + (float) (pips[face][i][0] - 1) * step,
                                                                         c.y + (float) (pips[face][i][1] - 1) * step }));
    }

private:
    void drawDie (juce::Graphics& g, juce::Point<float> c, float size, juce::Colour col) const
    {
        const auto* dl = dynamic_cast<const DroneLookAndFeel*> (&getLookAndFeel());
        juce::Colour body = dl ? dl->pal.keyCap.brighter (0.25f) : juce::Colours::white;
        if (dl != nullptr && dl->series())
            body = dl->onDark (*this) ? juce::Colour (dl->pal.series == 2 ? 0xff26302b : 0xff1b1d1b) : juce::Colour (0xfff4f3ef);
        float angle = 0.0f, zoom = 1.0f, lift = 0.0f;
        int f = face;
        if (rolling)
        {
            const float t = (float) ((juce::Time::getMillisecondCounterHiRes() - rollStart) / rollMs);   // 0..1
            const float e = 1.0f - std::pow (1.0f - juce::jlimit (0.0f, 1.0f, t), 3.0f);              // ease out
            angle = (1.0f - e) * 3.0f * juce::MathConstants<float>::twoPi * 0.5f;                      // 1.5 turns, slowing down
            lift = std::abs (std::sin (e * juce::MathConstants<float>::pi * 3.0f)) * (1.0f - e) * size * 0.35f;   // bounces
            zoom = 1.0f + 0.25f * (1.0f - e);
            f = rollFaces[(size_t) juce::jlimit (0, 7, (int) (t * 8.0f))];
        }
        drawDieFace (g, c.translated (0, -lift), size * zoom, f, angle, col, body);
    }

    void timerCallback() override
    {
        if (juce::Time::getMillisecondCounterHiRes() - rollStart >= rollMs)
        {
            rolling = false; stopTimer();
            face = rollFaces[7];
            // the faces for the next roll
            for (auto& v : rollFaces) v = 1 + rnd.nextInt (6);
        }
        repaint();
    }

    Kind kind;
    juce::Colour ink; bool hasInk = false;
    bool rolling = false;
    double rollStart = 0.0;
    static constexpr double rollMs = 650.0;
    juce::Random rnd;
    int face = 5;
    std::array<int, 8> rollFaces { 3, 6, 2, 4, 1, 5, 2, 6 };
};
} // namespace drone
