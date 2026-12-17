#include "SeriesArt.h"

namespace drone
{
//==============================================================================
// sound DNA
static float norm01 (juce::AudioProcessorValueTreeState& s, const char* id, float def)
{
    if (auto* p = s.getParameter (id)) return juce::jlimit (0.0f, 1.0f, p->getValue());
    return def;
}

PrintDNA printDNA (juce::AudioProcessorValueTreeState& s, bool synth)
{
    PrintDNA d;
    d.bright  = norm01 (s, synth ? "cutoff" : "lpf", 0.5f);
    d.space   = norm01 (s, "mix", 0.5f);
    d.grain   = norm01 (s, "gSize", 0.5f);
    d.harmony = norm01 (s, "harmony", 0.3f);
    d.release = norm01 (s, synth ? "releaseEnv" : "decay", 0.5f);
    return d;
}

PrintDNA presetDNA (juce::AudioProcessorValueTreeState& s, bool synth, const std::vector<std::pair<const char*, float>>& values)
{
    auto get = [&] (const char* id, float def)
    {
        auto* p = s.getParameter (id);
        if (p == nullptr) return def;
        for (auto& kv : values) if (juce::String (kv.first) == id) return juce::jlimit (0.0f, 1.0f, p->convertTo0to1 (kv.second));
        return p->getDefaultValue();
    };
    PrintDNA d;
    d.bright = get (synth ? "cutoff" : "lpf", 0.5f); d.space = get ("mix", 0.5f); d.grain = get ("gSize", 0.5f);
    d.harmony = get ("harmony", 0.3f); d.release = get (synth ? "releaseEnv" : "decay", 0.5f);
    return d;
}

juce::uint32 printSeed (const juce::String& presetName)
{
    juce::uint32 h = 2166136261u;                       // FNV-1a: stable across platforms and runs
    for (auto c : presetName) { h ^= (juce::uint32) c; h *= 16777619u; }
    return h % 9973u + 3u;
}

juce::Colour categoryInk (const juce::String& cat, bool night)
{
    // families: blue-black (air), black (body), sepia (tape), green-black (texture), violet-black (voice), red-brown (struck)
    static const juce::StringArray blue { "Pad", "Atmos", "Space", "Cloud", "Freeze" }, sepia { "Lo-Fi", "Tape", "Echo" },
                                   green { "Texture", "Spectral", "Experimental" }, violet { "Vocal", "Cinematic", "Lead" },
                                   warm { "Keys", "Pluck", "Arp", "Drums", "Guitar" };
    if (blue.contains (cat))   return juce::Colour (night ? 0xffd9e3f2 : 0xff111a2c);
    if (sepia.contains (cat))  return juce::Colour (night ? 0xfff1e3cd : 0xff2e2015);
    if (green.contains (cat))  return juce::Colour (night ? 0xffd9eddc : 0xff122216);
    if (violet.contains (cat)) return juce::Colour (night ? 0xffe7ddf1 : 0xff1f1527);
    if (warm.contains (cat))   return juce::Colour (night ? 0xfff2ddd5 : 0xff2a1512);
    return juce::Colour (night ? 0xffeceae4 : 0xff121412);
}

//==============================================================================
// the print
namespace
{
inline juce::uint32 hash3 (juce::uint32 a, juce::uint32 b, juce::uint32 c)
{
    juce::uint32 h = a * 0x8da6b343u ^ b * 0xd8163841u ^ c * 0xcb1ab31fu;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}
inline float lattice (juce::uint32 seed, int x, int y) { return (float) (hash3 (seed, (juce::uint32) x, (juce::uint32) y) & 0xffffff) / 16777215.0f; }
inline float smooth (float t) { return t * t * (3.0f - 2.0f * t); }

/** fractal value noise like the design scripts: `scale` = size of the coarsest cell in pixels */
struct Noise
{
    juce::uint32 seed; float scale; int octaves;
    float at (float x, float y) const
    {
        float out = 0.0f, amp = 1.0f, tot = 0.0f, f = 1.0f / juce::jmax (2.0f, scale);
        for (int o = 0; o < octaves; ++o)
        {
            const float fx = x * f, fy = y * f;
            const int ix = (int) std::floor (fx), iy = (int) std::floor (fy);
            const float tx = smooth (fx - (float) ix), ty = smooth (fy - (float) iy);
            const juce::uint32 s = seed * 31u + (juce::uint32) o;
            const float a = lattice (s, ix, iy), b = lattice (s, ix + 1, iy), c = lattice (s, ix, iy + 1), d = lattice (s, ix + 1, iy + 1);
            out += amp * (a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty);
            tot += amp; amp *= 0.5f; f *= 2.0f;
        }
        return out / tot;
    }
};

struct Buf
{
    int w, h; std::vector<float> v;
    Buf (int W, int H, float fill = 0.0f) : w (W), h (H), v ((size_t) (W * H), fill) {}
    float& at (int x, int y) { return v[(size_t) (y * w + x)]; }
    float get (int x, int y) const { return v[(size_t) (juce::jlimit (0, h - 1, y) * w + juce::jlimit (0, w - 1, x))]; }
};

void boxPass (Buf& b, int r, bool horizontal)
{
    if (r < 1) return;
    std::vector<float> line ((size_t) juce::jmax (b.w, b.h));
    const int n = horizontal ? b.w : b.h, m = horizontal ? b.h : b.w;
    for (int j = 0; j < m; ++j)
    {
        for (int i = 0; i < n; ++i) line[(size_t) i] = horizontal ? b.get (i, j) : b.get (j, i);
        float acc = 0.0f;
        for (int k = -r; k <= r; ++k) acc += line[(size_t) juce::jlimit (0, n - 1, k)];
        for (int i = 0; i < n; ++i)
        {
            (horizontal ? b.at (i, j) : b.at (j, i)) = acc / (float) (2 * r + 1);
            acc += line[(size_t) juce::jlimit (0, n - 1, i + r + 1)] - line[(size_t) juce::jlimit (0, n - 1, i - r)];
        }
    }
}

void blur (Buf& b, float sigma)
{
    const int r = juce::roundToInt (juce::jmax (0.0f, sigma - 0.4f));
    if (r < 1) return;
    for (int k = 0; k < 3; ++k) { boxPass (b, r, true); boxPass (b, r, false); }
}

void disc (Buf& b, float cx, float cy, float rad)
{
    const int x0 = (int) std::floor (cx - rad - 1), x1 = (int) std::ceil (cx + rad + 1);
    const int y0 = (int) std::floor (cy - rad - 1), y1 = (int) std::ceil (cy + rad + 1);
    for (int y = juce::jmax (0, y0); y <= juce::jmin (b.h - 1, y1); ++y)
        for (int x = juce::jmax (0, x0); x <= juce::jmin (b.w - 1, x1); ++x)
        {
            const float d = std::hypot ((float) x - cx, (float) y - cy);
            const float a = juce::jlimit (0.0f, 1.0f, rad + 0.5f - d);
            if (a > 0.0f) b.at (x, y) = juce::jmax (b.at (x, y), a);
        }
}
} // namespace

juce::Image renderInkPrint (const PrintDNA& p, juce::uint32 seed, int w, int h, juce::Colour ink)
{
    w = juce::jmax (8, w); h = juce::jmax (8, h);
    const float b = p.bright, s = p.space, g = p.grain, hm = p.harmony, r = p.release;
    const int hw = w / 2 + 1;
    juce::Random rng ((juce::int64) seed * 1000003);
    const float sc = (0.10f + 0.30f * g) * (float) h;                 // big grain -> big masses
    const Noise n1 { seed, sc, 4 }, n2 { seed + 1, sc / 3.0f, 3 }, n3 { seed + 2, 0.012f * (float) h + 1.0f, 2 };
    Buf field (hw, h), env (hw, h), edge (hw, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < hw; ++x)
        {
            const float fx = (float) x, fy = (float) y;
            field.at (x, y) = 0.66f * n1.at (fx, fy) + 0.28f * n2.at (fx, fy) + (0.02f + 0.22f * b) * (n3.at (fx, fy) - 0.5f);
            const float xx = (float) x / (float) (hw - 1), yy = (float) y / (float) (h - 1);
            const float yc = 0.42f;
            const float ys = yy > yc ? (yy - yc) / (0.36f * (1.0f + 1.6f * r)) : (yy - yc) / 0.36f;   // release stretches it downward
            env.at (x, y) = std::exp (-(xx / 0.52f) * (xx / 0.52f) - ys * ys);
            edge.at (x, y) = juce::jlimit (0.0f, 1.0f, (std::sqrt ((xx / 0.92f) * (xx / 0.92f) + ((yy - 0.47f) / 0.47f) * ((yy - 0.47f) / 0.47f)) - 0.85f) * 6.0f);
        }
    if (b < 0.5f) blur (field, (0.5f - b) * 0.02f * (float) h + 0.1f);
    // threshold so that a set share of the area is ink
    std::vector<float> score (field.v.size());
    for (size_t i = 0; i < score.size(); ++i) score[i] = field.v[i] + 0.30f * env.v[i] - 0.6f * edge.v[i];
    const float cov = 0.20f + 0.06f * (1.0f - g);
    const size_t k = (size_t) ((1.0f - cov) * (float) (score.size() - 1));
    std::nth_element (score.begin(), score.begin() + (long) k, score.end());
    const float t0 = score[k];
    Buf inkB (hw, h);
    std::vector<float> thr (field.v.size());
    for (size_t i = 0; i < thr.size(); ++i)
    {
        thr[i] = t0 - 0.30f * env.v[i] + 0.6f * edge.v[i];
        inkB.v[i] = juce::jlimit (0.0f, 1.0f, (field.v[i] - thr[i]) * 60.0f);
    }
    if (hm > 0.05f)
    {   // harmony: echoed contours around the print
        const float kk = 14.0f + 34.0f * hm;
        Buf fs = field; blur (fs, 0.006f * (float) h + 0.5f);
        for (size_t i = 0; i < thr.size(); ++i)
        {
            const float d = fs.v[i] - thr[i];
            if (d < 0.0f && d > -0.05f - 0.16f * hm && std::abs (std::sin (d * kk * juce::MathConstants<float>::pi)) < 0.16f * hm + 0.04f)
                inkB.v[i] = juce::jmax (inkB.v[i], 0.95f);
        }
    }
    Buf m (hw, h);
    std::vector<int> solid;
    for (int i = 0; i < hw * h; ++i) if (inkB.v[(size_t) i] > 0.5f) solid.push_back (i);
    if (s > 0.05f && ! solid.empty())
    {   // space: spatter
        const int cnt = (int) (6.0f + 260.0f * s * s);
        for (int i = 0; i < cnt; ++i)
        {
            const int idx = solid[(size_t) rng.nextInt ((int) solid.size())];
            const float a = (rng.nextFloat() * 2.0f - 1.0f) * juce::MathConstants<float>::pi;
            const float d = (0.02f + rng.nextFloat() * (0.02f + 0.34f * s)) * (float) h;
            const float x = (float) (idx % hw) + std::cos (a) * d, y = (float) (idx / hw) + std::sin (a) * d * 0.8f;
            disc (m, x, y, juce::jmax (0.8f, (0.002f + rng.nextFloat() * (0.006f + 0.006f * s)) * (float) h));
        }
    }
    if (r > 0.3f)
    {   // release: tapered drips from the lower edges
        std::vector<int> low;
        for (int y = 0; y + 1 < h; ++y)
            for (int x = 0; x < hw; ++x)
                if (inkB.at (x, y) >= 0.5f && inkB.at (x, y + 1) < 0.5f) low.push_back (y * hw + x);
        if (! low.empty())
            for (int i = 0; i < (int) (2.0f + 30.0f * (r - 0.3f)); ++i)
            {
                const int idx = low[(size_t) rng.nextInt ((int) low.size())];
                const float x = (float) (idx % hw), y = (float) (idx / hw);
                const float L = (0.04f + rng.nextFloat() * (0.02f + 0.28f * (r - 0.3f))) * (float) h, wd = juce::jmax (1.0f, 0.009f * (float) h);
                for (int q = 0; q < (int) L; ++q)
                {
                    const float tt = (float) q / juce::jmax (1.0f, L);
                    disc (m, x + 1.5f * std::sin (tt * 3.0f + (float) i), y + (float) q, juce::jmax (0.7f, wd * (1.0f - 0.7f * tt)));
                }
            }
    }
    for (size_t i = 0; i < inkB.v.size(); ++i) inkB.v[i] = juce::jmax (inkB.v[i], m.v[i]);
    if (s > 0.4f)
    {   // wet bleed into the paper
        Buf bl = inkB; blur (bl, 0.01f * (float) h * s);
        for (size_t i = 0; i < inkB.v.size(); ++i) inkB.v[i] = juce::jmax (inkB.v[i], bl.v[i] * 0.45f * s);
    }
    // mirror around the axis
    juce::Image img (juce::Image::ARGB, w, h, true);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const int sx = std::abs (x - (hw - 1));
            bd.setPixelColour (x, y, ink.withAlpha (sx < hw ? juce::jlimit (0.0f, 1.0f, inkB.get (sx, y)) : 0.0f));
        }
    return img;
}

