#include "ShortcutsDialog.h"
#include "ShortcutTable.h"

// Built from ui/ShortcutTable (#110), the table the keys themselves are read from, so what
// this window says is what the keys do.
const std::vector<ShortcutsDialog::Group>& ShortcutsDialog::groups()
{
    static const std::vector<Group> g = []
    {
        std::vector<Group> out;
        for (const auto& group : Shortcuts::groups())
        {
            Group shown { group.name, group.note != nullptr ? juce::String (group.note) : juce::String(), {} };
            for (const auto& e : Shortcuts::entries())
                if (juce::String (e.group) == group.name && e.label != nullptr)
                    shown.entries.push_back ({ Shortcuts::windowText (e), e.label });
            out.push_back (std::move (shown));
        }
        return out;
    }();
    return g;
}

namespace
{
constexpr int kRowH = 44, kHeadingH = 40, kPad = 32;

// "Ctrl+Shift+Z, Ctrl+Y" is two ways to do it: one key cap each
juce::StringArray alternatives (const juce::String& keys)
{
    juce::StringArray out;
    out.addTokens (keys, ",", "");
    out.trim();
    out.removeEmptyStrings();
    return out;
}
}

// ─── the list ────────────────────────────────────────────────────────────────

int ShortcutsDialog::List::heightOf (const Line& l)
{
    switch (l.kind)
    {
        case Line::Heading:  return kHeadingH;
        case Line::Note:     return 64;
        default:             return kRowH;
    }
}

int ShortcutsDialog::List::totalHeight() const
{
    int h = 12;
    for (const auto& l : lines) h += heightOf (l);
    return h + 12;
}

void ShortcutsDialog::List::paint (juce::Graphics& g)
{
    const auto& pal = AppTheme::palette();
    int y = 12;
    const int w = getWidth();
    for (const auto& l : lines)
    {
        const int h = heightOf (l);
        const juce::Rectangle<int> r (0, y, w, h);
        if (l.kind == Line::Heading)
        {
            g.setColour (pal.textMuted);
            g.setFont (juce::Font (AppTheme::uiFont (12.5f)).boldened());
            g.drawText (l.a.toUpperCase(), r.withTrimmedTop (12), juce::Justification::centredLeft, false);
        }
        else if (l.kind == Line::Note)
        {
            g.setColour (pal.textMuted);
            g.setFont (juce::Font (AppTheme::uiFont (12.5f)));
            g.drawFittedText (l.a, r.withTrimmedTop (6).withTrimmedBottom (8), juce::Justification::topLeft, 3, 1.0f);
        }
        else
        {
            g.setColour (pal.borderColor.withAlpha (0.5f));
            g.fillRect (r.getX(), r.getBottom() - 1, r.getWidth(), 1);

            // The keys, right-aligned, one cap per alternative
            const auto font = juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
            auto alts = alternatives (l.a);
            int x = r.getRight();
            for (int i = alts.size(); --i >= 0;)
            {
                const int tw = static_cast<int> (std::ceil (font.getStringWidthFloat (alts[i]))) + 26;
                const auto cap = juce::Rectangle<float> (static_cast<float> (x - tw), static_cast<float> (r.getCentreY()) - 13.0f, static_cast<float> (tw), 26.0f);
                g.setColour (pal.inputBackground);
                g.fillRoundedRectangle (cap, 6.0f);
                g.setColour (pal.borderColor);
                g.drawRoundedRectangle (cap.reduced (0.5f), 6.0f, 1.0f);
                g.setColour (pal.textPrimary);
                g.setFont (font);
                g.drawText (alts[i], cap.toNearestInt(), juce::Justification::centred, false);
                x -= tw + 8;
            }
            g.setColour (pal.textPrimary);
            g.setFont (juce::Font (AppTheme::uiFont (14.0f)));
            g.drawText (l.b, r.getX(), r.getY(), x - r.getX() - 12, r.getHeight() - 1, juce::Justification::centredLeft, true);
        }
        y += h;
    }
}

// ─── the dialog ──────────────────────────────────────────────────────────────

ShortcutsDialog::ShortcutsDialog()
{
    setOpaque (true);
    setWantsKeyboardFocus (true);

    closeButton.onClick = [this] { close(); };
    addAndMakeVisible (closeButton);

    const auto& pal = AppTheme::palette();
    filter.setFont (juce::Font (AppTheme::uiFont (14.0f)));
    filter.setJustification (juce::Justification::centredLeft);
    filter.setIndents (14, 0);
    filter.setTextToShowWhenEmpty ("Filter shortcuts...", pal.textMuted);
    filter.setColour (juce::TextEditor::backgroundColourId, pal.inputBackground);
    filter.setColour (juce::TextEditor::textColourId, pal.textPrimary);
    filter.setColour (juce::TextEditor::outlineColourId, pal.borderColor);
    filter.setColour (juce::TextEditor::focusedOutlineColourId, pal.accentActive);
    filter.onTextChange = [this] { rebuildLines(); };
    filter.onEscapeKey  = [this] { if (filter.getText().isNotEmpty()) filter.setText ({}); else close(); };
    addAndMakeVisible (filter);

    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    rebuildLines();
    setSize (dialogW, dialogH);
}

