#include "ModuleIconBar.h"
#include "AppLookAndFeel.h"
#include "AppTheme.h"
#include "ColorScheme.h"
#include "PatchCanvasComponent.h"

// The tabs are labelled the way the original prints them, which is shorter than
// the category names modules.xml uses.
static juce::String tabLabelFor(const juce::String& category)
{
    if (category == "Oscillator") return "Osc";
    if (category == "Envelope")   return "Env";
    if (category == "Control")    return "Ctrl";
    // modules.xml has been spelled both ways: nmedit's original has "Seqencer".
    if (category == "Seqencer" || category == "Sequencer") return "Seq";
    return category;
}

// The order the original lays the tabs out in. Anything modules.xml adds beyond
// this list still appears, after these.
static const juce::StringArray& originalCategoryOrder()
{
    static const juce::StringArray order {
        "In/Out", "Oscillator", "LFO", "Envelope", "Filter",
        "Mixer", "Audio", "Control", "Logic", "Seqencer", "Sequencer"
    };
    return order;
}

// Whatever this editor adds to a patch that the G1 knows nothing about lives
// under its own tab, at the end, so no Clavia category ever gains a member the
// synth would not recognise. Right now that is the text note; anything else of
// ours belongs here too.
static const char* anmeCategory = "ANME";

static juce::Font chipFont()
{
    return juce::Font(AppTheme::uiFont(11.0f));
}

// The chips carry the module's full name, and a handful of words in it cost more
// room than they earn: a whole category has to fit across the window. Every one
// of these reads the same at a glance, and none is a substring of another word
// in modules.xml, nor does any replacement produce a string a later one would
// match, so the order they run in does not matter.
//
// Deliberately NOT abbreviated: Slave, Random, Level, Signal, Portamento. Those
// take a moment to decode, which defeats the point of a bar you glance at. Nor
// is the category's own word dropped when the tab already says it: it would save
// more than everything here put together, but it leaves "Sine Osc" reading
// "Sine" and "ADSR Env" reading "ADSR".
static juce::String chipLabelFor(const juce::String& fullname)
{
    // The Audio area's Quantizer is nothing but that word, so abbreviating it
    // leaves "Quant" standing alone with nothing to lean on, and saves width on
    // the shortest chip in its row, which needed none. (The Amplifier is the
    // other one-word name here and keeps its "Amp": that is what the module has
    // always been called.)
    if (fullname == "Quantizer")
        return fullname;

    // "Center Freq EQ" hid the EqMid from people looking for it (#126). One name
    // everywhere, the original editor's: its module menu says "Parametric Eq" and
    // "Hi and lo shelving eq", and so do these chips and the right-click menu.
    if (fullname == "Center Frequency Equalizer")
        return "Parametric Eq";
    if (fullname == "Hi/Lo Shelving Equalizer")
        return "Hi and lo shelving eq";

    return fullname.replace("Oscillator",  "Osc")
                   .replace("Generator",   "Gen")
                   .replace("Envelope",    "Env")
                   .replace("Sequencer",   "Seq")
                   .replace("Control",     "Ctrl")
                   .replace("Frequency",   "Freq")
                   .replace("Equalizer",   "EQ")
                   .replace("Amplifier",   "Amp")
                   .replace("Amplitude",   "Amp")
                   .replace("Modulator",   "Mod")
                   .replace("Synthesizer", "Synth")
                   .replace("Percussion",  "Perc")
                   .replace("Compressor",  "Comp")
                   .replace("Quantizer",   "Quant")
                   .replace("Attenuator",  "Atten")
                   .replace("Sawtooth",    "Saw")
                   .replace("Triangle",    "Tri")
                   .replace("Multimode",   "Multi");
}

ModuleIconBar::ModuleIconBar()
{
    viewport.setViewedComponent(&strip, false);
    viewport.setScrollBarsShown(false, true, false, true);
    viewport.setScrollBarThickness(8);
    addAndMakeVisible(viewport);
}

