#include "ShortcutsDialog.h"
#include "AppLookAndFeel.h"

// Built from ui/ShortcutTable (#110), the table the keys themselves are read from, so what
// this window says is what the keys do; and the place where people change them.

namespace
{
constexpr int kRowH = 44, kHeadingH = 40, kPad = 32, kResetW = 28;

juce::Font capFont()
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
}

// "Ctrl+Shift+Z, Ctrl+Y" is two ways to do it: one key cap each. Split on ", " and not on the
// comma alone, which is a key itself ("Ctrl+,", Editor Options).
juce::StringArray alternatives (const juce::String& keys)
{
    juce::StringArray out;
    auto rest = keys;
    for (int at = rest.indexOf (", "); at >= 0; at = rest.indexOf (", "))
    {
        out.add (rest.substring (0, at));
        rest = rest.substring (at + 2);
    }
    out.add (rest);
    out.trim();
    out.removeEmptyStrings();
    return out;
}

const juce::String learningText ("Press a key...");

// A circular arrow: put it back as it was
void drawResetArrow (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    const auto centre = r.getCentre();
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.28f;
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, rad, rad, 0.0f,
                       juce::MathConstants<float>::pi * 0.35f, juce::MathConstants<float>::twoPi * 0.95f, true);
    g.setColour (c);
    g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // The arrowhead, at the start of the arc (top, pointing right)
    const auto tip = juce::Point<float> (centre.x + rad * std::sin (juce::MathConstants<float>::pi * 0.35f),
                                         centre.y - rad * std::cos (juce::MathConstants<float>::pi * 0.35f));
    juce::Path head;
    head.addTriangle (tip.translated (-4.0f, -3.5f), tip.translated (-3.5f, 3.5f), tip.translated (2.5f, 0.5f));
    g.fillPath (head);
}
}

// ─── the list ────────────────────────────────────────────────────────────────

int ShortcutsDialog::List::heightOf (const Line& l)
{
    switch (l.kind)
    {
        case Line::Heading:  return kHeadingH;
        case Line::Note:     return 64;
        case Line::Shortcut: return kRowH;
    }
    return kRowH;
}

int ShortcutsDialog::List::totalHeight() const
{
    int h = 12;
    for (const auto& l : lines) h += heightOf (l);
    return h + 12;
}

juce::StringArray ShortcutsDialog::List::capTexts (const Line& l) const
{
    auto alts = alternatives (l.a);
    if (l.action != Action::None && l.action == owner.learning && juce::isPositiveAndBelow (owner.learningCap, alts.size()))
        alts.set (owner.learningCap, learningText);
    return alts;
}

ShortcutsDialog::List::Layout ShortcutsDialog::List::layoutOf (const Line& l, juce::Rectangle<int> r) const
{
    Layout out;
    const auto font = capFont();
    // The reset arrow's place is kept whether it shows or not, so the caps do not jump
    int x = r.getRight() - kResetW;
    out.reset = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (r.getCentreY()) - 13.0f,
                                        static_cast<float> (kResetW), 26.0f);
    x -= 6;
    const auto alts = capTexts (l);
    out.caps.resize (static_cast<size_t> (alts.size()));
    for (int i = alts.size(); --i >= 0;)
    {
        const int tw = static_cast<int> (std::ceil (font.getStringWidthFloat (alts[i]))) + 26;
        out.caps[static_cast<size_t> (i)] = juce::Rectangle<float> (static_cast<float> (x - tw), static_cast<float> (r.getCentreY()) - 13.0f,
                                                                     static_cast<float> (tw), 26.0f);
        x -= tw + 8;
    }
    out.textRight = x;
    return out;
}

int ShortcutsDialog::List::lineAt (juce::Point<int> p, juce::Rectangle<int>& row) const
{
    int y = 12;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        const int h = heightOf (lines[i]);
        if (p.y >= y && p.y < y + h)
        {
            row = { 0, y, getWidth(), h };
            return static_cast<int> (i);
        }
        y += h;
    }
    return -1;
}