//==============================================================================
float drawInkLogo (juce::Graphics& g, juce::Point<float> tl, float h, juce::Colour ink, juce::Colour paper, bool fx)
{
    // the blot: a slightly irregular disc, the "eye" off centre towards the upper left
    const juce::Point<float> c (tl.x + h * 0.5f, tl.y + h * 0.5f);
    juce::Path blot;
    const int n = 40;
    for (int i = 0; i < n; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n;
        const float r = h * 0.5f * (1.0f + 0.045f * std::sin (a * 3.0f + 1.3f) + 0.025f * std::sin (a * 7.0f + 0.4f));
        const juce::Point<float> p (c.x + std::sin (a) * r, c.y - std::cos (a) * r);
        i == 0 ? blot.startNewSubPath (p) : blot.lineTo (p);
    }
    blot.closeSubPath();
    g.setColour (ink); g.fillPath (blot.createPathWithRoundedCorners (h * 0.06f));
    g.setColour (paper); g.fillEllipse (juce::Rectangle<float> (h * 0.30f, h * 0.30f).withCentre (c.translated (-h * 0.06f, -h * 0.07f)));
    // the word
    g.setColour (ink);
    const auto f = DroneLookAndFeel::font (h * 0.78f, true);
    g.setFont (f);
    const float x = tl.x + h * 1.28f;
    const float w = juce::GlyphArrangement::getStringWidth (f, "drONE");
    g.drawText ("drONE", juce::Rectangle<float> (x, tl.y - h * 0.1f, w + 4.0f, h * 1.2f), juce::Justification::centredLeft);
    float end = x + w;
    if (fx)
    {
        const auto tag = juce::Rectangle<float> (end + 6.0f, tl.y + h * 0.18f, h * 0.95f, h * 0.64f);
        g.drawRoundedRectangle (tag, 2.0f, 1.0f);
        g.setFont (DroneLookAndFeel::font (h * 0.42f, true));
        g.drawText ("FX", tag, juce::Justification::centred);
        end = tag.getRight();
    }
    return end - tl.x;
}