void ModuleIconBar::setModuleDescriptions(const ModuleDescriptions* descriptions)
{
    moduleDescs = descriptions;
    rebuildTabs();
}

void ModuleIconBar::rebuildTabs()
{
    categories.clear();
    tabLabels.clear();

    if (moduleDescs != nullptr)
    {
        const auto available = moduleDescs->getCategories();
        for (const auto& c : originalCategoryOrder())
            if (available.contains(c))
                categories.add(c);
        // The G1-Mods modules have no tab of their own: showCategory puts them under their family's
        for (const auto& c : available)
            if (!categories.contains(c) && !ModuleDescriptions::isModsCategory(c))
                categories.add(c);
    }

    categories.add(anmeCategory);

    for (const auto& c : categories)
        tabLabels.add(tabLabelFor(c));

    const bool hadModsRow = std::exchange(modsRow, moduleDescs != nullptr && moduleDescs->areModsShown());

    selectedTab = juce::jlimit(0, juce::jmax(0, categories.size() - 1), selectedTab);
    showCategory(selectedTab);
    if (hadModsRow != modsRow && onPreferredHeightChanged)
        onPreferredHeightChanged();
}

void ModuleIconBar::showCategory(int tabIndex)
{
    if (categories.isEmpty())
    {
        strip.setModules({}, {});
        return;
    }

    selectedTab = juce::jlimit(0, categories.size() - 1, tabIndex);

    if (categories[selectedTab] == anmeCategory)
        strip.setEditorExtras();
    else if (moduleDescs != nullptr)
        strip.setModules(moduleDescs->getModulesInCategory(categories[selectedTab]),
                         moduleDescs->getModsInFamily(categories[selectedTab]));
    else
        strip.setModules({}, {});

    viewport.setViewPosition(0, 0);
    resized();
    repaint();
}

juce::String ModuleIconBar::getSelectedCategory() const
{
    return categories.isEmpty() ? juce::String() : categories[selectedTab];
}

void ModuleIconBar::setSelectedCategory(const juce::String& category)
{
    // One saved when each family had a tab for its mods (NME 0.29) opens the family's
    const int index = categories.indexOf(ModuleDescriptions::familyOf(category));
    if (index >= 0)
        showCategory(index);
}

void ModuleIconBar::resized()
{
    auto area = getLocalBounds();
    auto tabRow = area.removeFromTop(tabRowHeight);

    tabBounds.clear();
    const auto font = chipFont();
    int x = tabRow.getX() + 10;
    for (const auto& label : tabLabels)
    {
        const int w = juce::jmax(34, static_cast<int>(font.getStringWidthFloat(label)) + 24);
        tabBounds.push_back({ x, tabRow.getY(), w, tabRow.getHeight() });
        x += w + 2;
    }

    // Keep the last pixel row for the separator below, or the viewport paints
    // over it and the bar runs straight into the canvas.
    area.removeFromBottom(separatorHeight);

    // ABCD at the left of the chip row, level with the chips; the strip scrolls to its right
    retileBounds = { 10, area.getY() + chipTopGap, 36, chipHeight };
    auto stripArea = area.withTrimmedLeft(retileColW);
    viewport.setBounds(stripArea);
    strip.fitTo(stripArea.getWidth(), stripArea.getHeight());
}

void ModuleIconBar::applyTheme()
{
    repaint();
    strip.repaint();
}