void ShortcutsDialog::List::mouseMove (const juce::MouseEvent& e)
{
    int line = -1, cap = -1;
    bool reset = false;
    juce::Rectangle<int> row;
    const int i = lineAt (e.getPosition(), row);
    if (i >= 0 && lines[static_cast<size_t> (i)].editable)
    {
        const auto& l = lines[static_cast<size_t> (i)];
        const auto lay = layoutOf (l, row);
        const auto p = e.position;
        for (size_t c = 0; c < lay.caps.size(); ++c)
            if (lay.caps[c].contains (p)) { line = i; cap = static_cast<int> (c); }
        if (l.custom && lay.reset.contains (p)) { line = i; reset = true; }
    }
    if (line != hoverLine || cap != hoverCap || reset != hoverReset)
    {
        hoverLine = line; hoverCap = cap; hoverReset = reset;
        setMouseCursor (line >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ShortcutsDialog::List::mouseExit (const juce::MouseEvent&)
{
    hoverLine = hoverCap = -1;
    hoverReset = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint();
}

void ShortcutsDialog::List::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e);
    if (hoverLine < 0)
    {
        owner.stopLearning();
        return;
    }
    const auto& l = lines[static_cast<size_t> (hoverLine)];
    if (hoverReset)
    {
        const auto action = l.action;
        owner.stopLearning();
        Shortcuts::resetKeys (action);
        owner.keysChanged (juce::String (Shortcuts::find (action)->label) + ": back to "
                           + Shortcuts::windowText (*Shortcuts::find (action)) + ".");
        return;
    }
    if (hoverCap >= 0)
        owner.startLearning (l.action, hoverCap);
}

void ShortcutsDialog::List::paint (juce::Graphics& g)
{
    const auto& pal = AppTheme::palette();
    int y = 12;
    const int w = getWidth();
    for (size_t li = 0; li < lines.size(); ++li)
    {
        const auto& l = lines[li];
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
            const auto lay = layoutOf (l, r);
            const auto alts = capTexts (l);
            const bool learningHere = l.action != Action::None && l.action == owner.learning;
            for (int i = 0; i < alts.size(); ++i)
            {
                const auto cap = lay.caps[static_cast<size_t> (i)];
                const bool hot = static_cast<int> (li) == hoverLine && i == hoverCap;
                const bool listening = learningHere && i == owner.learningCap;
                // A key cap: no fill, a thin outline (AppLookAndFeel); a wash while it listens or is under the mouse
                if (listening || hot)
                    AppLookAndFeel::wash (g, cap, listening ? pal.accentActive : pal.textPrimary, listening ? 0.18f : 0.05f);
                AppLookAndFeel::drawOutline (g, cap, listening || hot ? pal.accentActive
                                                                       : AppLookAndFeel::outlineColour (true, false),
                                             listening ? 1.5f : 1.0f);
                // A row that cannot change says so by being quieter
                g.setColour (listening ? pal.accentActive : l.editable ? pal.textPrimary : pal.textSecondary);
                g.setFont (capFont());
                g.drawText (alts[i], cap.toNearestInt(), juce::Justification::centred, false);
            }
            if (l.custom)
            {
                const bool hot = static_cast<int> (li) == hoverLine && hoverReset;
                drawResetArrow (g, lay.reset, hot ? pal.accentActive : pal.textMuted);
            }

            g.setColour (pal.textPrimary);
            g.setFont (juce::Font (AppTheme::uiFont (14.0f)));
            g.drawText (l.b, r.getX(), r.getY(), lay.textRight - r.getX() - 12, r.getHeight() - 1,
                        juce::Justification::centredLeft, true);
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
    filter.onTextChange = [this] { stopLearning(); rebuildLines(); };
    filter.onEscapeKey  = [this] { if (filter.getText().isNotEmpty()) filter.setText ({}); else close(); };
    addAndMakeVisible (filter);

    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    swapButton.onClick   = [this] { applyPending(); };
    cancelButton.onClick = [this] { pending = {}; say ({}); };
    addChildComponent (swapButton);
    addChildComponent (cancelButton);

    rebuildLines();
    setSize (dialogW, dialogH);
}

juce::Rectangle<int> ShortcutsDialog::groupButtonBounds (int index) const
{
    return { 8, titleBarH + 14 + index * 42, sidebarW - 16, 38 };
}

juce::Rectangle<int> ShortcutsDialog::restoreButtonBounds() const
{
    return { 8, getHeight() - footerH + 7, sidebarW - 16, 38 };
}

void ShortcutsDialog::showGroup (int index)
{
    stopLearning();
    group = juce::jlimit (0, static_cast<int> (Shortcuts::groups().size()) - 1, index);
    filter.setText ({}, juce::dontSendNotification);
    rebuildLines();
    viewport.setViewPosition (0, 0);
    repaint();
}

void ShortcutsDialog::rebuildLines()
{
    auto lineOf = [] (const Shortcuts::Entry& e)
    {
        Line l { Line::Shortcut, Shortcuts::windowText (e), e.label };
        l.action   = e.action;
        l.editable = e.action != Action::None && ! e.fixed;
        l.custom   = Shortcuts::isCustom (e.action);
        return l;
    };

    list.lines.clear();
    const auto text = filter.getText().trim();
    const auto& groups = Shortcuts::groups();
    if (text.isEmpty())
    {
        const auto& g = groups[static_cast<size_t> (group)];
        if (g.note != nullptr) list.lines.push_back ({ Line::Note, g.note, {} });
        for (const auto& e : Shortcuts::entries())
            if (juce::String (e.group) == g.name && e.label != nullptr)
                list.lines.push_back (lineOf (e));
    }
    else
    {
        // A search goes through every group, under the name of each one that has a match
        for (const auto& g : groups)
        {
            std::vector<Line> found;
            for (const auto& e : Shortcuts::entries())
            {
                if (juce::String (e.group) != g.name || e.label == nullptr)
                    continue;
                auto l = lineOf (e);
                if (l.b.containsIgnoreCase (text) || l.a.containsIgnoreCase (text))
                    found.push_back (std::move (l));
            }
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

// ─── changing a key ──────────────────────────────────────────────────────────

void ShortcutsDialog::startLearning (Action action, int cap)
{
    pending = {};
    learning = action;
    learningCap = cap;
    say ("Press the new key for \"" + juce::String (Shortcuts::find (action)->label) + "\". Esc cancels.");
    grabKeyboardFocus();   // away from the filter: the next key is the one being taught
    list.repaint();
}

void ShortcutsDialog::stopLearning()
{
    if (learning == Action::None)
        return;
    learning = Action::None;
    learningCap = -1;
    say ({});
    list.repaint();
}

void ShortcutsDialog::learn (const juce::KeyPress& press)
{
    const auto action = learning;
    const auto cap = learningCap;
    const auto* entry = Shortcuts::find (action);
    const auto key = Shortcuts::keyFromPress (press);

    // Refused: keep listening, so another key can be tried straight away
    const auto why = Shortcuts::refusal (key, entry->scope);
    if (why.isNotEmpty())
    {
        say (why + ". Try another key, or Esc to cancel.", true);
        return;
    }

    learning = Action::None;
    learningCap = -1;

    const auto holder = Shortcuts::holderOf (key, entry->scope, action);
    if (holder != Action::None)
    {
        // Somebody else's: ask before taking it
        pending = { action, cap, key };
        say (Shortcuts::displayText (key) + " is already \"" + juce::String (Shortcuts::find (holder)->label)
             + "\". Swap them? That one gets "
             + Shortcuts::displayText (Shortcuts::keysOf (action)[static_cast<size_t> (cap)]) + ".", true);
        list.repaint();
        return;
    }

    Shortcuts::setKey (action, static_cast<size_t> (cap), key);
    keysChanged (juce::String (entry->label) + ": " + Shortcuts::displayText (key) + ".");
}

void ShortcutsDialog::applyPending()
{
    const auto p = pending;
    pending = {};
    if (p.action == Action::None)
        return;
    const auto holder = Shortcuts::holderOf (p.key, Shortcuts::find (p.action)->scope, p.action);
    if (Shortcuts::setKey (p.action, static_cast<size_t> (p.cap), p.key))
        keysChanged (juce::String (Shortcuts::find (p.action)->label) + ": " + Shortcuts::displayText (p.key)
                     + (holder != Action::None
                            ? ".  " + juce::String (Shortcuts::find (holder)->label) + ": "
                                  + Shortcuts::windowText (*Shortcuts::find (holder)) + "."
                            : juce::String (".")));
    else
        say ("That key could not be given.", true);
}

void ShortcutsDialog::keysChanged (const juce::String& text)
{
    if (onKeysChanged)
        onKeysChanged();
    rebuildLines();
    say (text);
}

void ShortcutsDialog::say (const juce::String& text, bool warning)
{
    message = text;
    messageIsWarning = warning;
    swapButton.setVisible (pending.action != Action::None);
    cancelButton.setVisible (pending.action != Action::None);
    resized();
    repaint();
}

// ─── layout and painting ─────────────────────────────────────────────────────

void ShortcutsDialog::resized()
{
    closeButton.setBounds (getWidth() - 36, 6, 28, 28);
    const int x0 = sidebarW + kPad, cw = getWidth() - x0 - kPad;
    filter.setBounds (x0, titleBarH + 20, cw, 38);
    viewport.setBounds (x0, titleBarH + 72, cw + 8, getHeight() - titleBarH - 72 - footerH);
    list.setSize (juce::jmax (1, viewport.getWidth() - viewport.getScrollBarThickness()), list.totalHeight());

    const int by = getHeight() - footerH + 10;
    cancelButton.setBounds (getWidth() - kPad - 90, by, 90, 32);
    swapButton.setBounds (cancelButton.getX() - 98, by, 90, 32);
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
    const auto& groups = Shortcuts::groups();
    for (int i = 0; i < static_cast<int> (groups.size()); ++i)
    {
        const auto r = groupButtonBounds (i).toFloat();
        const bool on = (i == group) && ! searching;
        if (on)
        {
            g.setColour (pal.textPrimary.withAlpha (0.06f));   // a wash, not a grey box
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (pal.accentActive);
            g.fillRoundedRectangle (r.getX(), r.getY() + 8.0f, 3.0f, r.getHeight() - 16.0f, 1.5f);
        }
        g.setColour (on ? pal.textPrimary : pal.textSecondary);
        g.setFont (juce::Font (AppTheme::uiFont (14.0f).withStyle (on ? "Bold" : "Regular")));
        g.drawText (groups[static_cast<size_t> (i)].name, r.toNearestInt().withTrimmedLeft (18), juce::Justification::centredLeft, false);
    }

    // Restore Defaults, at the foot of the groups; quiet while nothing has changed
    {
        const auto r = restoreButtonBounds().toFloat();
        const bool any = Shortcuts::anyCustom();
        g.setColour (AppLookAndFeel::outlineColour (any, false));
        g.drawRoundedRectangle (r.reduced (0.5f), AppLookAndFeel::controlRadius, 1.0f);
        g.setColour (any ? pal.textPrimary : pal.textMuted);
        g.setFont (juce::Font (AppTheme::uiFont (13.5f)));
        g.drawText ("Restore Defaults", r.toNearestInt(), juce::Justification::centred, false);
    }

    // The footer: what is going on, or how to change a key
    {
        const int x0 = sidebarW + kPad;
        const int right = swapButton.isVisible() ? swapButton.getX() - 12 : getWidth() - kPad;
        const juce::Rectangle<int> r (x0, getHeight() - footerH, right - x0, footerH);
        g.setColour (pal.borderColor.withAlpha (0.5f));
        g.fillRect (sidebarW, getHeight() - footerH, getWidth() - sidebarW, 1);
        const bool idle = message.isEmpty();
        g.setColour (idle ? pal.textMuted : messageIsWarning ? pal.accentWarning : pal.textPrimary);
        g.setFont (juce::Font (AppTheme::uiFont (13.0f)));
        g.drawFittedText (idle ? juce::String ("Click a key to change it. The arrow beside a changed one puts it back.")
                               : message,
                          r, juce::Justification::centredLeft, 2, 1.0f);
    }
}

bool ShortcutsDialog::keyPressed (const juce::KeyPress& key)
{
    if (learning != Action::None)
    {
        if (key == juce::KeyPress::escapeKey) { stopLearning(); return true; }
        learn (key);
        return true;
    }
    if (pending.action != Action::None && key == juce::KeyPress::escapeKey)
    {
        pending = {};
        say ({});
        return true;
    }
    if (key == juce::KeyPress::escapeKey) { close(); return true; }
    return false;
}

void ShortcutsDialog::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < static_cast<int> (Shortcuts::groups().size()); ++i)
        if (groupButtonBounds (i).contains (e.getPosition())) { showGroup (i); return; }

    if (restoreButtonBounds().contains (e.getPosition()))
    {
        stopLearning();
        pending = {};
        if (Shortcuts::anyCustom())
        {
            Shortcuts::resetAllKeys();
            keysChanged ("Every shortcut is back to its default.");
        }
        return;
    }

    stopLearning();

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
