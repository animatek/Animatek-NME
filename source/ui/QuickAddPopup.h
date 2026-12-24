#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "SearchPopup.h"
#include "../model/ModuleDescriptions.h"

// Spotlight-style popup for quickly adding modules.
// Press Enter (or double-click) on canvas → popup appears at mouse position.
// Clicking the star on a row marks the module as favorite: favorites are listed
// first and persist in the app settings.
class QuickAddPopup : public SearchPopup
{
public:
    using OnSelectCallback = std::function<void(const ModuleDescriptor*, int gridX, int gridY)>;
    using OnDismissCallback = std::function<void()>;

    // `parent`: the component it opens inside, or nullptr for a window of its own.
    QuickAddPopup(const ModuleDescriptions& descs, juce::Point<int> screenPos,
                  int gridX, int gridY, OnSelectCallback cb, OnDismissCallback dismissCb,
                  juce::Component* parent = nullptr);
    ~QuickAddPopup() override;
    void setSelectedForSnapshot(int i) { selectRow(i); }   // for the picture-taking run

    // Called by PatchCanvas destructor to prevent callbacks firing on a dead parent
    void clearCallbacks() { onSelect = nullptr; onDismiss = nullptr; }

    // Favorites are stored in the app settings ("favoriteModules"); set once at startup
    static void setSharedSettings(juce::PropertiesFile* settings);

private:
    int filter(const juce::String& text) override;
    int rowCount() const override { return (int)filtered.size(); }
    void paintRow(juce::Graphics& g, int row, juce::Rectangle<int> area, bool isSelected) override;
    void choose(int row) override;
    bool clickInRow(int row, juce::Point<int> pos) override;

    bool isFavorite(const juce::String& moduleName) const;
    void toggleFavorite(const juce::String& moduleName);

    const ModuleDescriptions& descs;
    juce::Point<int> spawnGridPos;
    OnSelectCallback onSelect;
    OnDismissCallback onDismiss;

    struct Entry { const ModuleDescriptor* desc; juce::String category; };
    std::vector<Entry> filtered;

    static juce::PropertiesFile* sharedSettings;
    juce::StringArray favorites;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(QuickAddPopup)
};