juce::Image renderInkSplash (juce::uint32 seed, int w, int h, juce::Colour ink)
{
    w = juce::jmax (8, w); h = juce::jmax (8, h);
    juce::Random rng ((juce::int64) seed * 92821 + 7);
    const float m = (float) juce::jmin (w, h);
    const float cx = (float) w * (0.40f + 0.2f * rng.nextFloat()), cy = (float) h * (0.40f + 0.2f * rng.nextFloat());
    const float r = m * (0.24f + 0.06f * rng.nextFloat());
    const Noise n { seed, r * 0.9f, 3 };
    Buf b (w, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float d = std::hypot ((float) x - cx, ((float) y - cy) * 1.1f) / r;
            b.at (x, y) = juce::jlimit (0.0f, 1.0f, (1.0f - d + (n.at ((float) x, (float) y) - 0.5f) * 0.9f) * 10.0f);
        }
    for (int k = 0, cnt = 10 + rng.nextInt (12); k < cnt; ++k)
    {   // drops thrown off the blot, smaller further out
        const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi, t = rng.nextFloat();
        const float dist = r * (1.15f + 1.5f * t);
        disc (b, cx + std::cos (a) * dist, cy + std::sin (a) * dist * 0.85f, juce::jmax (0.8f, r * (0.16f - 0.11f * t) * (0.6f + 0.6f * rng.nextFloat())));
    }
    if (rng.nextFloat() < 0.6f)
    {   // a short run downwards
        const float x0 = cx + (rng.nextFloat() - 0.5f) * r, L = r * (0.8f + rng.nextFloat());
        for (int q = 0; q < (int) L; ++q)
        {
            const float tt = (float) q / L;
            disc (b, x0, cy + r * 0.7f + (float) q, juce::jmax (0.7f, r * 0.12f * (1.0f - 0.6f * tt)));
        }
    }
    juce::Image img (juce::Image::ARGB, w, h, true);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) bd.setPixelColour (x, y, ink.withAlpha (b.at (x, y)));
    }
    return shadeInkPrint (img, ink);
}

