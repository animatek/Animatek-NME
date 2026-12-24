#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <tuple>

// The canvas's texts, each laid out once. That takes JUCE a quarter of a millisecond, and it only
// remembers the last 128: with more different ones than that in view, every repaint laid them all
// out again (123 ms a frame with a module of each type). One for all the canvases of the program.
class CanvasText
{
public:
    // Graphics::drawText, in the font g has.
    void draw(juce::Graphics& g, const juce::String& text, int x, int y, int w, int h,
              juce::Justification justification, bool ellipsis)
    {
        put(g, x, y, keyFor(g.getCurrentFont(), text, w, h, justification, ellipsis ? kEllipsis : kCut));
    }

    // On one line, squeezed to fit, down to minScale; from there on it is cut.
    void drawSqueezed(juce::Graphics& g, const juce::String& text, int x, int y, int w, int h,
                      juce::Justification justification, float minScale)
    {
        put(g, x, y, keyFor(g.getCurrentFont(), text, w, h, justification, minScale));
    }

    float widthOf(const juce::Font& font, const juce::String& text)
    {
        return widths.get(keyFor(font, text, 0, 0, juce::Justification::left, kCut),
                          [&](const Key&) { return font.getStringWidthFloat(text); });
    }

    // The default typeface is another one: the texts are kept by its name, which has not changed.
    void clear()
    {
        texts.clear();
        widths.clear();
    }

private:
    static constexpr float kCut = 0.0f, kEllipsis = -1.0f;   // or the scale it can be squeezed to

    struct Key
    {
        juce::String text, typeface;
        float size;
        int style, w, h, justification;
        float fit;

        auto tie() const { return std::tie(w, h, size, style, justification, fit, text, typeface); }
        bool operator<(const Key& other) const { return tie() < other.tie(); }
    };

    static Key keyFor(const juce::Font& font, const juce::String& text, int w, int h,
                      juce::Justification justification, float fit)
    {
        return { text, font.getTypefaceName(), font.getHeight(), font.getStyleFlags(), w, h, justification.getFlags(), fit };
    }

    void put(juce::Graphics& g, int x, int y, Key&& key)
    {
        if (key.text.isEmpty() || key.w <= 0 || key.h <= 0 || !g.clipRegionIntersects({ x, y, key.w, key.h }))
            return;
        texts.get(std::move(key), [font = g.getCurrentFont()](const Key& k)
        {
            const auto w = static_cast<float>(k.w), h = static_cast<float>(k.h);
            juce::GlyphArrangement a;
            if (k.fit > 0.0f)
            {
                a.addFittedText(font, k.text, 0.0f, 0.0f, w, h, k.justification, 1, k.fit);
                return a;
            }
            a.addCurtailedLineOfText(font, k.text, 0.0f, 0.0f, w, k.fit < 0.0f);
            a.justifyGlyphs(0, a.getNumGlyphs(), 0.0f, 0.0f, w, h, k.justification);
            return a;
        }).draw(g, juce::AffineTransform::translation(static_cast<float>(x), static_cast<float>(y)));
    }

    juce::LruCache<Key, juce::GlyphArrangement, 2048> texts;
    juce::LruCache<Key, float, 512> widths;
};
