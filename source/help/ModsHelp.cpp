#include "ModsHelp.h"
#include <map>

namespace ModsHelp
{
namespace
{
    using Pair = std::array<NordHelp::ModuleHelp, 2>;   // by Language
    std::map<int, Pair> database;
    juce::PropertiesFile* sharedSettings = nullptr;
    constexpr const char* settingKey = "modsHelpLanguage";

    void addRows(Pair& module, const juce::var& rows, const char* english, const char* spanish)
    {
        if (rows.size() == 0)
            return;
        module[0].params.add({ juce::String::fromUTF8(english), {} });   // no text: a section's title
        module[1].params.add({ juce::String::fromUTF8(spanish), {} });
        for (int i = 0; i < rows.size(); ++i)                  // [label, English, Spanish]
            for (int l = 0; l < 2; ++l)
                module[(size_t) l].params.add({ rows[i][0].toString(), rows[i][l + 1].toString() });
    }
}

bool loadFromJson(const juce::String& json)
{
    database.clear();
    const auto root = juce::JSON::parse(json);
    const auto* modules = root["modules"].getArray();
    if (modules == nullptr)
        return false;

    for (const auto& m : *modules)
    {
        Pair help;
        for (int l = 0; l < 2; ++l)
        {
            const auto text = m[l == 0 ? "en" : "es"];
            help[(size_t) l].name = m["name"].toString();
            help[(size_t) l].description = text["about"].toString() + "\n\n" + text["usage"].toString();
        }
        addRows(help, m["controls"], "Controls", "Controles");
        addRows(help, m["inputs"], "Inputs", "Entradas");
        addRows(help, m["outputs"], "Outputs", "Salidas");
        database[(int) m["index"]] = std::move(help);
    }
    return ! database.empty();
}

const NordHelp::ModuleHelp* find(int moduleIndex, Language l)
{
    const auto it = database.find(moduleIndex);
    return it != database.end() ? &it->second[l == Language::spanish ? 1 : 0] : nullptr;
}

void setSharedSettings(juce::PropertiesFile* settings) { sharedSettings = settings; }

Language language()
{
    auto saved = sharedSettings != nullptr ? sharedSettings->getValue(settingKey) : juce::String();
    if (saved.isEmpty())
        saved = juce::SystemStats::getUserLanguage();
    return saved.startsWithIgnoreCase("es") ? Language::spanish : Language::english;
}

void setLanguage(Language l)
{
    if (sharedSettings != nullptr)
        sharedSettings->setValue(settingKey, l == Language::spanish ? "es" : "en");
}
} // namespace ModsHelp