juce::Image shadeInkPrint (const juce::Image& flat, juce::Colour ink)
{
    const int w = flat.getWidth(), h = flat.getHeight();
    if (w < 4 || h < 4) return flat;
    Buf a (w, h);
    {
        juce::Image::BitmapData bd (flat, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) a.at (x, y) = bd.getPixelColour (x, y).getFloatAlpha();
    }
    const float k = (float) h / 330.0f;                   // designed for a print about 330 px high
    const float se = 1.6f * k + 0.6f, sd = 9.0f * k + 2.0f, ss = 5.0f * k + 1.5f;
    Buf edge = a; blur (edge, se);                         // the rim of the ink film
    Buf dome = a; blur (dome, sd);                         // the body: thick inside large blots, thin in drops and lines
    Buf shadow = a; blur (shadow, ss);                     // the shadow on the paper
    const int sx = juce::roundToInt (3.5f * k), sy = juce::roundToInt (6.0f * k);
    const float lx = -0.55f, ly = -0.83f;                  // light from the upper left
    const float ge = se * 1.6f, gd = sd * 1.4f;
    juce::Image out (juce::Image::ARGB, w, h, true);
    juce::Image::BitmapData od (out, juce::Image::BitmapData::writeOnly);
    // dark ink: deep shadows and a lighter sheen; light ink (night): only a soft grey in the shadows
    const bool light = ink.getPerceivedBrightness() > 0.5f;
    const auto deep = light ? ink.darker (0.25f) : ink.darker (0.9f), lit = light ? juce::Colours::white : ink.brighter (0.9f).withMultipliedSaturation (0.9f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float al = a.at (x, y);
            const float sh = 0.30f * shadow.get (x - sx, y - sy);
            if (al <= 0.003f) { od.setPixelColour (x, y, juce::Colours::black.withAlpha (sh)); continue; }
            // the body, lit from the upper left: lighter on the side towards the light, deeper away from it
            const float dgx = (dome.get (x + 1, y) - dome.get (x - 1, y)) * gd, dgy = (dome.get (x, y + 1) - dome.get (x, y - 1)) * gd;
            const float diffuse = juce::jlimit (0.0f, 1.0f, 0.42f - 0.9f * (dgx * lx + dgy * ly) + 0.18f * dome.at (x, y));
            juce::Colour c = deep.interpolatedWith (ink, juce::jmin (1.0f, diffuse * 1.6f));
            if (diffuse > 0.62f) c = c.interpolatedWith (lit, (diffuse - 0.62f) * 1.3f);
            // the rim: a gloss line where it faces the light, a dark lip where it turns away
            const float egx = (edge.get (x + 1, y) - edge.get (x - 1, y)) * ge, egy = (edge.get (x, y + 1) - edge.get (x, y - 1)) * ge;
            const float facing = -(egx * lx + egy * ly);
            const float e = edge.at (x, y), band = juce::jlimit (0.0f, 1.0f, e * (1.0f - e) * 4.0f);
            if (facing > 0.0f) c = c.interpolatedWith (juce::Colours::white, juce::jmin (0.85f, std::pow (juce::jmin (1.0f, facing), 2.0f) * band * 1.1f));
            else c = c.interpolatedWith (deep.darker (light ? 0.15f : 0.5f), juce::jmin (0.7f, -facing * band * 0.9f));
            od.setPixelColour (x, y, c.withAlpha (al + sh * (1.0f - al)));
        }
    return out;
}

