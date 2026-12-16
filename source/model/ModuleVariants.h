#pragma once

#include "ModuleDescriptions.h"
#include "Patch.h"
#include <map>
#include <utility>

// Escape frames (see ModuleDescriptor::frame): which variant each frame instance of a patch is.
// A patch names the frame's type in its module dump and the subtype in the module's custom
// value 0, which comes later (or earlier: no order is promised), so a reader parses once to
// learn the subtypes and, when there are any, once more with the variants in place.
// (area, the module's index in it) -> the variant.
using VariantChoices = std::map<std::pair<int, int>, const ModuleDescriptor*>;

inline VariantChoices variantChoices(const Patch& patch, const ModuleDescriptions& descs)
{
    VariantChoices out;
    for (int section = 0; section < 2; ++section)
    {
        const auto& dump = section == 1 ? patch.polyCustomDump : patch.commonCustomDump;
        for (const auto& entry : dump)
        {
            if (entry.values.empty() || entry.values[0] <= 0)
                continue;
            const auto* module = patch.getContainer(section).getModuleByIndex(entry.index);
            if (module == nullptr || module->getDescriptor() == nullptr)
                continue;
            const auto* variant = descs.getVariant(module->getDescriptor()->wireType(), entry.values[0]);
            if (variant != nullptr && variant != module->getDescriptor())
                out[{ section, entry.index }] = variant;
        }
    }
    return out;
}
