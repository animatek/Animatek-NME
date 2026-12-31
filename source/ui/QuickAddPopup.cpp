#include "QuickAddPopup.h"
#include "AppTheme.h"

juce::PropertiesFile* QuickAddPopup::sharedSettings = nullptr;

void QuickAddPopup::setSharedSettings(juce::PropertiesFile* settings)
{
    sharedSettings = settings;
}

QuickAddPopup::QuickAddPopup(const ModuleDescriptions& descs_, juce::Point<int> screenPos,
                             int gx, int gy, OnSelectCallback cb, OnDismissCallback dismissCb,
                             juce::Component* parent)
    : SearchPopup("Type module name...", "No modules found", 12),
      descs(descs_), spawnGridPos(gx, gy), onSelect(std::move(cb)), onDismiss(std::move(dismissCb))
{
    if (sharedSettings != nullptr)
        favorites.addTokens(sharedSettings->getValue("favoriteModules"), "|", "");

    openAt(screenPos, parent);
}

QuickAddPopup::~QuickAddPopup()
{
    if (onDismiss) onDismiss();
}

void QuickAddPopup::paintRow(juce::Graphics& g, int index, juce::Rectangle<int> row, bool isSelected)
{
    const auto& entry = filtered[(size_t)index];

    // Category (dim, left)
    g.setColour(AppTheme::palette().textMuted);
    g.setFont(juce::Font(AppTheme::uiFont(11.5f)));
    g.drawText(ModuleDescriptions::familyOf(entry.category), row.withTrimmedLeft(AppTheme::uiSize(18)).withWidth(AppTheme::uiSize(86)),
               juce::Justification::centredLeft);

    // Module fullname
    g.setColour(isSelected ? AppTheme::palette().textPrimary : AppTheme::palette().textSecondary);
    g.setFont(juce::Font(AppTheme::uiFont(14.0f)));
    g.drawText(entry.desc->fullname, row.withTrimmedLeft(AppTheme::uiSize(110)).withTrimmedRight(AppTheme::uiSize(84)),
               juce::Justification::centredLeft);

    // DSP cost, so the pick can be made on price as well as name (issue #31)
    g.setColour(AppTheme::palette().textMuted);
    g.setFont(juce::Font(AppTheme::uiFont(11.5f)));
    g.drawText(formatDspCost(entry.desc->cycles), row.withTrimmedRight(AppTheme::uiSize(36)),
               juce::Justification::centredRight);

    // Favorite star: gold when favorite, outline hint on the selected row
    const bool fav = isFavorite(entry.desc->name);
    if (fav || isSelected)
    {
        g.setColour(fav ? juce::Colour(0xffe8c84a) : AppTheme::palette().textSecondary);
        g.setFont(juce::Font(AppTheme::uiFont(15.0f)));
        g.drawText(juce::String::fromUTF8(fav ? "\xe2\x98\x85" : "\xe2\x98\x86"),
                   row.removeFromRight(AppTheme::uiSize(30)).withTrimmedRight(10),
                   juce::Justification::centred);
    }
}

int QuickAddPopup::filter(const juce::String& text)
{
    filtered.clear();
    auto lower = text.toLowerCase();

    // Rank matches: name prefix > name > fullname > category/tags, keeping
    // category order within each rank
    std::vector<std::pair<int, Entry>> scored;
    for (auto& cat : descs.getCategories())
    {
        for (auto* desc : descs.getModulesInCategory(cat))
        {
            int score = -1;
            if (lower.isEmpty())
                score = 0;
            else if (desc->name.toLowerCase().startsWith(lower))
                score = 0;
            else if (desc->name.toLowerCase().contains(lower))
                score = 1;
            else if (desc->fullname.toLowerCase().contains(lower))
                score = 2;
            else if (cat.toLowerCase().contains(lower) || desc->tags.contains(lower))
                score = 3;

            // Favorites sort ahead of non-favorites within the same rank
            if (score >= 0)
                scored.push_back({ score * 2 + (isFavorite(desc->name) ? 0 : 1),
                                   { desc, cat } });
        }
    }

    std::stable_sort(scored.begin(), scored.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    for (auto& s : scored)
        filtered.push_back(s.second);

    return 0;
}

void QuickAddPopup::choose(int row)
{
    if (onSelect)
        onSelect(filtered[(size_t)row].desc, spawnGridPos.x, spawnGridPos.y);
}

// The star at the right end of a row
bool QuickAddPopup::clickInRow(int row, juce::Point<int> pos)
{
    if (pos.x < popupWidth - AppTheme::uiSize(26))
        return false;

    toggleFavorite(filtered[(size_t)row].desc->name);
    refilter();  // reorder with new favorites
    return true;
}

bool QuickAddPopup::isFavorite(const juce::String& moduleName) const
{
    return favorites.contains(moduleName);
}

void QuickAddPopup::toggleFavorite(const juce::String& moduleName)
{
    if (favorites.contains(moduleName))
        favorites.removeString(moduleName);
    else
        favorites.add(moduleName);

    if (sharedSettings != nullptr)
    {
        sharedSettings->setValue("favoriteModules", favorites.joinIntoString("|"));
        sharedSettings->saveIfNeeded();
    }
}