//==============================================================================
// the sigil
static std::vector<juce::Point<float>> walk (float x, float y, float ang, float sp, int steps, float curl0, float curl1, float wob, float ph)
{
    std::vector<juce::Point<float>> pts;
    for (int k = 0; k < steps; ++k)
    {
        const float t = (float) k / (float) juce::jmax (1, steps - 1);
        pts.push_back ({ x, y });
        ang += curl0 + (curl1 - curl0) * std::pow (t, 2.5f) + wob * std::sin (ph + (float) k * 0.15f);
        x += std::cos (ang) * sp; y += std::sin (ang) * sp;
    }
    return pts;
}

Sigil::Sigil (juce::uint32 seed)
{
    juce::Random rng ((juce::int64) seed * 7727 + 1);
    auto uni = [&rng] (float a, float b) { return a + (b - a) * rng.nextFloat(); };
    const float pi = juce::MathConstants<float>::pi;
    for (int k = 0, n = 4 + rng.nextInt (3); k < n; ++k)           // wings rolling into curls
        strokes.push_back ({ walk (0.01f, uni (-0.15f, 0.15f), uni (-1.3f, -0.3f), 0.012f, 70 + rng.nextInt (51),
                                   uni (0.0f, 0.02f), uni (0.15f, 0.32f), 0.01f, rng.nextFloat() * 6.0f), 0 });
    for (int k = 0, n = 3 + rng.nextInt (3); k < n; ++k)           // tendrils hanging down
        strokes.push_back ({ walk (uni (0.0f, 0.12f), uni (0.0f, 0.15f), pi / 2.0f - uni (0.05f, 0.6f), 0.012f, 25 + rng.nextInt (31),
                                   uni (-0.01f, 0.01f), uni (-0.04f, 0.04f), 0.0f, 0.0f), 1 });
    for (int k = 0, n = 10 + rng.nextInt (7); k < n; ++k)          // filigree near the axis
        strokes.push_back ({ walk (uni (0.0f, 0.1f), uni (-0.25f, 0.25f), uni (-pi, pi), 0.006f, 20 + rng.nextInt (26),
                                   uni (-0.05f, 0.05f), (rng.nextBool() ? 1.0f : -1.0f) * uni (0.25f, 0.45f), 0.0f, 0.0f), 2 });
    float mx = 0.001f, ymin = 1e9f, ymax = -1e9f;
    for (auto& s : strokes) for (auto& p : s.pts) { mx = juce::jmax (mx, std::abs (p.x)); ymin = juce::jmin (ymin, p.y); ymax = juce::jmax (ymax, p.y); }
    for (auto& s : strokes) for (auto& p : s.pts) p = { p.x / mx * 0.5f, (p.y - (ymin + ymax) * 0.5f) / juce::jmax (0.001f, ymax - ymin) };
}

