#pragma once

#include "SearchPopup.h"

class Patch;

// The box that gives a parameter its MIDI controller: type a number or a name and press Enter, or
// click a row. Each row says which parameter has that controller now, since choosing it takes it
// from there. It takes the place of a submenu of 120 rows that filled the screen, and that opened
// by itself every time a context menu came up over the pointer.
class CcPicker : public SearchPopup
{
public:
    // Opens it at `screenPos`, ready to type in. `current`: the controller the parameter has now,
    // or -1. `parent`: the component it opens inside, or nullptr for a window of its own. It
    // deletes itself when it closes.
    static CcPicker* open(const Patch* patch, int current, juce::Point<int> screenPos,
                          std::function<void(int cc)> onPick, juce::Component* parent = nullptr);

    // The controller of one parameter, or -1.
    static int controllerOf(const Patch* patch, int section, int moduleIndex, int paramId);

    // Its rows at the end of a parameter's or a morph's context menu, and what they answer. The one
    // that opens the box goes last: when a menu opens upwards its last row is the one next to the
    // pointer, and that one has to be harmless.
    enum MenuIds { removeId = 199, chooseId = 200 };
    static void addTo(juce::PopupMenu& menu, int current);

private:
    CcPicker(const Patch* patch, int current, juce::Point<int> screenPos, std::function<void(int cc)> onPick,
             juce::Component* parent);

    int filter(const juce::String& text) override;
    int rowCount() const override { return (int)rows.size(); }
    void paintRow(juce::Graphics& g, int row, juce::Rectangle<int> area, bool isSelected) override;
    void choose(int row) override;
    bool canChoose(int row) const override;

    const int current;
    std::function<void(int)> onPick;
    std::vector<int> rows;
    juce::StringArray usedBy;   // by controller: "FilterE1 Frequency", or empty

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CcPicker)
};
