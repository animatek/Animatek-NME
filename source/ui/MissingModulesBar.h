#pragma once

#include "AppLookAndFeel.h"
#include "AppTheme.h"
#include <functional>

/** The notice over a patch that uses modules its synth's OS has not got (G1-Mods modules, and a
    synth on Clavia's OS): how many there are, that the patch will not be sent, and which they are.
    Not there at all when nothing is missing. */
class MissingModulesBar : public juce::Component
{
public:
    std::function<void()> onHeightChanged;

    MissingModulesBar()
    {
        which.onClick = [this]
        {
            open = !open;
            which.setButtonText(open ? "Hide" : "Show which");
            if (onHeightChanged) onHeightChanged();
            repaint();
        };
        addAndMakeVisible(which);
        setVisible(false);
    }

    /** Each area's missing modules, by name, one entry a module. */
    void setMissing(const juce::StringArray& poly, const juce::StringArray& common)
    {
        if (poly == polyNames && common == commonNames)
            return;
        polyNames = poly;
        commonNames = common;
        setVisible(count() > 0);
        if (onHeightChanged) onHeightChanged();
        repaint();
    }

    int count() const { return polyNames.size() + commonNames.size(); }
    bool isOpen() const { return open; }

    juce::String notice() const
    {
        const int n = count();
        return "This patch uses " + juce::String(n) + " G1-Mods module" + (n == 1 ? "" : "s")
             + " that this synth does not have. You can see it and edit it, but it will not be sent.";
    }

    juce::String list() const
    {
        juce::StringArray lines;
        if (!polyNames.isEmpty())   lines.add("Poly area: " + counted(polyNames));
        if (!commonNames.isEmpty()) lines.add("Common area: " + counted(commonNames));
        return lines.joinIntoString("\n");
    }

    int heightFor(int width) const
    {
        if (count() == 0)
            return 0;
        juce::TextLayout t;
        t.createLayout(text(), static_cast<float>(textWidth(width)));
        return juce::jmax(buttonHeight, static_cast<int>(std::ceil(t.getHeight()))) + 2 * margin;
    }

    void resized() override
    {
        which.setBounds(getWidth() - margin - buttonWidth, margin, buttonWidth, buttonHeight);
    }

    void paint(juce::Graphics& g) override
    {
        const auto& p = AppTheme::palette();
        g.fillAll(p.backgroundElevated);
        g.setColour(amber);
        g.fillRect(0, 0, 3, getHeight());
        g.setColour(p.borderColor);
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));

        juce::TextLayout t;
        t.createLayout(text(), static_cast<float>(textWidth(getWidth())));
        const float y = juce::jmax(static_cast<float>(margin), (static_cast<float>(getHeight()) - t.getHeight()) * 0.5f);
        t.draw(g, { static_cast<float>(left), y, static_cast<float>(textWidth(getWidth())), t.getHeight() });
    }

    inline static const juce::Colour amber { 0xfffd9a00 };

private:
    static constexpr int margin = 6, left = 14, buttonWidth = 92, buttonHeight = 24;
    static int textWidth(int width) { return juce::jmax(80, width - left - buttonWidth - 3 * margin); }

    // "Reverb x2, Swarm": each name once, in the order they come
    static juce::String counted(const juce::StringArray& names)
    {
        juce::StringArray once(names), out;
        once.removeDuplicates(false);
        for (const auto& name : once)
        {
            int n = 0;
            for (const auto& other : names)
                n += other == name;
            out.add(n > 1 ? name + " x" + juce::String(n) : name);
        }
        return out.joinIntoString(", ");
    }

    juce::AttributedString text() const
    {
        const auto& p = AppTheme::palette();
        juce::AttributedString s;
        s.setWordWrap(juce::AttributedString::byWord);
        s.append(notice(), juce::Font(AppTheme::uiFont(14.0f)), p.textPrimary);
        if (open)
            s.append("\n" + list(), juce::Font(AppTheme::uiFont(13.0f)), p.textSecondary);
        return s;
    }

    juce::StringArray polyNames, commonNames;
    bool open = false;
    juce::TextButton which { "Show which" };
};