juce::Rectangle<int> ShortcutsDialog::groupButtonBounds (int index) const
{
    return { 8, titleBarH + 14 + index * 42, sidebarW - 16, 38 };
}

void ShortcutsDialog::showGroup (int index)
{
    group = juce::jlimit (0, static_cast<int> (groups().size()) - 1, index);
    filter.setText ({}, juce::dontSendNotification);
    rebuildLines();
    viewport.setViewPosition (0, 0);
    repaint();
}

void ShortcutsDialog::rebuildLines()
{
    list.lines.clear();
    const auto text = filter.getText().trim();
    if (text.isEmpty())
    {
        const auto& g = groups()[static_cast<size_t> (group)];
        if (g.note.isNotEmpty()) list.lines.push_back ({ Line::Note, g.note, {} });
        for (const auto& e : g.entries) list.lines.push_back ({ Line::Shortcut, e.keys, e.action });
    }
    else
    {
        // A search goes through every group, under the name of each one that has a match
        for (const auto& g : groups())
        {
            std::vector<Line> found;
            for (const auto& e : g.entries)
                if (e.action.containsIgnoreCase (text) || e.keys.containsIgnoreCase (text))
                    found.push_back ({ Line::Shortcut, e.keys, e.action });
            if (found.empty()) continue;
            list.lines.push_back ({ Line::Heading, g.name, {} });
            list.lines.insert (list.lines.end(), found.begin(), found.end());
        }
        if (list.lines.empty())
            list.lines.push_back ({ Line::Note, "No shortcut matches \"" + text + "\".", {} });
    }
    list.setSize (juce::jmax (1, viewport.getWidth() - viewport.getScrollBarThickness()), list.totalHeight());
    list.repaint();
    repaint();
}

void ShortcutsDialog::resized()
{
    closeButton.setBounds (getWidth() - 36, 6, 28, 28);
    const int x0 = sidebarW + kPad, cw = getWidth() - x0 - kPad;
    filter.setBounds (x0, titleBarH + 20, cw, 38);
    viewport.setBounds (x0, titleBarH + 72, cw + 8, getHeight() - titleBarH - 72 - 12);
    list.setSize (juce::jmax (1, viewport.getWidth() - viewport.getScrollBarThickness()), list.totalHeight());
}

void ShortcutsDialog::paint (juce::Graphics& g)
{
    const auto& pal = AppTheme::palette();
    g.fillAll (pal.backgroundMain);

    g.setColour (pal.textPrimary);
    g.setFont (juce::Font (AppTheme::uiFont (15.0f)).boldened());
    g.drawText ("Keyboard Shortcuts", 18, 0, getWidth() - 60, titleBarH, juce::Justification::centredLeft);
    g.setColour (pal.borderColor);
    g.fillRect (0, titleBarH - 1, getWidth(), 1);

    g.setColour (pal.backgroundPanel);
    g.fillRect (0, titleBarH, sidebarW, getHeight() - titleBarH);
    g.setColour (pal.borderColor);
    g.fillRect (sidebarW - 1, titleBarH, 1, getHeight() - titleBarH);

    const bool searching = filter.getText().trim().isNotEmpty();
    for (int i = 0; i < static_cast<int> (groups().size()); ++i)
    {
        const auto r = groupButtonBounds (i).toFloat();
        const bool on = (i == group) && ! searching;
        if (on)
        {
            g.setColour (pal.buttonBackground);
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (pal.accentActive);
            g.fillRoundedRectangle (r.getX(), r.getY() + 8.0f, 3.0f, r.getHeight() - 16.0f, 1.5f);
        }
        g.setColour (on ? pal.textPrimary : pal.textSecondary);
        g.setFont (juce::Font (AppTheme::uiFont (14.0f).withStyle (on ? "Bold" : "Regular")));
        g.drawText (groups()[static_cast<size_t> (i)].name, r.toNearestInt().withTrimmedLeft (18), juce::Justification::centredLeft, false);
    }
}

bool ShortcutsDialog::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}

void ShortcutsDialog::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < static_cast<int> (groups().size()); ++i)
        if (groupButtonBounds (i).contains (e.getPosition())) { showGroup (i); return; }

    // Only a press on the title bar drags the window
    draggingWindow = e.getPosition().getY() < titleBarH;
    if (draggingWindow)
        dragger.startDraggingComponent (this, e);
}

void ShortcutsDialog::mouseDrag (const juce::MouseEvent& e)
{
    if (draggingWindow)
        dragger.dragComponent (this, e, nullptr);
}

void ShortcutsDialog::close()
{
    removeFromDesktop();
    delete this;
}

ShortcutsDialog* ShortcutsDialog::show (juce::Component* parent)
{
    auto* dlg = new ShortcutsDialog();
    if (parent != nullptr)
    {
        auto* top = parent->getTopLevelComponent();
        auto screen = top->localAreaToGlobal (top->getLocalBounds());
        dlg->setTopLeftPosition (screen.getX() + (screen.getWidth()  - dlg->getWidth())  / 2,
                                 screen.getY() + (screen.getHeight() - dlg->getHeight()) / 2);
    }
    dlg->addToDesktop (juce::ComponentPeer::windowHasDropShadow);
    dlg->setVisible (true);
    dlg->toFront (true);
    dlg->grabKeyboardFocus();
    return dlg;
}
