#include "Series.h"
#if DRONE_SERIES_ASSETS
 #include "SeriesData.h"
#endif

namespace drone
{
#if DRONE_SERIES_ASSETS
static const char* resource (const juce::String& file, int& size)
{
    // BinaryData names: "ink_synth_day.jpg" -> "ink_synth_day_jpg"
    return SeriesData::getNamedResource (file.replaceCharacter ('.', '_').removeCharacters ("-").toRawUTF8(), size);
}
#endif

juce::Image seriesImage (const juce::String& name)
{
#if DRONE_SERIES_ASSETS
    // never destroyed on purpose: at unload the host may already have torn down what an image or a type face
    // needs to release itself (macOS: "mutex lock failed" at exit)
    static auto& cache = *new std::map<juce::String, juce::Image>();
    auto& img = cache[name];
    if (img.isNull())
    {
        int size = 0;
        if (const char* data = resource (name + ".jpg", size))
            img = juce::ImageFileFormat::loadFrom (data, (size_t) size);
    }
    return img;
#else
    juce::ignoreUnused (name);
    return {};
#endif
}

juce::Typeface::Ptr seriesTypeface (bool serif, bool bold, bool italic)
{
#if DRONE_SERIES_ASSETS
    static auto& cache = *new std::map<juce::String, juce::Typeface::Ptr>();   // never destroyed, see above
    const juce::String file = serif ? (italic ? "Cardo-Italic.ttf" : (bold ? "Cardo-Bold.ttf" : "Cardo-Regular.ttf"))
                                    : (bold ? "Inter-Bold.otf" : "Inter-Medium.otf");
    auto& tf = cache[file];
    if (tf == nullptr)
    {
        int size = 0;
        if (const char* data = resource (file, size))
            tf = juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }
    return tf;
#else
    juce::ignoreUnused (serif, bold, italic);
    return nullptr;
#endif
}
} // namespace drone
