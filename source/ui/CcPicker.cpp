#include "CcPicker.h"
#include "AppTheme.h"
#include "../model/MidiControllers.h"
#include "../model/Patch.h"

namespace
{
    // The parameter an assignment is for, as its own context menu titles it: "FilterE1 Frequency"
    juce::String targetName(const Patch& patch, const CtrlAssignment& ca)
    {
        if (ca.section == 2)
            return "Morph " + juce::String(ca.param + 1);
        const auto* module = patch.getContainer(ca.section).getModuleByIndex(ca.module);
        if (module == nullptr)
            return {};
        for (const auto& param : module->getParameters())
            if (const auto* pd = param.getDescriptor(); pd != nullptr && pd->paramClass == "parameter" && pd->index == ca.param)
                return module->getTitle() + " " + pd->name.substring(0, 1).toUpperCase() + pd->name.substring(1);
        return module->getTitle();
    }
}

CcPicker* CcPicker::open(const Patch* patch, int current, juce::Point<int> screenPos, std::function<void(int)> onPick,
                         juce::Component* parent)
{
    auto* picker = new CcPicker(patch, current, screenPos, std::move(onPick), parent);
    picker->grabFocusNow();
    return picker;
}

CcPicker::CcPicker(const Patch* patch, int current_, juce::Point<int> screenPos, std::function<void(int)> onPick_,
                   juce::Component* parent)
    : SearchPopup("Controller number or name...", "No such controller", 10),
      current(current_), onPick(std::move(onPick_))
{
    // Read now and not while painting: a patch arriving from the synth may replace this one
    // with the box open
    for (int cc = 0; cc < MidiControllers::count; ++cc)
        usedBy.add({});
    if (patch != nullptr)
        for (const auto& ca : patch->ctrlAssignments)
            if (juce::isPositiveAndBelow(ca.control, usedBy.size()))
                usedBy.set(ca.control, targetName(*patch, ca));

    openAt(screenPos, parent);
}

int CcPicker::controllerOf(const Patch* patch, int section, int moduleIndex, int paramId)
{
    if (patch != nullptr)
        for (const auto& ca : patch->ctrlAssignments)
            if (ca.section == section && ca.module == moduleIndex && ca.param == paramId)
                return ca.control;
    return -1;
}

void CcPicker::addTo(juce::PopupMenu& menu, int current)
{
    if (current >= 0)
        menu.addItem(removeId, "Remove CC " + juce::String(current));
    menu.addItem(chooseId, current >= 0 ? "MIDI Controller (CC " + juce::String(current) + ")..."
                                        : juce::String("MIDI Controller..."));
}

int CcPicker::filter(const juce::String& text)
{
    rows = MidiControllers::find(text);
    if (text.trim().isNotEmpty())
        return 0;

    // Nothing typed: start at the one it has, and with none leave Enter without an answer
    const auto it = std::find(rows.begin(), rows.end(), current);
    return it != rows.end() ? (int)std::distance(rows.begin(), it) : -1;
}

bool CcPicker::canChoose(int row) const
{
    return !MidiControllers::isReserved(rows[(size_t)row]);
}

void CcPicker::choose(int row)
{
    if (onPick)
        onPick(rows[(size_t)row]);
}

void CcPicker::paintRow(juce::Graphics& g, int index, juce::Rectangle<int> row, bool isSelected)
{
    const auto& pal = AppTheme::palette();
    const int cc = rows[(size_t)index];
    const bool pickable = canChoose(index);

    row = row.reduced(AppTheme::uiSize(18), 0);
    g.setFont(juce::Font(AppTheme::uiFont(14.0f)));
    g.setColour(!pickable ? pal.textMuted : isSelected ? pal.textPrimary : pal.textSecondary);
    g.drawText(juce::String(cc), row.removeFromLeft(AppTheme::uiSize(44)), juce::Justification::centredLeft);
    g.drawText(MidiControllers::name(cc), row.removeFromLeft(AppTheme::uiSize(150)), juce::Justification::centredLeft);

    if (cc == current)
    {
        // The check the menus put on what is chosen now
        const auto mark = row.removeFromRight(16).toFloat();
        juce::Path tick;
        tick.startNewSubPath(mark.getX() + 2.0f, mark.getCentreY());
        tick.lineTo(mark.getX() + 6.0f, mark.getCentreY() + 4.0f);
        tick.lineTo(mark.getX() + 13.0f, mark.getCentreY() - 4.5f);
        g.setColour(pal.accentActive);
        g.strokePath(tick, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }

    g.setColour(pal.textMuted);
    g.setFont(juce::Font(AppTheme::uiFont(11.5f)));
    g.drawText(pickable ? usedBy[cc] : juce::String("Kept by the synth"), row, juce::Justification::centredRight);
}
