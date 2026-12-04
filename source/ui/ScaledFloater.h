#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

// Floaters whose panels are laid out at one size (Knob Floater, Mutator, Keyboard) are made
// resizable by scaling them whole: dragging the corner makes the window smaller or bigger and
// everything in it with it, knobs and text alike, in proportion. Only the corner drags, and the
// height follows the width, so the panel never stretches.
class ScaledFloaterContent : public juce::Component, private juce::ComponentListener
{
public:
    explicit ScaledFloaterContent(juce::Component& panelToScale) : panel(panelToScale)
    {
        addAndMakeVisible(panel);
        natural = panel.getLocalBounds();
        panel.addComponentListener(this);
        setSize(natural.getWidth(), natural.getHeight());
    }
    ~ScaledFloaterContent() override { panel.removeComponentListener(this); }

    float getScale() const { return scale; }
    juce::Rectangle<int> naturalSize() const { return natural; }

    // The content's height for a width, keeping the panel's proportions
    int heightForWidth(int w) const
    {
        return natural.getWidth() > 0 ? juce::roundToInt(static_cast<float>(w) * natural.getHeight() / natural.getWidth())
                                      : natural.getHeight();
    }

    void resized() override
    {
        if (natural.getWidth() <= 0) return;
        scale = static_cast<float>(getWidth()) / static_cast<float>(natural.getWidth());
        panel.setTransform(juce::AffineTransform::scale(scale));
    }

private:
    // The panel resized itself (its own layout changed): keep the scale, take the new proportions
    void componentMovedOrResized(juce::Component&, bool, bool wasResized) override
    {
        if (!wasResized || panel.getPosition() != juce::Point<int>()) return;
        const auto now = panel.getLocalBounds();
        if (now == natural) return;
        natural = now;
        setSize(juce::roundToInt(natural.getWidth() * scale), juce::roundToInt(natural.getHeight() * scale));
    }

    juce::Component& panel;
    juce::Rectangle<int> natural;
    float scale = 1.0f;
};

// The window side: a corner to drag, and limits from 60% to 150% of the panel's own size
class ScaledFloaterConstrainer : public juce::ComponentBoundsConstrainer
{
public:
    ScaledFloaterConstrainer(ScaledFloaterContent& c, std::function<juce::BorderSize<int>()> frame)
        : content(c), frameOf(std::move(frame)) {}

    void checkBounds(juce::Rectangle<int>& bounds, const juce::Rectangle<int>& previous, const juce::Rectangle<int>& limits,
                     bool top, bool left, bool bottom, bool right) override
    {
        const auto f = frameOf();
        const int naturalW = content.naturalSize().getWidth();
        const int w = juce::jlimit(juce::roundToInt(naturalW * 0.6f), juce::roundToInt(naturalW * 1.5f),
                                   bounds.getWidth() - f.getLeftAndRight()) + f.getLeftAndRight();
        bounds.setSize(w, content.heightForWidth(w - f.getLeftAndRight()) + f.getTopAndBottom());
        juce::ComponentBoundsConstrainer::checkBounds(bounds, previous, limits, top, left, bottom, right);
    }

private:
    ScaledFloaterContent& content;
    std::function<juce::BorderSize<int>()> frameOf;
};

// Sets a DocumentWindow up for it: the scaled content, the corner, the constrainer
template <typename Window>
void makeScaledFloater(Window& window, ScaledFloaterContent& content, ScaledFloaterConstrainer& constrainer)
{
    window.setContentNonOwned(&content, true);
    window.setResizable(true, true);   // the corner only: the height follows the width
    window.setConstrainer(&constrainer);
}

// Puts a scaled floater at a given fraction of its panel's own size (snapshots, and a size to restore)
template <typename Window>
void scaleFloaterTo(Window& window, ScaledFloaterContent& content, float factor)
{
    const auto f = window.getContentComponentBorder();
    const int w = juce::roundToInt(content.naturalSize().getWidth() * factor);
    window.setSize(w + f.getLeftAndRight(), content.heightForWidth(w) + f.getTopAndBottom());
}
