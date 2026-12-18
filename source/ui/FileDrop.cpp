#include "FileDrop.h"
#include "../model/SlotSet.h"

namespace FileDrop
{
Kind kindOf(const juce::String& path)
{
    if (path.endsWithIgnoreCase(".pch"))
        return Kind::Patch;
    if (path.endsWithIgnoreCase(kSlotSetExtension))
        return Kind::SlotSet;
    return Kind::Other;
}

Plan plan(const juce::StringArray& paths)
{
    Plan p;
    for (const auto& path : paths)
    {
        switch (kindOf(path))
        {
            case Kind::Patch:
                if (!p.patches.contains(path)) p.patches.add(path);
                break;
            case Kind::SlotSet:
                if (p.slotSet.isEmpty()) p.slotSet = path;
                else if (path != p.slotSet) ++p.ignored;
                break;
            case Kind::Other:
                ++p.ignored;
                break;
        }
    }
    if (p.slotSet.isNotEmpty())
    {
        p.ignored += p.patches.size();
        p.patches.clear();
    }
    return p;
}

juce::StringArray pathsFromCommandLine(const juce::String& commandLine)
{
    juce::StringArray tokens;
    tokens.addTokens(commandLine, true);   // keeps a quoted path in one piece
    juce::StringArray paths;
    for (const auto& t : tokens)
    {
        const auto path = t.unquoted().trim();
        if (path.isNotEmpty())
            paths.add(path);
    }
    return paths;
}
}