void ModuleIconBar::paint(juce::Graphics& g)
{
    const auto& p = AppTheme::palette();

    g.fillAll(p.backgroundPanel);
    g.setColour(p.borderColor);
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
    // A rule between the row of categories and the row of modules (the tab's own underline sits on it)
    g.drawHorizontalLine(tabRowHeight - 1, 0.0f, static_cast<float>(getWidth()));

    // Tabs: just the word, with an underline under the one that is showing
    g.setFont(chipFont());
    for (size_t i = 0; i < tabBounds.size(); ++i)
    {
        const auto r = tabBounds[i];
        const bool active = (static_cast<int>(i) == selectedTab);
        const bool hovered = (static_cast<int>(i) == hoverTab);

        if (hovered && !active)
        {
            g.setColour(p.buttonHover);
            g.fillRoundedRectangle(r.reduced(1, 4).toFloat(), 4.0f);
        }

        g.setColour(active ? p.textPrimary : p.textSecondary);
        g.drawText(tabLabels[static_cast<int>(i)], r, juce::Justification::centred, false);

        if (active)
        {
            g.setColour(p.accentActive);
            g.fillRect(r.getX() + 6, r.getBottom() - 2, r.getWidth() - 12, 2);
        }
    }

    // ABCD: the four slot windows as they land (A B over C D)
    {
        const auto rb = retileBounds.toFloat();
        const bool lit = retileEnabled && retileHover;
        if (lit)
            AppLookAndFeel::wash(g, rb, p.textPrimary, 0.05f);
        AppLookAndFeel::drawOutline(g, rb, AppLookAndFeel::outlineColour(retileEnabled, lit));

        const auto ink = retileEnabled ? p.textSecondary : p.textMuted;
        auto cells = rb.reduced(5.0f, 3.0f);
        g.setColour(ink.withAlpha(0.35f));
        g.drawLine(cells.getCentreX(), cells.getY(), cells.getCentreX(), cells.getBottom(), 1.0f);
        g.drawLine(cells.getX(), cells.getCentreY(), cells.getRight(), cells.getCentreY(), 1.0f);

        g.setColour(ink);
        g.setFont(AppTheme::uiFont(8.0f).withStyle("Bold"));
        static const char* const tileLetters[] = { "A", "B", "C", "D" };
        for (int i = 0; i < 4; ++i)
        {
            juce::Rectangle<float> cell(
                cells.getX() + static_cast<float>(i % 2) * cells.getWidth()  * 0.5f,
                cells.getY() + static_cast<float>(i / 2) * cells.getHeight() * 0.5f,
                cells.getWidth() * 0.5f, cells.getHeight() * 0.5f);
            g.drawText(tileLetters[i], cell.toNearestInt(), juce::Justification::centred, false);
        }

        // A hairline between the tile and the chips
        g.setColour(p.borderColor);
        const float lx = (static_cast<float>(retileBounds.getRight()) + static_cast<float>(retileColW)) * 0.5f;   // mid-gap
        g.drawLine(lx, rb.getY() + 2.0f, lx, rb.getBottom() - 2.0f, 1.0f);

        if (modsRow)
        {
            const auto label = retileBounds.translated(0, chipRowHeight).withRight(static_cast<int>(lx));
            const bool any = moduleDescs != nullptr && !moduleDescs->getModsInFamily(getSelectedCategory()).empty();
            g.setColour(any ? ColorScheme::shown().knobArc : p.textMuted);
            g.setFont(chipFont());
            g.drawText("Mods", label, juce::Justification::centredLeft, false);
            g.setColour(p.borderColor);
            g.drawLine(lx, rb.getY() + 2.0f + chipRowHeight, lx, rb.getBottom() - 2.0f + chipRowHeight, 1.0f);
        }
    }
}

void ModuleIconBar::setRetileEnabled(bool enabled)
{
    if (retileEnabled == enabled)
        return;
    retileEnabled = enabled;
    repaint(retileBounds);
}

juce::String ModuleIconBar::getTooltip()
{
    if (retileBounds.contains(getMouseXYRelative()))
        return retileEnabled ? "Put the slot windows back in order: A B over C D"
                             : "The slot windows are already in order";
    return {};
}

void ModuleIconBar::mouseDown(const juce::MouseEvent& e)
{
    if (retileBounds.contains(e.getPosition()))
    {
        if (retileEnabled && onRetile)
            onRetile();
        return;
    }

    for (size_t i = 0; i < tabBounds.size(); ++i)
        if (tabBounds[i].contains(e.getPosition()))
        {
            showCategory(static_cast<int>(i));
            if (onCategoryChanged)
                onCategoryChanged(getSelectedCategory());
            return;
        }
}

