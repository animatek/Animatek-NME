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

    // --- A patch AG1TEK hands to NME ----------------------------------------------------------
    //
    // Two more files next to the choice. NME leaves in editor.txt where it is, every time it
    // starts. AG1TEK writes in open.txt the patch it wants opened, and NME, running or just
    // started for this, takes it: the file gone is the answer. JUCE's own way, a second start
    // that passes its files on, does nothing on Linux.

    inline juce::File editorFile()  { return choiceFile().getSiblingFile("editor.txt"); }
    inline juce::File requestFile() { return choiceFile().getSiblingFile("open.txt"); }

    // For NME, as it starts.
    inline void leaveEditorPath()
    {
        auto app = juce::File::getSpecialLocation(juce::File::currentApplicationFile);
#if JUCE_LINUX || JUCE_BSD
        // In an AppImage the program itself is in a folder that goes when it quits.
        const auto image = juce::SystemStats::getEnvironmentVariable("APPIMAGE", {});
        const auto mount = juce::SystemStats::getEnvironmentVariable("APPDIR", {});
        if (juce::File::isAbsolutePath(image) && juce::File::isAbsolutePath(mount) && app.isAChildOf(juce::File(mount)))
            app = juce::File(image);
#endif
        const auto file = editorFile();
        const auto path = app.getFullPathName();
        if (file.loadFileAsString().trim() != path && file.getParentDirectory().createDirectory().wasOk())
            file.replaceWithText(path + "\n");
    }

    // Where NME is, or none if it has not run yet or is no longer there.
    inline juce::File editor()
    {
        const auto path = editorFile().loadFileAsString().trim();
        const juce::File app(juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File());
        return app.exists() ? app : juce::File();
    }

    inline bool requestOpen(const juce::File& patch)
    {
        const auto file = requestFile();
        return file.getParentDirectory().createDirectory().wasOk() && file.replaceWithText(patch.getFullPathName() + "\n");
    }

    // The patch asked for, once. One nobody took in a minute is of no interest any more.
    inline juce::File takeRequest()
    {
        const auto file = requestFile();
        if (!file.existsAsFile())
            return {};
        const auto path = file.loadFileAsString().trim();
        const bool old = juce::Time::getCurrentTime() - file.getLastModificationTime() > juce::RelativeTime::minutes(1);
        file.deleteFile();
        return !old && juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
    }
}
