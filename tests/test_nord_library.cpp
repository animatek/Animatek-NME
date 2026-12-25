#include <juce_data_structures/juce_data_structures.h>
#include "patch/NordLibrary.h"

// The folder NME and AG1TEK share (NordLibrary.h).
class NordLibraryTests : public juce::UnitTest
{
public:
    NordLibraryTests() : juce::UnitTest("Nord library", "NME") {}

    void runTest() override
    {
        const auto dir = juce::File::createTempFile("nordlibrary");
        const auto root = dir.getChildFile("Nord Modular");

        beginTest("the folders are made, and one with things in it is left as it was");
        const auto patch = root.getChildFile("Patches").getChildFile("mine.pch");
        expect(patch.create().wasOk());
        expect(NordLibrary::createFolders(root));
        for (const auto* name : { "Patches", "Patches/User", "Snippets", "Banks", "Presets", "Sets" })
            expect(root.getChildFile(name).isDirectory(), name);
        expect(patch.existsAsFile());

        beginTest("its Patches folder stands for the library, and any other for itself");
        expect(NordLibrary::rootFor(root.getChildFile("Patches")) == root);
        expect(NordLibrary::rootFor(root) == root);
        const auto lone = dir.getChildFile("Other/Patches");
        expect(lone.createDirectory().wasOk());
        expect(NordLibrary::rootFor(lone) == lone);

        beginTest("the folder is read from NME's settings");
        const auto settings = dir.getChildFile("AnimatekNME.settings");
        expect(NordLibrary::chosenInNme(settings) == juce::File());
        settings.replaceWithText("<PROPERTIES><VALUE name=\"presetLibraryRoot\" val=\"" + root.getFullPathName() + "\"/></PROPERTIES>");
        expect(NordLibrary::chosenInNme(settings) == root);
        settings.replaceWithText("<PROPERTIES><VALUE name=\"presetLibraryRoot\" val=\"\"/></PROPERTIES>");
        expect(NordLibrary::chosenInNme(settings) == juce::File());

        beginTest("NME's settings are looked for where JUCE writes them");
        juce::PropertiesFile::Options o;   // as in Main.cpp
        o.applicationName = "AnimatekNME";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        expect(NordLibrary::nmeSettingsFile() == o.getDefaultFile());

        beginTest("a patch is handed over once, and not when it is old");
        const auto request = NordLibrary::requestFile();
        if (!request.existsAsFile())   // someone's real one is left alone
        {
            expect(NordLibrary::requestOpen(patch));
            expect(NordLibrary::takeRequest() == patch);
            expect(NordLibrary::takeRequest() == juce::File());
            expect(NordLibrary::requestOpen(patch));
            request.setLastModificationTime(juce::Time::getCurrentTime() - juce::RelativeTime::minutes(5));
            expect(NordLibrary::takeRequest() == juce::File());
            expect(!request.exists());
        }

        dir.deleteRecursively();
    }
};

static NordLibraryTests nordLibraryTests;
