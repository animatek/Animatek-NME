#pragma once

#include "../model/Patch.h"
#include <functional>

// Lifting a cable off a connector and putting it down somewhere else (#67), or
// nowhere, which takes it out of the patch. This is what Clavia's editor does on
// a double-click-hold or a Ctrl(PC)/Alt(Mac)+drag on a connection: "pull out the
// connector by dragging the connector symbol away from the input/output and
// release the mouse button. If you place the disconnected plug on another
// connection instead, the cable will be rerouted" (Nord Modular manual 3.0,
// "Disconnect or re-route cables in a patch").
//
// The canvas owns the gesture; this owns what the gesture does to the patch, so
// it can be driven without a window (tests/test_cable_lift.cpp).
namespace CableLift
{
// The cable being carried. Nothing has happened to the patch while one is held:
// the canvas only stops drawing it, so it looks lifted. Held both ways on
// purpose: the pointers are what the painter skips and the net walk steps over,
// the indices are what the undo actions and the synth messages are addressed by.
struct Lifted
{
    int section = -1;   // -1 = nothing lifted
    Connector* out = nullptr;
    Connector* in  = nullptr;
    int outModIndex = 0, outConnIndex = 0; bool outIsOutput = false;
    int inModIndex  = 0, inConnIndex  = 0; bool inIsOutput  = false;
    bool isValid() const { return section >= 0; }
};

// The cable picked off `grabbed`, and the end that stays put, which the drag
// then carries from. Reads the patch; does not change it. The last cable in the
// list is the one drawn on top, which is the one the pointer looks like it is
// grabbing, so repeating the gesture walks down the stack.
struct Grab
{
    Module* anchorModule = nullptr;
    Connector* anchor = nullptr;
    Lifted lifted;
};
Grab pick(ModuleContainer& container, int section, Connector* grabbed);

// True when this pair is the lifted cable, i.e. the drop landed back where it
// came from.
bool isSame(const Lifted& lifted, int outModIndex, const Connector* out,
            int inModIndex, const Connector* in);

// Whether a left press on a connector lifts one of its cables (true) or starts a
// new cable (false). dragOff is the Editor Options switch "Drag a cable off its
// connector": off, only Ctrl/Cmd/Alt lifts (NME's own gesture, #67); on, a plain
// press lifts and Shift is how a new cable starts from a connector in use.
bool liftsOnPress(bool dragOff, bool hasCable, bool shift, bool ctrlCmdOrAlt);

// What letting go does.
enum class Drop
{
    Move,     // on a connector that takes the cable: it moves there
    PutBack,  // on itself, on a connector that cannot take it, off the canvas, or Esc
    Remove    // on the canvas away from any connector: the cable is pulled out
};
// dragOff:      the Editor Options switch; off, a lifted cable is never removed
//               by a drop, only moved or put back (NME's behaviour before it).
// overCanvas:   the pointer is inside this canvas (a drop on another window or
//               slot is not a drop on the patch, and is left harmless).
// overConnector: there is a connector of this section under the pointer.
// legalPair:    that connector and the anchor make a cable the patch accepts.
// sameAsLifted: and that cable is the one that was lifted.
Drop decide(bool dragOff, bool overCanvas, bool overConnector, bool legalPair, bool sameAsLifted);

using DeleteReport = std::function<void(int section, int outModIdx, int outConnIdx, bool outIsOut,
                                        int inModIdx, int inConnIdx, bool inIsOut)>;

// Takes the lifted cable off and puts (out, in) on, in that order: the order
// every cable edit in the editor uses and the order the synth is given them in.
// `report` is told of the delete before the cable goes, so its undo can read the
// colour it had (#100); the new cable's report is the caller's, as for a plain
// cable drag.
void commitMove(ModuleContainer& container, const Lifted& lifted,
                Connector* out, Connector* in, const DeleteReport& report);

// Takes the lifted cable out of the patch, reported the same way as the
// right-click delete.
void commitRemove(ModuleContainer& container, const Lifted& lifted, const DeleteReport& report);
}  // namespace CableLift
