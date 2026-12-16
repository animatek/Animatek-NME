#include "CableLift.h"

namespace CableLift
{
namespace
{
Module* ownerOf(ModuleContainer& container, const Connector* c)
{
    for (auto& mp : container.getModules())
        for (auto& mc : mp->getConnectors())
            if (&mc == c) return mp.get();
    return nullptr;
}

void reportDelete(const Lifted& lifted, const DeleteReport& report)
{
    if (report)
        report(lifted.section,
               lifted.outModIndex, lifted.outConnIndex, lifted.outIsOutput,
               lifted.inModIndex,  lifted.inConnIndex,  lifted.inIsOutput);
}
}  // namespace

Grab pick(ModuleContainer& container, int section, Connector* grabbed)
{
    const Connection* found = nullptr;
    for (const auto& c : container.getConnections())
        if (c.output == grabbed || c.input == grabbed)
            found = &c;

    if (found == nullptr)
        return {};

    Connector* out = found->output;
    Connector* in  = found->input;
    auto* outMod = ownerOf(container, out);
    auto* inMod  = ownerOf(container, in);
    if (outMod == nullptr || inMod == nullptr)
        return {};

    Grab g;
    g.lifted = { section, out, in,
                 outMod->getContainerIndex(), out->getDescriptor()->index, out->getDescriptor()->isOutput,
                 inMod->getContainerIndex(),  in->getDescriptor()->index,  in->getDescriptor()->isOutput };
    if (out == grabbed) { g.anchorModule = inMod;  g.anchor = in;  }
    else                { g.anchorModule = outMod; g.anchor = out; }
    return g;
}

bool isSame(const Lifted& lifted, int outModIndex, const Connector* out,
            int inModIndex, const Connector* in)
{
    if (!lifted.isValid() || out == nullptr || in == nullptr)
        return false;

    return outModIndex == lifted.outModIndex
        && out->getDescriptor()->index    == lifted.outConnIndex
        && out->getDescriptor()->isOutput == lifted.outIsOutput
        && inModIndex  == lifted.inModIndex
        && in->getDescriptor()->index     == lifted.inConnIndex
        && in->getDescriptor()->isOutput  == lifted.inIsOutput;
}

Mode modeFromInt(int v)
{
    switch (v)
    {
        case 1:  return Mode::Clavia;
        case 2:  return Mode::DragOff;
        default: return Mode::Nme;
    }
}

bool liftsOnPress(Mode mode, bool hasCable, bool shift, bool ctrlCmdOrAlt, bool doubleClick)
{
    if (!hasCable)
        return false;
    switch (mode)
    {
        case Mode::DragOff: return !shift;
        case Mode::Clavia:  return ctrlCmdOrAlt || doubleClick;
        case Mode::Nme:     break;
    }
    return ctrlCmdOrAlt;
}

bool dropRemoves(Mode mode)
{
    return mode != Mode::Nme;
}

Drop decide(Mode mode, bool overCanvas, bool overConnector, bool legalPair, bool sameAsLifted)
{
    if (overConnector && legalPair && !sameAsLifted)
        return Drop::Move;
    if (!dropRemoves(mode) || !overCanvas || overConnector)
        return Drop::PutBack;
    return Drop::Remove;
}

void commitMove(ModuleContainer& container, const Lifted& lifted,
                Connector* out, Connector* in, const DeleteReport& report)
{
    if (!lifted.isValid() || out == nullptr || in == nullptr)
        return;
    reportDelete(lifted, report);
    container.removeConnection(lifted.out, lifted.in);
    container.addConnection(out, in);
}

void commitRemove(ModuleContainer& container, const Lifted& lifted, const DeleteReport& report)
{
    if (!lifted.isValid())
        return;
    reportDelete(lifted, report);
    container.removeConnection(lifted.out, lifted.in);
}
}  // namespace CableLift