juce::Path Sigil::path (juce::Point<float> c, float w, float h, float open, float curl, float tendril) const
{
    juce::Path out;
    for (auto& s : strokes)
    {
        const size_t n = s.pts.size();
        if (n < 2) continue;
        std::vector<juce::Point<float>> q (n);
        for (size_t i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            auto p = s.pts[i];
            if (s.kind == 0)
            {   // wings turn outward / upward around their root, ends roll with the brightness
                const float a = (open - 1.0f) * 0.5f * t + (curl - 1.0f) * 0.25f * t * t;
                const float xr = p.x * std::cos (a) + p.y * std::sin (a), yr = -p.x * std::sin (a) + p.y * std::cos (a);
                q[i] = { xr * (0.75f + 0.25f * open), yr };
            }
            else if (s.kind == 1) q[i] = { p.x, s.pts[0].y + (p.y - s.pts[0].y) * tendril };
            else q[i] = { p.x * (0.9f + 0.1f * curl), p.y };
        }
        for (float sign : { 1.0f, -1.0f })
        {
            out.startNewSubPath (c.x + sign * q[0].x * w, c.y + q[0].y * h);
            for (size_t i = 1; i < n; ++i) out.lineTo (c.x + sign * q[i].x * w, c.y + q[i].y * h);
        }
    }
    return out;
}