void ModuleIconBar::mouseMove(const juce::MouseEvent& e)
{
    int found = -1;
    for (size_t i = 0; i < tabBounds.size(); ++i)
        if (tabBounds[i].contains(e.getPosition()))
            found = static_cast<int>(i);

    const bool overRetile = retileBounds.contains(e.getPosition());
    if (found != hoverTab || overRetile != retileHover)
    {
        hoverTab = found;
        retileHover = overRetile;
        repaint();
    }
}

void ModuleIconBar::mouseExit(const juce::MouseEvent&)
{
    if (hoverTab != -1 || retileHover)
    {
        hoverTab = -1;
        retileHover = false;
        repaint();
    }
}

// ── The chip strip ──────────────────────────────────────────────────────────

void ModuleIconBar::ChipStrip::setModules(const std::vector<const ModuleDescriptor*>& clavias,
                                         const std::vector<const ModuleDescriptor*>& mods)
{
    chips.clear();
    chips.reserve(clavias.size() + mods.size());
    for (const auto* d : clavias)
        chips.push_back({ d, chipLabelFor(d->fullname) });
    for (const auto* d : mods)   // their full name is a sentence: it is the tooltip
        chips.push_back({ d, d->name, true });

    hoverIndex = -1;
    repaint();
}

void ModuleIconBar::ChipStrip::setEditorExtras()
{
    chips.clear();
    chips.push_back({ nullptr, "Comment" });

    hoverIndex = -1;
    repaint();
}

void ModuleIconBar::ChipStrip::fitTo(int width, int height)
{
    const auto font = chipFont();
    const auto chipWidth = [&font](const juce::String& label)
    { return static_cast<int>(font.getStringWidthFloat(label)) + chipPadding * 2; };

    // The names of Clavia's row in full if they fit, or else the short ones its modules carry
    int full = chipGap;
    for (const auto& chip : chips)
        if (!chip.mod && chip.descriptor != nullptr)
            full += chipWidth(chipLabelFor(chip.descriptor->fullname)) + chipGap;
    const bool useShort = full > width;

    // Deliberately not centred: the chips sit high in the row so the gap under
    // them is bigger than the one above and the bar does not feel cramped
    // against the canvas below it.
    int x[2] = { chipGap, chipGap };
    for (auto& chip : chips)
    {
        if (!chip.mod && chip.descriptor != nullptr)
            chip.label = useShort ? chip.descriptor->name : chipLabelFor(chip.descriptor->fullname);
        int& at = x[chip.mod ? 1 : 0];
        chip.bounds = { at, (chip.mod ? chipRowHeight : 0) + chipTopGap, chipWidth(chip.label), chipHeight };
        at += chip.bounds.getWidth() + chipGap;
    }

    setSize(juce::jmax(1, width, x[0], x[1]), height);
    repaint();
}

juce::String ModuleIconBar::ChipStrip::getTooltip()
{
    const int i = chipIndexAt(getMouseXYRelative());
    if (i < 0 || chips[static_cast<size_t>(i)].descriptor == nullptr)
        return {};
    const auto& chip = chips[static_cast<size_t>(i)];
    return chip.mod || chip.label != chipLabelFor(chip.descriptor->fullname) ? chip.descriptor->fullname
                                                                            : juce::String();
}

int ModuleIconBar::ChipStrip::chipIndexAt(juce::Point<int> p) const
{
    for (size_t i = 0; i < chips.size(); ++i)
        if (chips[i].bounds.contains(p))
            return static_cast<int>(i);
    return -1;
}

