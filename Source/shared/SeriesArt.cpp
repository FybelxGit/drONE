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
    // the eye is a real hole: whatever lies behind the logo shows through it
    auto mark = blot.createPathWithRoundedCorners (h * 0.06f);
    mark.addEllipse (juce::Rectangle<float> (h * 0.30f, h * 0.30f).withCentre (c.translated (-h * 0.06f, -h * 0.07f)));
    mark.setUsingNonZeroWinding (false);
    g.setColour (ink); g.fillPath (mark);
    juce::ignoreUnused (paper);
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
    const double now = artClock()();
    const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.0, 0.2, now - lastTick) : 0.033f;
    lastTick = now;
    t += dt;
    // time based easing (the same feel at any timer rate)
    auto follow = [dt] (float& v, float target2, float rate) { v += (target2 - v) * (1.0f - std::exp (-rate * dt)); };
    const float target = proc.getOutputLevel();
    prevLevel = level;
    follow (level, target, target > level ? 17.9f : 2.5f);

    // preset changed (loaded or saved): the print is printed (sharp) and becomes the new reference
    const auto nm = currentName();
    dna = printDNA (proc.apvts, proc.synth);
    if (nm != name)
    {
        name = nm; seed = printSeed (nm);
        savedDNA = dna; wet = false; needPrint = true; nameChanged = true;
        sigil = std::make_unique<Sigil> (seed);
    }
    else if (dna.distance (savedDNA) > 0.004f) wet = true;
    if (dna.distance (printedDNA) > 0.002f && now - lastPrint > 0.12) needPrint = true;
    follow (wetness, wet ? 1.0f : 0.0f, wet ? 4.0f : 1.2f);       // wet ink flows more, and settles slowly once printed

    // Ink: the last three notes leave small mirrored drops (or loud hits in drONE FX)
    auto addDrop = [this] (Drop d)
    {
        int notes = 0;
        for (auto& o : drops) notes += o.vy < 0.01f ? 1 : 0;
        if (notes >= 3)
            for (auto it = drops.begin(); it != drops.end(); ++it) if (it->vy < 0.01f) { drops.erase (it); break; }
        drops.push_back (d);
    };
    if (proc.synth)
    {
        for (int n = 24; n < 108; ++n)
        {
            const bool on = proc.keyboardState.isNoteOnForChannels (0xffff, n);
            if (on && ! held[(size_t) n])
            {
                juce::Random r ((juce::int64) n * 31 + (juce::int64) drops.size());
                const float y = 0.18f + 0.55f * (1.0f - (float) (n - 24) / 84.0f);
                addDrop ({ 0.06f + 0.34f * (float) (n % 12) / 11.0f, y, 0.010f + 0.012f * r.nextFloat(), 1.0f, (juce::uint32) n, 0.0f, 0.004f, y, 5.0f });
            }
            held[(size_t) n] = on;
        }
    }
    else if (level - prevLevel > 0.12f * dt / 0.033f)
    {
        juce::Random r ((juce::int64) (t * 1000.0));
        const float y = 0.2f + 0.5f * r.nextFloat();
        addDrop ({ 0.08f + 0.3f * r.nextFloat(), y, 0.010f + 0.012f * r.nextFloat(), 1.0f, (juce::uint32) r.nextInt(), 0.0f, 0.004f, y, 5.0f });
    }
    // Ink at rest: now and then a bead of ink runs slowly down the print
    if (t >= nextBead)
    {   // it leaves the lower edge of the ink and runs out onto the paper
        juce::Random r ((juce::int64) seed * 977 + (juce::int64) (t * 10.0));
        nextBead = t + 2.5 + 3.0 * r.nextFloat();
        if (! base.isNull())
        {
            const int bw = base.getWidth(), bh = base.getHeight();
            juce::Image::BitmapData bd (base, juce::Image::BitmapData::readOnly);
            for (int attempt = 0; attempt < 6; ++attempt)
            {
                const float u = 0.03f + 0.36f * r.nextFloat();
                const int px = juce::jlimit (0, bw - 1, juce::roundToInt ((0.5f + u) * (float) bw));
                int edge = -1;
                for (int y = (int) (0.9f * (float) bh); y > (int) (0.35f * (float) bh); --y)
                    if (bd.getPixelColour (px, y).getAlpha() > 150) { edge = y; break; }
                if (edge < 0) continue;
                const float y = (float) edge / (float) bh;
                drops.push_back ({ u, y, 0.007f + 0.004f * r.nextFloat(), 1.0f, (juce::uint32) r.nextInt(), 0.0f,
                                   0.016f + 0.018f * r.nextFloat(), y, 6.5f });
                break;
            }
        }
    }
    for (auto& d : drops) { d.age += dt; d.life -= dt / d.fade; d.y += d.vy * dt * (0.4f + 0.6f * d.life); }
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

    follow (open, 0.6f + 0.8f * juce::jlimit (0.0f, 1.0f, level * 1.6f), 3.84f);
    follow (curl, 0.6f + 0.8f * dna.bright, 3.84f);
    follow (tendril, 0.6f + 0.8f * dna.release, 3.84f);
}