//==============================================================================
CentreArt::CentreArt (ProcessorBase& p, bool liteVersion) : proc (p), lite (liteVersion) {}

juce::String CentreArt::currentName() const
{
    return lite ? proc.getProgramName (proc.liteProgram.load()) : proc.presets.getCurrentName();
}

juce::String CentreArt::currentCategory() const
{
    return lite ? juce::String ("Drone") : proc.presets.getCurrentCategory();
}

void CentreArt::tick (const std::vector<juce::Point<float>>& grains)
{
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.0, 0.2, now - lastTick) : 0.033f;
    lastTick = now;
    t += dt;
    const float target = proc.getOutputLevel();
    prevLevel = level;
    level += (target - level) * (target > level ? 0.45f : 0.08f);

    // preset changed (loaded or saved): the print is printed (sharp) and becomes the new reference
    const auto nm = currentName();
    dna = printDNA (proc.apvts, proc.synth);
    if (nm != name)
    {
        name = nm; seed = printSeed (nm);
        savedDNA = dna; wet = false; needPrint = true;
        sigil = std::make_unique<Sigil> (seed);
    }
    else if (dna.distance (savedDNA) > 0.004f) wet = true;
    if (dna.distance (printedDNA) > 0.002f && now - lastPrint > 0.12) needPrint = true;

    // Ink: the last three notes leave small mirrored drops (or loud hits in drONE FX)
    if (proc.synth)
    {
        for (int n = 24; n < 108; ++n)
        {
            const bool on = proc.keyboardState.isNoteOnForChannels (0xffff, n);
            if (on && ! held[(size_t) n])
            {
                juce::Random r ((juce::int64) n * 31 + (juce::int64) drops.size());
                drops.push_back ({ 0.06f + 0.34f * (float) (n % 12) / 11.0f, 0.18f + 0.55f * (1.0f - (float) (n - 24) / 84.0f),
                                   0.010f + 0.012f * r.nextFloat(), 1.0f, (juce::uint32) n });
                if (drops.size() > 3) drops.erase (drops.begin());
            }
            held[(size_t) n] = on;
        }
    }
    else if (level - prevLevel > 0.12f)
    {
        juce::Random r ((juce::int64) (t * 1000.0));
        drops.push_back ({ 0.08f + 0.3f * r.nextFloat(), 0.2f + 0.5f * r.nextFloat(), 0.010f + 0.012f * r.nextFloat(), 1.0f, (juce::uint32) r.nextInt() });
        if (drops.size() > 3) drops.erase (drops.begin());
    }
    for (auto& d : drops) d.life -= dt / 5.0f;
    drops.erase (std::remove_if (drops.begin(), drops.end(), [] (const Drop& d) { return d.life <= 0.0f; }), drops.end());

    // Mythic: every grain is a firefly that drifts off and fades
    for (auto& gpt : grains)
    {
        if (flies.size() >= 90) flies.erase (flies.begin());
        juce::Random r ((juce::int64) (gpt.x * 9999.0f) + (juce::int64) flies.size());
        flies.push_back ({ gpt.x, 0.5f - 0.35f * gpt.y + (r.nextFloat() - 0.5f) * 0.3f, (r.nextFloat() - 0.5f) * 0.05f, -0.02f - 0.04f * r.nextFloat(), 1.0f });
    }
    for (auto& f : flies) { f.x += f.vx * dt; f.y += f.vy * dt; f.life -= dt / 2.5f; }
    flies.erase (std::remove_if (flies.begin(), flies.end(), [] (const Fly& f) { return f.life <= 0.0f; }), flies.end());

    auto ease = [] (float& v, float target2) { v += (target2 - v) * 0.12f; };
    ease (open, 0.6f + 0.8f * juce::jlimit (0.0f, 1.0f, level * 1.6f));
    ease (curl, 0.6f + 0.8f * dna.bright);
    ease (tendril, 0.6f + 0.8f * dna.release);
}