void ModuleIconBar::ChipStrip::paint(juce::Graphics& g)
{
    const auto& pal = AppTheme::palette();
    g.fillAll(pal.backgroundPanel);
    g.setFont(chipFont());

    for (size_t i = 0; i < chips.size(); ++i)
    {
        const auto& chip = chips[i];
        const bool hovered = (static_cast<int>(i) == hoverIndex);
        const auto r = chip.bounds.toFloat();

        // No fill, a thin outline, like every control; the outline is what tells the row of
        // modules from the tabs above, which are bare words
        if (hovered)
            AppLookAndFeel::wash(g, r, pal.accentActive, 0.12f);
        AppLookAndFeel::drawOutline(g, r, hovered ? pal.accentActive
                                              : chip.mod ? ColorScheme::shown().knobArc   // the theme's secondary colour
                                                         : AppLookAndFeel::outlineColour(true, false));
        g.setColour(hovered ? pal.textPrimary : pal.textSecondary);
        g.drawText(chip.label, chip.bounds, juce::Justification::centred, false);
    }
}

// JUCE takes a snapshot of the source component when no image is given, and the
// source here is the whole strip, so the pointer ended up carrying every chip in
// the category at once. Draw the one chip instead.
juce::Image ModuleIconBar::ChipStrip::renderChipImage(const Chip& chip) const
{
    const auto& pal = AppTheme::palette();
    juce::Image image(juce::Image::ARGB, chip.bounds.getWidth(), chip.bounds.getHeight(), true);
    juce::Graphics g(image);

    const auto r = image.getBounds().toFloat().reduced(0.5f);
    g.setColour(pal.backgroundElevated);
    g.fillRoundedRectangle(r, r.getHeight() * 0.5f);
    g.setColour(pal.accentActive);
    g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 1.0f);
    g.setColour(pal.textPrimary);
    g.setFont(chipFont());
    g.drawText(chip.label, image.getBounds(), juce::Justification::centred, false);

    return image;
}

void ModuleIconBar::ChipStrip::mouseMove(const juce::MouseEvent& e)
{
    const int found = chipIndexAt(e.getPosition());
    if (found == hoverIndex)
        return;

    hoverIndex = found;
    repaint();
}

void ModuleIconBar::ChipStrip::mouseExit(const juce::MouseEvent&)
{
    if (hoverIndex == -1)
        return;
    hoverIndex = -1;
    repaint();
}

void ModuleIconBar::ChipStrip::mouseDown(const juce::MouseEvent&)
{
    dragStarted = false;
}

void ModuleIconBar::ChipStrip::mouseDrag(const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 4)
        return;

    const int index = chipIndexAt(e.getMouseDownPosition());
    if (index < 0)
        return;

    auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this);
    if (container == nullptr)
        return;

    const auto& chip = chips[static_cast<size_t>(index)];

    // The same payload the module tree sends, so the canvas accepts both
    // without knowing which one the drag came from. The ANME chips have no
    // descriptor, so they name themselves instead.
    auto description = new juce::DynamicObject();
    if (chip.descriptor == nullptr)
    {
        description->setProperty("type", "comment");
    }
    else
    {
        description->setProperty("type", "module");
        description->setProperty("descriptorPtr", reinterpret_cast<juce::int64>(chip.descriptor));
        description->setProperty("typeId", chip.descriptor->index);
        description->setProperty("name", chip.descriptor->name);
    }

    // Hold the chip where it was grabbed, so it does not jump under the pointer.
    const auto grabOffset = chip.bounds.getPosition() - e.getMouseDownPosition();

    dragStarted = true;
    container->startDragging(juce::var(description), this,
                             juce::ScaledImage(renderChipImage(chip)),
                             true, &grabOffset);
}

void ModuleIconBar::ChipStrip::mouseUp(const juce::MouseEvent& e)
{
    if (dragStarted || e.mouseWasDraggedSinceMouseDown())
        return;

    // A plain click hands the module to the pointer, the way Add Module does
    // since 0.14.0: the click that follows chooses the spot and the area.
    const int index = chipIndexAt(e.getPosition());
    if (index < 0)
        return;

    const auto& chip = chips[static_cast<size_t>(index)];
    if (chip.descriptor == nullptr)
        PatchCanvas::beginAddCommentDrop();
    else
        PatchCanvas::beginAddModuleDrop(chip.descriptor->index, chip.descriptor->name);
}