void CentreArt::reprint (bool crisp, const Palette& pal, float morphSeconds)
{
    const int bw = juce::jmax (8, juce::roundToInt ((float) printSize.getWidth() * 1.5f)), bh = juce::jmax (8, juce::roundToInt ((float) printSize.getHeight() * 1.5f));
    const float k = crisp ? 1.5f : 0.55f;   // wet: printed at low resolution = soft, bleeding edges
    printInk = categoryInk (currentCategory(), pal.night);
    auto img = shadeInkPrint (renderInkPrint (dna, seed, juce::roundToInt ((float) printSize.getWidth() * k), juce::roundToInt ((float) printSize.getHeight() * k), printInk), printInk);
    if (img.getWidth() != bw || img.getHeight() != bh) img = img.rescaled (bw, bh, juce::Graphics::highResamplingQuality);
    img = img.convertedToFormat (juce::Image::ARGB);
    printedDNA = dna; printCrisp = crisp; needPrint = false;
    lastPrint = artClock()();
    if (base.isNull() || base.getWidth() != bw || base.getHeight() != bh || morphSeconds <= 0.0f)
    {
        base = img; from = {}; to = {}; morphT0 = -1.0;
        return;
    }
    // a change never jumps: the new print soaks into the one on screen, starting where the last change has got to
    if ((int) soak.size() != bw * bh)
    {
        soak.assign ((size_t) (bw * bh), 0.0f);
        const Noise nz { 4711u, 0.16f * (float) bh, 3 };
        for (int y = 0; y < bh; ++y)
            for (int x = 0; x < bw; ++x)
            {
                const float ax = std::abs ((float) x - (float) (bw - 1) * 0.5f);      // mirrored, like the print
                const float rx = ax / (0.5f * (float) bw), ry = ((float) y / (float) bh - 0.45f) / 0.5f;
                soak[(size_t) (y * bw + x)] = juce::jlimit (0.0f, 1.0f, 0.55f * std::sqrt (rx * rx + ry * ry) + 0.75f * (nz.at (ax, (float) y) - 0.5f) + 0.2f);
            }
    }
    from = base.createCopy();
    to = img;
    morphT0 = artClock()(); morphDur = morphSeconds;
}

void CentreArt::updateMorph (double now)
{
    if (morphT0 < 0.0 || from.isNull() || to.isNull()) return;
    const float k = (float) ((now - morphT0) / juce::jmax (0.05f, morphDur));
    if (k >= 1.0f) { base = to; from = {}; to = {}; morphT0 = -1.0; return; }
    const int w = to.getWidth(), h = to.getHeight();
    if (base.getWidth() != w || base.getHeight() != h || base.getReferenceCount() > 1) base = juce::Image (juce::Image::ARGB, w, h, false);
    juce::Image::BitmapData fa (from, juce::Image::BitmapData::readOnly), ta (to, juce::Image::BitmapData::readOnly), oa (base, juce::Image::BitmapData::writeOnly);
    const float front = k * 1.45f;                       // the wet front: what lies behind it is already the new print
    for (int y = 0; y < h; ++y)
    {
        const auto* fp = fa.getLinePointer (y); const auto* tp = ta.getLinePointer (y); auto* op = oa.getLinePointer (y);
        const float* sk = soak.data() + (size_t) (y * w);
        for (int x = 0; x < w; ++x)
        {
            float m = juce::jlimit (0.0f, 1.0f, (front - sk[x]) * 4.0f);
            m = m * m * (3.0f - 2.0f * m);
            const int mi = (int) (m * 256.0f);
            for (int c = 0; c < 4; ++c)
                op[x * 4 + c] = (juce::uint8) ((fp[x * 4 + c] * (256 - mi) + tp[x * 4 + c] * mi) >> 8);
        }
    }
}