void CentreArt::reprint (bool crisp, const Palette& pal)
{
    const float k = crisp ? 1.5f : 0.55f;   // wet: printed at low resolution = soft, bleeding edges
    printInk = categoryInk (currentCategory(), pal.night);
    print = shadeInkPrint (renderInkPrint (dna, seed, juce::roundToInt ((float) printSize.getWidth() * k), juce::roundToInt ((float) printSize.getHeight() * k), printInk), printInk);
    printedDNA = dna; printCrisp = crisp; needPrint = false;
    lastPrint = juce::Time::getMillisecondCounterHiRes() / 1000.0;
}

void CentreArt::paint (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal)
{
    if (pal.series == 1)
    {
        const auto size = area.toNearestInt().withZeroOrigin();
        if (size != printSize) { printSize = size; needPrint = true; }
        if (needPrint || print.isNull() || printCrisp == wet || printInk != categoryInk (currentCategory(), pal.night))
            reprint (! wet, pal);
        // the print breathes with the sound: it swells a little and the ink gets denser
        const float sw = 1.0f + 0.035f * juce::jlimit (0.0f, 1.0f, level * 1.5f);
        const auto r = area.withSizeKeepingCentre (area.getWidth() * sw, area.getHeight() * sw);
        g.setOpacity (0.92f + 0.08f * juce::jlimit (0.0f, 1.0f, level * 2.0f));
        g.drawImage (print, r, juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);
        if (wet)
        {   // still wet: a faint sheen and a note in the corner
            g.setColour (printInk.withAlpha (0.55f)); g.setFont (DroneLookAndFeel::font (8.5f, false));
            g.drawText ("wet  -  save to print", area.removeFromBottom (14.0f).reduced (6.0f, 0.0f), juce::Justification::centredRight);
        }
        for (auto& d : drops)
        {
            const float rr = d.r * area.getHeight() * (1.0f + 0.4f * (1.0f - d.life));
            g.setColour (printInk.withAlpha (0.85f * d.life));
            for (float sgn : { -1.0f, 1.0f })
            {
                const juce::Point<float> c (area.getCentreX() + sgn * d.x * area.getWidth(), area.getY() + d.y * area.getHeight());
                g.fillEllipse (juce::Rectangle<float> (rr * 2.0f, rr * 2.3f).withCentre (c));
            }
        }
        return;
    }
    // Mythic: the sigil with its glow, fireflies around it
    if (! sigil) sigil = std::make_unique<Sigil> (seed);
    const auto c = area.getCentre();
    const auto path = sigil->path (c, area.getWidth() * 0.86f, area.getHeight() * 0.82f, open, curl, tendril);
    const float glowA = 0.10f + 0.25f * juce::jlimit (0.0f, 1.0f, level * 1.5f);
    g.setColour (pal.modRing.withAlpha (glowA * 0.35f)); g.strokePath (path, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (pal.modRing.withAlpha (glowA)); g.strokePath (path, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white.withAlpha (0.92f)); g.strokePath (path, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (auto& f : flies)
    {
        const juce::Point<float> p (area.getX() + f.x * area.getWidth(), area.getY() + f.y * area.getHeight());
        const float a = f.life * (0.6f + 0.4f * std::sin ((float) t * 7.0f + f.x * 40.0f));
        g.setGradientFill (juce::ColourGradient (pal.modRing.withAlpha (0.5f * a), p, pal.modRing.withAlpha (0.0f), p.translated (6.0f, 0.0f), true));
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (p));
        g.setColour (juce::Colours::white.withAlpha (a)); g.fillEllipse (juce::Rectangle<float> (2.2f, 2.2f).withCentre (p));
    }
}
} // namespace drone
