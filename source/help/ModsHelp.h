#pragma once
#include <juce_data_structures/juce_data_structures.h>
#include "ModuleHelpData.h"

/** F1 for the G1-Mods layer: what each module a modified OS adds does, in English and Spanish.
 *  The texts are data/mods-help.json, which G1-Mods' tools/make_nme_data.py writes together with
 *  mods-modules.xml from the modules' own folders: change them there, not in the file. */
namespace ModsHelp
{
    enum class Language { english, spanish };

    /** Reads the file. False, and nothing kept, if it is not what it should be. */
    bool loadFromJson(const juce::String& json);

    /** The help of a module by its editor index (ModuleDescriptor::index), or nullptr. */
    const NordHelp::ModuleHelp* find(int moduleIndex, Language language);

    /** The language F1 shows, remembered between sessions. Until one is picked it is Spanish on a
     *  system set to Spanish and English on any other. */
    void setSharedSettings(juce::PropertiesFile* settings);
    Language language();
    void setLanguage(Language language);
}