void CentreArt::warpInto (int w, int h, double now)
{
    // the ink is never quite still: a slow, mirrored flow (more with the level, more while wet) and a little sag
    if (frame.getWidth() != w || frame.getHeight() != h) frame = juce::Image (juce::Image::ARGB, w, h, false);
    const int bw = base.getWidth(), bh = base.getHeight();
    constexpr int GX = 22, GY = 16;
    float gdx[GY][GX], gdy[GY][GX];
    const float T = (float) now;
    const float lv = juce::jlimit (0.0f, 1.0f, level * 1.6f);
    const float amp = (float) bh * (0.0045f + 0.0075f * lv + 0.0065f * wetness);
    juce::Random pr ((juce::int64) seed * 131);
    float ph[8]; for (auto& v : ph) v = pr.nextFloat() * 6.2832f;
    const float sag = 0.5f + 0.5f * std::sin (T * 0.29f + ph[6]);
    for (int gy = 0; gy < GY; ++gy)
        for (int gx = 0; gx < GX; ++gx)
        {
            const float u = (float) gx / (float) (GX - 1) * 2.0f - 1.0f, v = (float) gy / (float) (GY - 1);
            const float au = std::abs (u), sg = u < 0.0f ? -1.0f : 1.0f;
            const float axis = juce::jmin (1.0f, au / 0.10f);           // the fold stays where it is
            const float fx = std::sin (au * 5.1f + v * 3.3f + T * 0.55f + ph[0]) + 0.6f * std::sin (au * 9.7f - v * 6.1f + T * 0.93f + ph[1])
                           + 0.3f * std::sin (au * 2.3f + v * 11.0f + T * 1.37f + ph[2]);
            const float fy = std::sin (au * 4.3f - v * 4.7f + T * 0.47f + ph[3]) + 0.6f * std::sin (au * 8.1f + v * 7.9f - T * 0.81f + ph[4])
                           + 0.3f * std::sin (au * 12.0f + v * 2.9f + T * 1.21f + ph[5]);
            gdx[gy][gx] = sg * axis * amp * fx;
            gdy[gy][gx] = amp * (0.8f * fy - 1.1f * v * v * sag);    // sampling higher up = the lower ink hangs down a little
        }
    const float sx = (float) bw / (float) w, sy = (float) bh / (float) h;
    std::vector<int> cx ((size_t) w); std::vector<float> cf ((size_t) w);
    for (int x = 0; x < w; ++x)
    {
        const float g = (float) x / (float) juce::jmax (1, w - 1) * (float) (GX - 1);
        cx[(size_t) x] = juce::jmin (GX - 2, (int) g); cf[(size_t) x] = g - (float) cx[(size_t) x];
    }
    juce::Image::BitmapData sb (base, juce::Image::BitmapData::readOnly), ob (frame, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
    {
        const float gyf = (float) y / (float) juce::jmax (1, h - 1) * (float) (GY - 1);
        const int ry = juce::jmin (GY - 2, (int) gyf); const float fyy = gyf - (float) ry;
        auto* op = ob.getLinePointer (y);
        for (int x = 0; x < w; ++x)
        {
            const int c = cx[(size_t) x]; const float fxx = cf[(size_t) x];
            const float dx = (gdx[ry][c] * (1 - fxx) + gdx[ry][c + 1] * fxx) * (1 - fyy) + (gdx[ry + 1][c] * (1 - fxx) + gdx[ry + 1][c + 1] * fxx) * fyy;
            const float dy = (gdy[ry][c] * (1 - fxx) + gdy[ry][c + 1] * fxx) * (1 - fyy) + (gdy[ry + 1][c] * (1 - fxx) + gdy[ry + 1][c + 1] * fxx) * fyy;
            const float px = ((float) x + 0.5f) * sx - 0.5f + dx, py = ((float) y + 0.5f) * sy - 0.5f + dy;
            const int x0 = (int) std::floor (px), y0 = (int) std::floor (py);
            const int wx = (int) ((px - (float) x0) * 256.0f), wy = (int) ((py - (float) y0) * 256.0f);
            auto* o = op + x * 4;
            if (x0 < 0 || y0 < 0 || x0 + 1 >= bw || y0 + 1 >= bh) { o[0] = o[1] = o[2] = o[3] = 0; continue; }
            const auto* p0 = sb.getPixelPointer (x0, y0); const auto* p1 = sb.getPixelPointer (x0, y0 + 1);
            for (int k = 0; k < 4; ++k)
            {
                const int top = p0[k] * (256 - wx) + p0[k + 4] * wx, bot = p1[k] * (256 - wx) + p1[k + 4] * wx;
                o[k] = (juce::uint8) ((top * (256 - wy) + bot * wy) >> 16);
            }
        }
    }
}

void CentreArt::paint (juce::Graphics& g, juce::Rectangle<float> area, const Palette& pal)
{
    if (pal.series == 1)
    {
        const double now = artClock()();
        const auto size = area.toNearestInt().withZeroOrigin();
        const bool resized = size != printSize;
        if (resized) { printSize = size; needPrint = true; }
        const bool inkChanged = ! base.isNull() && printInk != categoryInk (currentCategory(), pal.night);
        if (needPrint || base.isNull() || printCrisp == wet || inkChanged)
        {   // a new preset soaks in slowly, the wet print follows the knob quickly, setting (saving) and day/night in between
            const float secs = resized ? 0.0f : nameChanged ? 0.9f : inkChanged ? 0.6f : (! wet && ! printCrisp) ? 0.7f : 0.35f;
            nameChanged = false;
            reprint (! wet, pal, secs);
        }
        updateMorph (now);
        // the frame on screen: as fine as the display, at most the stored print
        const float ps = juce::jlimit (1.0f, 1.5f, g.getInternalContext().getPhysicalPixelScaleFactor());
        warpInto (juce::jmin (base.getWidth(), juce::roundToInt (area.getWidth() * ps)), juce::jmin (base.getHeight(), juce::roundToInt (area.getHeight() * ps)), now);
        // the print breathes: slowly by itself, more with the sound
        const float sw = 1.0f + 0.006f * std::sin ((float) now * 0.9f) + 0.035f * juce::jlimit (0.0f, 1.0f, level * 1.5f);
        const auto r = area.withSizeKeepingCentre (area.getWidth() * sw, area.getHeight() * sw);
        g.setOpacity (0.92f + 0.08f * juce::jlimit (0.0f, 1.0f, level * 2.0f));
        g.drawImage (frame, r, juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);
        if (wet)
        {   // still wet: a faint sheen and a note in the corner
            g.setColour (printInk.withAlpha (0.55f)); g.setFont (DroneLookAndFeel::font (8.5f, false));
            g.drawText ("wet  -  save to print", area.removeFromBottom (14.0f).reduced (6.0f, 0.0f), juce::Justification::centredRight);
        }
        for (auto& d : drops)
        {   // a drop lands (quick splash), then soaks into the paper: it spreads, wobbles a little and fades
            const float land = juce::jlimit (0.0f, 1.0f, d.age / 0.22f);
            const float grow = 1.0f - std::pow (1.0f - land, 3.0f) + 0.12f * std::sin (land * 3.1416f);
            const float rr = d.r * area.getHeight() * grow * (1.0f + 0.45f * (1.0f - d.life));
            const float a = 0.85f * std::pow (juce::jmax (0.0f, d.life), 0.8f);
            if (rr < 0.3f || a <= 0.01f) continue;
            for (float sgn : { -1.0f, 1.0f })
            {
                const juce::Point<float> c (area.getCentreX() + sgn * d.x * area.getWidth(), area.getY() + d.y * area.getHeight());
                if (d.vy > 0.01f)
                {   // a running bead leaves a thin, fading trail
                    const float top = area.getY() + d.y0 * area.getHeight();
                    juce::Path trail;
                    trail.startNewSubPath (c.x, top);
                    trail.quadraticTo (c.x + sgn * rr * 0.6f, (top + c.y) * 0.5f, c.x, c.y);
                    g.setColour (printInk.withAlpha (a * 0.45f));
                    g.strokePath (trail, juce::PathStrokeType (juce::jmax (0.8f, rr * 0.7f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                juce::Path blob;
                for (int i = 0; i < 20; ++i)
                {
                    const float ang = juce::MathConstants<float>::twoPi * (float) i / 20.0f;
                    const float wob = 1.0f + 0.10f * std::sin (ang * 3.0f + (float) (d.s % 7) + (float) now * 1.7f) + 0.06f * std::sin (ang * 5.0f - (float) now * 1.1f);
                    const juce::Point<float> p (c.x + sgn * std::sin (ang) * rr * wob, c.y - std::cos (ang) * rr * 1.15f * wob);
                    i == 0 ? blob.startNewSubPath (p) : blob.lineTo (p);
                }
                blob.closeSubPath();
                g.setColour (printInk.withAlpha (a));
                g.fillPath (blob.createPathWithRoundedCorners (rr * 0.4f));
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

//==============================================================================
// Ink: the living lower half
InkLife::InkLife (juce::Component& h, bool syn, std::function<float()> lv, std::function<int()> bt)
    : host (h), synth (syn), level (std::move (lv)), bottom (std::move (bt)), rng (0x1a7e)
{
    forbidden.push_back ({ 20.0f, 504.0f, 920.0f, 158.0f });                 // the paper panel with the page's controls
    if (synth) forbidden.push_back ({ 18.0f, 662.0f, 924.0f, 116.0f });      // the keys and wheels
    for (int c = 0; c < 2; ++c)
        for (float y = numTop; y < 795.0f; y += numStep) cols[(size_t) c].push_back ({ (juce::uint16) rng.nextInt (65536), 0.0f });
    startTimerHz (20);                                                        // glitches are steppy by nature
}

juce::Rectangle<float> InkLife::Glitch::area() const
{
    float m = 0.0f;
    for (int i = 0; i < slices; ++i) m = juce::jmax (m, std::abs (dx[(size_t) i]));
    return dst.expanded (m + 1.0f, 1.0f);
}

bool InkLife::free (juce::Rectangle<float> r) const
{
    if (r.getY() < 452.0f || r.getBottom() > (float) bottom() - 2.0f || r.getX() < -4.0f || r.getRight() > 964.0f) return false;
    for (auto& f : forbidden) if (f.intersects (r)) return false;
    return true;
}

void InkLife::analyse (const juce::Image& bg)
{   // where the background shows fresh green grass: the glitches take their pieces from there
    analysedFor = bg.getPixelData(); grass.clear();
    bgScale = (float) bg.getWidth() / 960.0f;
    for (float y = 452.0f; y < (float) bottom() - 6.0f; y += 3.0f)
        for (float x = 0.0f; x < 960.0f; x += 3.0f)
        {
            const int px = juce::jlimit (0, bg.getWidth() - 1, (int) (x * bgScale)), py = juce::jlimit (0, bg.getHeight() - 1, (int) (y * bgScale));
            const auto c = bg.getPixelAt (px, py);
            if (c.getGreen() > c.getRed() + 28 && c.getGreen() > c.getBlue() + 18) grass.push_back ({ x, y });
        }
}

void InkLife::spawn()
{
    if (glitches.size() >= 12) return;
    Glitch g;
    const float roll = rng.nextFloat();
    g.kind = roll < 0.5f ? 0 : roll < 0.82f ? 1 : 2;
    g.life = g.kind == 2 ? 0.25f + 0.9f * rng.nextFloat() : 0.07f + (rng.nextFloat() < 0.3f ? 0.8f : 0.3f) * rng.nextFloat();
    for (int attempt = 0; attempt < 14; ++attempt)
    {
        float w, h;
        if (g.kind == 0) { w = 30.0f + 190.0f * rng.nextFloat(); h = rng.nextFloat() < 0.35f ? 1.0f + 2.0f * rng.nextFloat() : 4.0f + 22.0f * rng.nextFloat(); }
        else if (g.kind == 1) { w = 18.0f + 80.0f * rng.nextFloat(); h = 6.0f + 30.0f * rng.nextFloat(); }
        else { w = 6.0f + 30.0f * rng.nextFloat(); h = 20.0f + 120.0f * rng.nextFloat(); }
        // bands and pieces mostly where grass is to be seen: the band at the tear, the margins, round the keys
        const float x = -10.0f + 980.0f * rng.nextFloat(), y = 452.0f + ((float) bottom() - 452.0f) * rng.nextFloat();
        g.dst = { x, y, w, h };
        g.slices = g.kind == 2 ? 1 : 1 + rng.nextInt (g.kind == 0 ? 5 : 3);
        for (int i = 0; i < g.slices; ++i)
        {
            g.dx[(size_t) i] = (rng.nextBool() ? 1.0f : -1.0f) * (3.0f + 34.0f * rng.nextFloat() * rng.nextFloat());
            g.cut[(size_t) i] = rng.nextFloat();
        }
        std::sort (g.cut.begin(), g.cut.begin() + g.slices);
        g.cut[0] = 0.0f;
        if (! free (g.area())) continue;
        if (g.kind == 0) g.src = g.dst;
        else
        {
            if (grass.empty()) return;
            const auto p = grass[(size_t) rng.nextInt ((int) grass.size())];
            g.src = { p.x, p.y, w, g.kind == 2 ? 1.0f : h };
        }
        glitches.push_back (g);
        host.repaint (g.area().getSmallestIntegerContainer());
        return;
    }
}


//------------------------------------------------------------------------------
// the sketched frames
static constexpr float kFrameW = 3.4f, kHalfMax = kFrameW * 1.25f * 1.1f * 0.5f, kGap = 2.0f;
static constexpr int kSketches = 4;          // the frames take turns between four sketches
static constexpr double kSketchTempo = 0.25; // seconds per sketch (a steady four a second)

juce::Rectangle<float> InkLife::Side::band() const
{
    const auto lo = juce::Point<float> (juce::jmin (a.x, b.x), juce::jmin (a.y, b.y)), hi = juce::Point<float> (juce::jmax (a.x, b.x), juce::jmax (a.y, b.y));
    if (vertical) return { lo.x - limMinus - kHalfMax - 2.0f, lo.y - overA - kHalfMax - 2.0f, limMinus + limPlus + 2.0f * kHalfMax + 4.0f, hi.y - lo.y + overA + overB + 2.0f * kHalfMax + 4.0f };
    return { lo.x - overA - kHalfMax - 2.0f, lo.y - limMinus - kHalfMax - 2.0f, hi.x - lo.x + overA + overB + 2.0f * kHalfMax + 4.0f, limMinus + limPlus + 2.0f * kHalfMax + 4.0f };
}

void InkLife::setFrames (std::vector<juce::Rectangle<float>> frames, std::function<std::vector<juce::Rectangle<float>>()> obstacles)
{
    sides.clear();
    obstacleSource = std::move (obstacles);
    juce::Random r (0x5ce7c4);
    for (auto& f : frames)
    {   // clockwise like the brush in the design scripts: top, right, bottom, left
        const juce::Point<float> tl = f.getTopLeft(), tr = f.getTopRight(), br = f.getBottomRight(), bl = f.getBottomLeft();
        const std::pair<juce::Point<float>, juce::Point<float>> segs[4] { { tl, tr }, { tr, br }, { br, bl }, { bl, tl } };
        for (int k = 0; k < 4; ++k)
        {
            Side sd; sd.a = segs[k].first; sd.b = segs[k].second; sd.vertical = (k % 2) == 1;
            sd.baseOverA = 2.5f + 5.0f * r.nextFloat(); sd.baseOverB = 2.5f + 5.0f * r.nextFloat();
            sd.ph = r.nextFloat() * 6.2832f; sd.seed = (juce::uint32) r.nextInt();
            sides.push_back (sd);
        }
    }
    computeRoom();
}

void InkLife::computeRoom()
{   // every stroke keeps a gap to everything that is drawn or operated near it
    const auto obs = obstacleSource ? obstacleSource() : std::vector<juce::Rectangle<float>> {};
    for (auto& sd : sides)
    {
        const float m = kHalfMax + kGap;
        float plus = 4.0f, minus = 4.0f, oa = sd.baseOverA, ob = sd.baseOverB;
        const float X = sd.vertical ? sd.a.x : sd.a.y;                         // the line's position across
        const float s0 = sd.vertical ? juce::jmin (sd.a.y, sd.b.y) : juce::jmin (sd.a.x, sd.b.x);
        const float s1 = sd.vertical ? juce::jmax (sd.a.y, sd.b.y) : juce::jmax (sd.a.x, sd.b.x);
        const bool aIsLow = sd.vertical ? sd.a.y < sd.b.y : sd.a.x < sd.b.x;
        for (auto& o : obs)
        {
            const float c0 = sd.vertical ? o.getX() : o.getY(), c1 = sd.vertical ? o.getRight() : o.getBottom();   // across
            const float l0 = sd.vertical ? o.getY() : o.getX(), l1 = sd.vertical ? o.getBottom() : o.getRight();   // along
            if (l1 > s0 - 10.0f - m && l0 < s1 + 10.0f + m)
            {   // beside the line
                if (c0 >= X) plus = juce::jmin (plus, c0 - X - m);
                else if (c1 <= X) minus = juce::jmin (minus, X - c1 - m);
            }
            if (c1 > X - minus - m && c0 < X + plus + m)
            {   // in line with it: the overshoot stops short
                if (l1 <= s0) { const float room = s0 - l1 - m; (aIsLow ? oa : ob) = juce::jmin (aIsLow ? oa : ob, room); }
                if (l0 >= s1) { const float room = l0 - s1 - m; (aIsLow ? ob : oa) = juce::jmin (aIsLow ? ob : oa, room); }
            }
        }
        sd.limPlus = juce::jmax (0.0f, plus); sd.limMinus = juce::jmax (0.0f, minus);
        sd.overA = juce::jmax (0.0f, oa); sd.overB = juce::jmax (0.0f, ob);
    }
}

juce::String InkLife::frameClash() const
{
    const auto obs = obstacleSource ? obstacleSource() : std::vector<juce::Rectangle<float>> {};
    for (size_t i = 0; i < sides.size(); ++i)
    {
        const auto& sd = sides[i];
        // the farthest any sketch of this side can reach
        const float X = sd.vertical ? sd.a.x : sd.a.y;
        const bool aIsLow = sd.vertical ? sd.a.y < sd.b.y : sd.a.x < sd.b.x;
        const float s0 = (sd.vertical ? juce::jmin (sd.a.y, sd.b.y) : juce::jmin (sd.a.x, sd.b.x)) - (aIsLow ? sd.overA : sd.overB) - kHalfMax;
        const float s1 = (sd.vertical ? juce::jmax (sd.a.y, sd.b.y) : juce::jmax (sd.a.x, sd.b.x)) + (aIsLow ? sd.overB : sd.overA) + kHalfMax;
        const float c0 = X - sd.limMinus - kHalfMax, c1 = X + sd.limPlus + kHalfMax;
        const auto reach = sd.vertical ? juce::Rectangle<float> (c0, s0, c1 - c0, s1 - s0) : juce::Rectangle<float> (s0, c0, s1 - s0, c1 - c0);
        for (auto& o : obs)
            if (o.intersects (reach)) return "side " + juce::String ((int) i) + " " + reach.toString() + " touches " + o.toString();
    }
    return {};
}

void InkLife::drawSide (juce::Graphics& g, const Side& sd, juce::Colour ink) const
{
    // one of a few finished sketches of this side, all drawn with the same brush; they take turns at a steady tempo
    const int variant = boil % kSketches;
    juce::Random r ((juce::int64) sd.seed * 7919 + variant);
    const auto d = sd.b - sd.a;
    const float L = d.getDistanceFromOrigin();
    const juce::Point<float> u (d.x / L, d.y / L);
    auto clampAcross = [&sd] (float o) { return juce::jlimit (-sd.limMinus, sd.limPlus, o); };
    auto across = [&sd] (float o) { return sd.vertical ? juce::Point<float> (o, 0.0f) : juce::Point<float> (0.0f, o); };
    // the hand of this sketch: a gentle wave plus a slow sway along the line
    float knot[6]; for (auto& k : knot) k = (r.nextFloat() - 0.5f) * 1.2f;
    auto sway = [&knot] (float tt) { const float f = tt * 5.0f; const int i = juce::jmin (4, (int) f); const float w = f - (float) i; return knot[i] + (knot[i + 1] - knot[i]) * w * w * (3.0f - 2.0f * w); };
    const float amp = 1.6f * (0.75f + 0.4f * r.nextFloat());
    const float ph = r.nextFloat() * 6.2832f;
    const float oa = juce::jlimit (0.0f, sd.overA, sd.baseOverA * (0.6f + 0.6f * r.nextFloat()));
    const float ob = juce::jlimit (0.0f, sd.overB, sd.baseOverB * (0.6f + 0.6f * r.nextFloat()));
    const auto start = sd.a - u * oa, end = sd.b + u * ob;
    constexpr int n = 40;
    std::array<juce::Point<float>, n + 1> pts;
    for (int i = 0; i <= n; ++i)
    {
        const float tt = (float) i / (float) n;
        pts[(size_t) i] = start + (end - start) * tt + across (clampAcross (amp * std::sin (ph + (float) i * 0.35f) + sway (tt)));
    }
    // the brush of the design: swells and tapers, one closed stroke
    std::array<float, n> wid;
    for (int i = 0; i < n; ++i)
    {
        const float tt = (float) i / (float) n;
        wid[(size_t) i] = kFrameW * (0.35f + 0.9f * std::pow (std::sin (juce::MathConstants<float>::pi * juce::jmin (1.0f, tt * 1.05f)), 0.6f)) * (0.9f + 0.2f * r.nextFloat());
    }
    g.setColour (ink);
    for (int i = 0; i < n; ++i)
    {
        const float w = i > 0 ? 0.5f * (wid[(size_t) i] + wid[(size_t) i - 1]) : wid[0];
        juce::Path seg; seg.startNewSubPath (pts[(size_t) i]); seg.lineTo (pts[(size_t) i + 1]);
        g.strokePath (seg, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void InkLife::timerCallback()
{
    const double now = artClock()();
    const float dt = lastTick > 0.0 ? (float) juce::jlimit (0.0, 0.25, now - lastTick) : 0.05f;
    lastTick = now; t += dt;
    const float lv = juce::jlimit (0.0f, 1.0f, level() * 1.6f);
    if (! sides.empty())
    {
        if (t >= nextRoom) { for (auto& sd : sides) host.repaint (sd.band().getSmallestIntegerContainer()); computeRoom(); nextRoom = t + 1.0; }
        if (t >= nextBoil)
        {   // the next sketch of the frames, always at the same tempo
            ++boil; nextBoil += kSketchTempo; if (nextBoil < t) nextBoil = t + kSketchTempo;
            for (auto& sd : sides) host.repaint (sd.band().getSmallestIntegerContainer());
        }
    }
    // new glitches: a few per second at rest, more with the sound
    const float rate = 3.5f + 9.0f * lv;
    for (float k = rate * dt; k > 0.0f; k -= 1.0f) if (rng.nextFloat() < k) spawn();
    for (auto it = glitches.begin(); it != glitches.end();)
    {
        auto before = it->area();
        it->age += dt;
        if (it->age >= it->life) { host.repaint (before.getSmallestIntegerContainer()); it = glitches.erase (it); continue; }
        if (it->kind != 2 && rng.nextFloat() < 0.35f)
        {   // stutter: the slices jump
            for (int i = 0; i < it->slices; ++i) it->dx[(size_t) i] += (rng.nextFloat() - 0.5f) * 14.0f;
            if (! free (it->area())) for (int i = 0; i < it->slices; ++i) it->dx[(size_t) i] *= 0.3f;
            host.repaint (before.getUnion (it->area()).getSmallestIntegerContainer());
        }
        ++it;
    }
    // the numbers: single values flicker, now and then a run of lines is rewritten from top to bottom
    const int bot = bottom();
    auto repaintRow = [this] (int c, int r)
    {
        host.repaint (juce::Rectangle<float> (colX[c] - 1.0f, numTop + numStep * (float) r - 7.5f, 24.0f, 9.5f).getSmallestIntegerContainer());
    };
    for (int c = 0; c < 2; ++c)
        for (int r = 0; r < (int) cols[(size_t) c].size(); ++r)
        {
            auto& row = cols[(size_t) c][(size_t) r];
            if (numTop + numStep * (float) r > (float) bot - 3.0f) break;
            const bool flashing = row.flash > 0.0f;
            row.flash = juce::jmax (0.0f, row.flash - dt / 0.45f);
            if (rng.nextFloat() < 0.6f * dt) { row.v = (juce::uint16) rng.nextInt (65536); row.flash = rng.nextFloat() < 0.25f ? 1.0f : 0.0f; repaintRow (c, r); }
            else if (flashing) repaintRow (c, r);
        }
    if (burstLeft == 0 && t >= nextBurst)
    {
        burstCol = rng.nextInt (2); burstRow = rng.nextInt ((int) cols[(size_t) burstCol].size()); burstLeft = 4 + rng.nextInt (12);
        nextBurst = t + 1.2 + 2.8 * rng.nextFloat() - 0.8 * lv;
    }
    if (burstLeft > 0 && t >= burstNext)
    {
        if (burstRow < (int) cols[(size_t) burstCol].size())
        {
            cols[(size_t) burstCol][(size_t) burstRow] = { (juce::uint16) rng.nextInt (65536), 1.0f };
            repaintRow (burstCol, burstRow);
        }
        ++burstRow; --burstLeft; burstNext = t + 0.045;
    }
}

void InkLife::paint (juce::Graphics& g, const juce::Image& bg, bool night)
{
    if (! bg.isValid()) return;
    if (analysedFor != bg.getPixelData()) analyse (bg);
    const auto clip = g.getClipBounds().toFloat();
    const float k = bgScale;
    {
        const auto frameInk = night ? juce::Colour (0xffe2e6e8) : juce::Colour (0xff121412);
        for (auto& sd : sides) if (sd.band().intersects (clip)) drawSide (g, sd, frameInk);
    }
    auto copy = [&] (juce::Rectangle<float> dst, juce::Rectangle<float> src)
    {
        g.drawImage (bg, dst.getX(), dst.getY(), dst.getWidth(), dst.getHeight(),
                     juce::roundToInt (src.getX() * k), juce::roundToInt (src.getY() * k), juce::jmax (1, juce::roundToInt (src.getWidth() * k)), juce::jmax (1, juce::roundToInt (src.getHeight() * k)));
    };
    for (auto& gl : glitches)
    {
        if (! gl.area().intersects (clip)) continue;
        if (gl.kind == 2)
        {   // one row of grass pulled down into a streak that fades out
            const int n = 6;
            for (int i = 0; i < n; ++i)
            {
                const float y0 = gl.dst.getY() + gl.dst.getHeight() * (float) i / (float) n;
                g.setOpacity (0.92f * (1.0f - (float) i / (float) n) * juce::jmin (1.0f, 4.0f * (1.0f - gl.age / gl.life)));
                copy ({ gl.dst.getX(), y0, gl.dst.getWidth(), gl.dst.getHeight() / (float) n + 0.5f }, gl.src);
            }
            g.setOpacity (1.0f);
            continue;
        }
        for (int i = 0; i < gl.slices; ++i)
        {   // each slice: the same strip of the source, moved sideways
            const float a = gl.cut[(size_t) i], b = i + 1 < gl.slices ? gl.cut[(size_t) i + 1] : 1.0f;
            const float y0 = gl.dst.getY() + gl.dst.getHeight() * a, hh = juce::jmax (1.0f, gl.dst.getHeight() * (b - a));
            const float sy = gl.src.getY() + gl.src.getHeight() * a;
            copy ({ gl.dst.getX() + gl.dx[(size_t) i], y0, gl.dst.getWidth(), hh }, { gl.src.getX(), sy, gl.src.getWidth(), hh });
        }
    }
    // the hex columns at the edges
    const auto ink = night ? juce::Colour (0xffe8e8e4) : juce::Colour (0xff181a18);
    const auto lime = juce::Colour (0xff6ebe28);
    g.setFont (DroneLookAndFeel::font (7.6f, false).withExtraKerningFactor (0.0f));
    const int bot = bottom();
    for (int c = 0; c < 2; ++c)
    {
        if (colX[c] > clip.getRight() || colX[c] + 24.0f < clip.getX()) continue;
        for (int r = 0; r < (int) cols[(size_t) c].size(); ++r)
        {
            const float y = numTop + numStep * (float) r;
            if (y > (float) bot - 3.0f) break;
            if (y + 2.0f < clip.getY() || y - 8.0f > clip.getBottom()) continue;
            const auto& row = cols[(size_t) c][(size_t) r];
            g.setColour (ink.withAlpha (0.55f).interpolatedWith (lime, row.flash));
            g.drawSingleLineText (juce::String::toHexString ((int) row.v).paddedLeft ('0', 4), juce::roundToInt (colX[c]), juce::roundToInt (y));
        }
    }
}
} // namespace drone
