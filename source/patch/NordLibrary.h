#pragma once

#include <juce_core/juce_core.h>

// Where the patches live, for every program of ours that opens them: Animatek NME and AG1TEK look
// at the same folder, and choosing another one in either moves both.
//
// The folder is laid out as NME always has:
//
//   Patches/        every patch; Patches/User holds the ones you make
//   Snippets/  Banks/  Presets/  Sets/
//
// The choice is one line of text, the folder's path, in a file that belongs to no program in
// particular. Without it, what NME has in its own settings (an NME from before this file) and, if
// it has none, Documents/Nord Modular.
namespace NordLibrary
{
    inline juce::File defaultRoot()
    {
        return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Nord Modular");
    }

    inline juce::File choiceFile()
    {
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
#if JUCE_MAC
            .getChildFile("Application Support")
#endif
            .getChildFile("Nord Modular").getChildFile("library.txt");
    }

    // The folder chosen in either program, or none.
    inline juce::File chosen()
    {
        const auto path = choiceFile().loadFileAsString().trim();
        return juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
    }

    inline bool choose(const juce::File& root)
    {
        const auto file = choiceFile();
        return chosen() == root
            || (file.getParentDirectory().createDirectory().wasOk() && file.replaceWithText(root.getFullPathName() + "\n"));
    }

    // NME's settings, where juce::PropertiesFile keeps them (Main.cpp gives it the names).
    inline juce::File nmeSettingsFile()
    {
#if JUCE_LINUX || JUCE_BSD
        return juce::File("~/.AnimatekNME/AnimatekNME.settings");
#elif JUCE_MAC
        return juce::File("~/Library/Application Support/AnimatekNME.settings");
#else
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("AnimatekNME").getChildFile("AnimatekNME.settings");
#endif
    }

    // The folder in the settings of an installed NME, or none.
    inline juce::File chosenInNme(const juce::File& settings = nmeSettingsFile())
    {
        if (const auto xml = juce::parseXML(settings))
            for (const auto* v : xml->getChildIterator())
                if (v->getStringAttribute("name") == "presetLibraryRoot"
                    && juce::File::isAbsolutePath(v->getStringAttribute("val")))
                    return juce::File(v->getStringAttribute("val"));
        return {};
    }

    // The folder in use: always one, though it may not exist yet.
    inline juce::File root()
    {
        if (const auto f = chosen(); f != juce::File())
            return f;
        const auto f = chosenInNme();
        return f != juce::File() ? f : defaultRoot();
    }

    inline juce::File patches(const juce::File& root)     { return root.getChildFile("Patches"); }
    inline juce::File userPatches(const juce::File& root) { return patches(root).getChildFile("User"); }

    // The folders with a meaning of their own, whose files are not listed among the patches.
    inline bool isOwnFolder(const juce::String& name)
    {
        return name == "Snippets" || name == "Banks" || name == "Presets" || name == "Sets";
    }

    // What to take as the library when someone points at a folder: its Patches folder, picked by
    // mistake, means the library it is in.
    inline juce::File rootFor(const juce::File& folder)
    {
        const auto parent = folder.getParentDirectory();
        return folder.getFileName() == "Patches"
                    && (parent.getChildFile("Snippets").isDirectory() || parent.getChildFile("Banks").isDirectory())
            ? parent : folder;
    }

    // Makes the ones missing. Nothing that is there is touched.
    inline bool createFolders(const juce::File& root)
    {
        bool ok = userPatches(root).createDirectory().wasOk();
        for (const auto* name : { "Snippets", "Banks", "Presets", "Sets" })
            ok = root.getChildFile(name).createDirectory().wasOk() && ok;
        return ok;
    }
}
