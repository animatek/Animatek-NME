#include "ShortcutTable.h"

namespace Shortcuts
{
namespace
{
constexpr int cmd   = juce::ModifierKeys::commandModifier;
constexpr int shift = juce::ModifierKeys::shiftModifier;
constexpr int alt   = juce::ModifierKeys::altModifier;

Key k (int code, int mods = 0, bool shiftOptional = false) { return { code, mods, shiftOptional }; }

// Where a chord differs by platform. The Mac's is written as the Mac writes it.
#if JUCE_MAC
 #define NME_SC_ZOOM_WHEEL   "Cmd+wheel, pinch"
 #define NME_SC_WIREFRAME    "Cmd+Shift+W"
 #define NME_SC_HARDWARE     "Cmd+Shift+H"
 #define NME_SC_REROUTE      "Cmd+drag connector"
 #define NME_SC_SLOT_TOGGLE  "Cmd+Alt+1..4"
#else
 #define NME_SC_ZOOM_WHEEL   "Ctrl+wheel"
 #define NME_SC_WIREFRAME    "Ctrl+W"
 #define NME_SC_HARDWARE     "Ctrl+H"
 #define NME_SC_REROUTE      "Ctrl+drag connector"
 #define NME_SC_SLOT_TOGGLE  "Ctrl+Shift+1..4"
#endif

// macOS keeps Cmd+Shift+3 and 4 for screen capture (issue #49), so a slot's window toggles
// with Cmd+Alt+<digit> there; on macOS a naked Cmd+W closes the window (issue #55), so the
// wireframe takes Shift, and the hardware look follows it.
#if JUCE_MAC
const int slotToggleMods = cmd | alt;
const Key wireframeKey = k ('W', cmd | shift);
const Key hardwareKey  = k ('H', cmd | shift);
#else
const int slotToggleMods = cmd | shift;
const Key wireframeKey = k ('W', cmd);
const Key hardwareKey  = k ('H', cmd, true);   // Ctrl+Shift+H too, as it always took it
#endif

using A = Action;
constexpr auto E = Scope::Editor;
constexpr auto M = Scope::Mutator;

// A row of the window that runs nothing: a gesture, or a fixed key its handler tests itself.
Entry doc (const char* group, const char* keysText, const char* label, bool fixed = false)
{
    return { A::None, E, group, label, {}, keysText, fixed };
}
}

// In the window's order. Keep manual/07-shortcuts.md in step with it.
const std::vector<Entry>& entries()
{
    static const std::vector<Entry> table = {
        // File
        { A::NewPatch,      E, "File", "New patch",      { k ('N', cmd) } },
        { A::OpenPatch,     E, "File", "Open patch",     { k ('O', cmd) } },
        { A::Save,          E, "File", "Save",           { k ('S', cmd) } },
        { A::SaveAs,        E, "File", "Save as",        { k ('S', cmd | shift) } },
        { A::PresetBrowser, E, "File", "Preset browser", { k ('B', cmd) } },
        { A::PatchSettings, E, "File", "Patch settings", { k ('P', cmd) } },
        { A::SynthSettings, E, "File", "Synth settings", { k ('G', cmd) } },
        { A::MidiSetup,     E, "File", "MIDI setup",     { k ('M', cmd) } },
        { A::EditorOptions, E, "File", "Editor options", { k (',', cmd) } },
        { A::Quit,          E, "File", "Quit",           { k ('Q', cmd) } },

        // Edit
        { A::Undo,      E, "Edit", "Undo",                         { k ('Z', cmd) } },
        { A::Redo,      E, "Edit", "Redo",                         { k ('Z', cmd | shift), k ('Y', cmd) } },
        { A::SelectAll, E, "Edit", "Select all modules (section)", { k ('A', cmd) } },
        { A::Cut,       E, "Edit", "Cut / copy / paste modules",   { k ('X', cmd) }, "Ctrl+X / C / V" },
        { A::Copy,      E, "Edit", nullptr,                        { k ('C', cmd) } },
        { A::Paste,     E, "Edit", nullptr,                        { k ('V', cmd) } },
        { A::Duplicate, E, "Edit", "Duplicate with cables",        { k ('D', cmd) } },
        { A::DeleteSelection, E, "Edit", "Delete selection",
              { k (juce::KeyPress::deleteKey), k (juce::KeyPress::backspaceKey) } },
        doc ("Edit", "Escape",     "Clear selection",        true),
        doc ("Edit", "Arrow keys", "Nudge selected modules", true),
        { A::Randomize,         E, "Edit", "Randomize parameters", { k ('R', cmd) } },
        { A::RandomizeGaussian, E, "Edit", "Randomize (gaussian)", { k ('R', cmd | shift) } },

        // Canvas
        doc ("Canvas", "Enter, Double-click", "Quick Add module at the mouse", true),
        { A::ModuleHelp,         E, "Canvas", "Module help (hovered or selected)", { k (juce::KeyPress::F1Key) } },
        { A::OverlayValues,      E, "Canvas", "Parameter values overlay",          { k (juce::KeyPress::F5Key) } },
        { A::OverlayMorphGroups, E, "Canvas", "Morph groups overlay",              { k (juce::KeyPress::F7Key) } },
        { A::OverlayKnobs,       E, "Canvas", "Knob assignments overlay",          { k (juce::KeyPress::F8Key) } },
        { A::OverlayMidiCtrls,   E, "Canvas", "MIDI CC assignments overlay",       { k (juce::KeyPress::F9Key) } },
        // F3 first: F10 is the menu bar's on Windows and some Linux desktops, and stays as an alias
        { A::OverlayModuleCosts, E, "Canvas", "Module DSP cost overlay",
              { k (juce::KeyPress::F3Key), k (juce::KeyPress::F10Key) } },
        doc ("Canvas", "Double-click module", "Module DSP cost"),
        doc ("Canvas", "+ / -", "Step the control under the pointer", true),
        { A::ZoomToSelection, E, "Canvas", "Zoom to the selection; again, back where it was", { k ('Z') } },
        { A::ResetZoom,       E, "Canvas", "Reset zoom to 100%",  { k ('Z', shift) } },
        { A::ZoomIn,          E, "Canvas", "Zoom in / out",       { k ('+', cmd, true) }, "Ctrl++ / Ctrl+-" },
        { A::ZoomOut,         E, "Canvas", nullptr,               { k ('-', cmd, true) } },
        doc ("Canvas", NME_SC_ZOOM_WHEEL, "Zoom around the pointer"),
        { A::CycleTheme,       E, "Canvas", "Cycle colour theme",            { k ('T', cmd) } },
        { A::Wireframe,        E, "Canvas", "Toggle wireframe modules",      { wireframeKey }, NME_SC_WIREFRAME },
        { A::HardwareLook,     E, "Canvas", "Toggle hardware look",          { hardwareKey },  NME_SC_HARDWARE },
        { A::ToggleLeftPanel,  E, "Canvas", "Toggle inspector panel (left)", { k ('I', cmd) } },
        { A::ToggleRightPanel, E, "Canvas", "Toggle patch browser (right)",  { k ('I', cmd | shift) } },
        { A::ShakeCables,      E, "Canvas", "Shake cables",                  { k ('S') } },
        { A::ToggleAllCables,  E, "Canvas", "Show or hide all cables",       { k ('C') } },
        { A::LockSlot,         E, "Canvas", "Lock opening to the active slot: no slot question until unlocked",
              { k ('L', cmd) } },
        doc ("Canvas", "Middle-drag", "Pan canvas"),
        doc ("Canvas", NME_SC_REROUTE,
             "Re-route: lift the cable off that end and drop it on another connector (Alt works too)"),

        // Slots
        { A::SlotA, E, "Slots", "Switch to slot A..D (opens it if closed)", { k ('1', cmd) }, "Ctrl+1..4" },
        { A::SlotB, E, "Slots", nullptr, { k ('2', cmd) } },
        { A::SlotC, E, "Slots", nullptr, { k ('3', cmd) } },
        { A::SlotD, E, "Slots", nullptr, { k ('4', cmd) } },
        { A::ToggleSlotA, E, "Slots", "Show or hide slot A..D's sub-window", { k ('1', slotToggleMods) },
              NME_SC_SLOT_TOGGLE },
        { A::ToggleSlotB, E, "Slots", nullptr, { k ('2', slotToggleMods) } },
        { A::ToggleSlotC, E, "Slots", nullptr, { k ('3', slotToggleMods) } },
        { A::ToggleSlotD, E, "Slots", nullptr, { k ('4', slotToggleMods) } },
        // F4 first: macOS owns F11 for Show Desktop (issue #55); F11 stays as an alias
        { A::FocusMode, E, "Slots", "Focus mode: blow the focused slot up, and back",
              { k (juce::KeyPress::F4Key), k (juce::KeyPress::F11Key) } },
        { A::ZenMode, E, "Slots", "Zen mode: panels away, every module zoomed to fill the area; again to restore",
              { k (juce::KeyPress::F6Key) } },
        { A::PerformanceMode, E, "Slots",
              "Performance mode: no panels, bars or cables, only the modules and the header macros; "
              "Esc or Shift+F6 to leave",
              { k (juce::KeyPress::F6Key, shift) } },
        doc ("Slots", "Maximise button", "The same, on that sub-window's title bar"),
        { A::MoveSlotLeft, E, "Slots", "Move the focused slot to the neighbouring tile (up and down only in the 2x2)",
              { k (juce::KeyPress::leftKey, cmd | shift) }, "Ctrl+Shift+arrows", true },
        { A::MoveSlotRight, E, "Slots", nullptr, { k (juce::KeyPress::rightKey, cmd | shift) }, nullptr, true },
        { A::MoveSlotUp,    E, "Slots", nullptr, { k (juce::KeyPress::upKey,    cmd | shift) }, nullptr, true },
        { A::MoveSlotDown,  E, "Slots", nullptr, { k (juce::KeyPress::downKey,  cmd | shift) }, nullptr, true },
        doc ("Slots", "Right-click slot", "Show or hide that slot's sub-window"),
        doc ("Slots", "Ctrl+click slot", "Enable or disable without selecting"),

        // Floaters
        { A::KnobFloater,     E, "Floaters", "Knob Floater",     { k ('5', cmd) } },
        { A::KeyboardFloater, E, "Floaters", "Keyboard Floater", { k ('6', cmd) } },
        { A::PatchNotes,      E, "Floaters", "Patch Notes",      { k ('7', cmd) } },
        { A::PatchMutator,    E, "Floaters", "Patch Mutator",    { k ('8', cmd) } },
        { A::SysexMonitor,    E, "Floaters", "SysEx Monitor",    { k ('9', cmd) } },
        doc ("Floaters", "Caps Lock on",
             "The computer keyboard plays the synth through the Keyboard Floater (standalone app)"),
        doc ("Floaters", "A W S E D F T G Y H U J K O L P ;",
             "C up to the E of the next octave (; is the key right of L)"),
        doc ("Floaters", "Z / X", "Octave down / up, while Caps Lock is on"),

        // Sub-window: the same actions as above, said again for the slot they act on
        doc ("Sub-window", "Ctrl+R / Ctrl+Shift+R", "Randomize (uniform / gaussian)"),
        doc ("Sub-window", "Ctrl+S / Ctrl+Shift+S", "Save / Save as"),

        // Patch Mutator. Shift goes through: the letters have always matched in either case.
        { A::MutatorFocus1, M, "Mutator", "Focus Mother / Children / Father", { k ('1', 0, true) }, "1-8" },
        { A::MutatorFocus2, M, "Mutator", nullptr, { k ('2', 0, true) } },
        { A::MutatorFocus3, M, "Mutator", nullptr, { k ('3', 0, true) } },
        { A::MutatorFocus4, M, "Mutator", nullptr, { k ('4', 0, true) } },
        { A::MutatorFocus5, M, "Mutator", nullptr, { k ('5', 0, true) } },
        { A::MutatorFocus6, M, "Mutator", nullptr, { k ('6', 0, true) } },
        { A::MutatorFocus7, M, "Mutator", nullptr, { k ('7', 0, true) } },
        { A::MutatorFocus8, M, "Mutator", nullptr, { k ('8', 0, true) } },
        { A::MutatorToMother, M, "Mutator", "Copy the focused sound to Mother / Father", { k ('O', 0, true) }, "O / T" },
        { A::MutatorToFather, M, "Mutator", nullptr, { k ('T', 0, true) } },
        { A::MutatorMutateFocused, M, "Mutator", "Mutate from the focused sound / from Mother",
              { k ('E', 0, true) }, "E / U" },
        { A::MutatorMutate,      M, "Mutator", nullptr, { k ('U', 0, true) } },
        { A::MutatorRandomize,   M, "Mutator", "Randomize", { k ('N', 0, true) } },
        { A::MutatorInterpolate, M, "Mutator", "Interpolate / Cross (Mother + Father)", { k ('I', 0, true) }, "I / X" },
        { A::MutatorCross,       M, "Mutator", nullptr, { k ('X', 0, true) } },
        { A::MutatorSaveToTemp,  M, "Mutator", "Save the focused sound to Temporary Storage", { k ('S', 0, true) } },
        doc ("Mutator", "Shift+drag", "Interpolate two sounds"),
        doc ("Mutator", "Ctrl+drag", "Cross two sounds"),
    };
    return table;
}

const std::vector<Group>& groups()
{
    static const std::vector<Group> g = {
        { "File", nullptr },
        { "Edit", nullptr },
        { "Canvas", nullptr },
        { "Slots", "Open slots tile themselves: one fills the area, two split it, three go in thirds, four go 2x2. "
                   "Dragging or resizing a sub-window leaves the windows where you put them; View > Slots > Tile Slots "
                   "re-flows. The ABCD button of the module bar goes further and puts the slots back in A, B, C, D order "
                   "within the tiling." },
        { "Floaters", nullptr },
        { "Sub-window", "These act on the slot and the selection of the sub-window that has the focus." },
        { "Mutator", "With the Patch Mutator window focused." },
    };
    return g;
}

const Entry* find (Action action)
{
    if (action == Action::None)
        return nullptr;
    for (const auto& e : entries())
        if (e.action == action)
            return &e;
    return nullptr;
}

namespace
{
// The key as the table writes it
int foldCode (int code, int mods)
{
    if (code >= 'a' && code <= 'z')
        return code - 'a' + 'A';

    // JUCE's X11 layer folds the keypad onto the main keyboard, and KP_Subtract onto XK_hyphen
    // (0xad, the soft hyphen); '=' and '_' are the unshifted halves of '+' and '-'.
    if (code == '=' || code == juce::KeyPress::numberPadAdd)
        return '+';
    if (code == '_' || code == 0xad || code == juce::KeyPress::numberPadSubtract)
        return '-';

    const bool command = (mods & cmd) != 0;

   #if ! JUCE_MAC
    // X11 legacy: Ctrl+8 arrives as DEL (0x7F). Not on the Mac, where 0x7F is Backspace.
    if (command && code == 0x7f)
        return '8';

    // With Ctrl swallowing the character, X11 reports a shifted digit by its symbol: Ctrl+Shift+1
    // arrives as '!'. The layouts we know (US, Spanish, UK); the View menu carries the rest.
    if (command && (mods & shift) != 0)
    {
        switch (code)
        {
            case '!':                       return '1';
            case '@': case '"':             return '2';
            case '#': case 0xB7: case 0xA3: return '3';
            case '$':                       return '4';
            default: break;
        }
    }
   #endif
    return code;
}

bool keyMatches (const Key& key, int code, int mods)
{
    if (key.code != code)
        return false;
    if (mods == key.mods)
        return true;
    return key.shiftOptional && (mods & ~shift) == key.mods;
}

juce::String keyName (int code)
{
    // JUCE defines these codes per platform, out of line: no switch over them.
    if (code == juce::KeyPress::leftKey)      return "Left";
    if (code == juce::KeyPress::rightKey)     return "Right";
    if (code == juce::KeyPress::upKey)        return "Up";
    if (code == juce::KeyPress::downKey)      return "Down";
    if (code == juce::KeyPress::deleteKey)    return "Delete";
    if (code == juce::KeyPress::backspaceKey) return "Backspace";
    if (code == juce::KeyPress::escapeKey)    return "Escape";
    if (code == juce::KeyPress::returnKey)    return "Enter";
    const int fKeys[] = { juce::KeyPress::F1Key, juce::KeyPress::F2Key, juce::KeyPress::F3Key,
                          juce::KeyPress::F4Key, juce::KeyPress::F5Key, juce::KeyPress::F6Key,
                          juce::KeyPress::F7Key, juce::KeyPress::F8Key, juce::KeyPress::F9Key,
                          juce::KeyPress::F10Key, juce::KeyPress::F11Key, juce::KeyPress::F12Key };
    for (int i = 0; i < 12; ++i)
        if (code == fKeys[i])
            return "F" + juce::String (i + 1);
    return juce::String::charToString (static_cast<juce::juce_wchar> (code));
}
}

Action match (const juce::KeyPress& key, Scope scope)
{
    const int mods = key.getModifiers().getRawFlags() & juce::ModifierKeys::allKeyboardModifiers;
    const int code = foldCode (key.getKeyCode(), mods);
    for (const auto& e : entries())
    {
        if (e.action == Action::None || e.scope != scope)
            continue;
        for (const auto& k : e.keys)
            if (keyMatches (k, code, mods))
                return e.action;
    }
    return Action::None;
}

juce::String describe (const Key& key)
{
    juce::String out;
    if ((key.mods & cmd) != 0)   out << "Ctrl+";
   #if JUCE_MAC
    if ((key.mods & juce::ModifierKeys::ctrlModifier) != 0) out << "Control+";
   #endif
    if ((key.mods & shift) != 0) out << "Shift+";
    if ((key.mods & alt) != 0)   out << "Alt+";
    return out + keyName (key.code);
}

juce::String menuText (Action action)
{
    const auto* e = find (action);
    return e != nullptr && ! e->keys.empty() ? describe (e->keys.front()) : juce::String();
}

juce::String windowText (const Entry& entry)
{
    if (entry.keysText != nullptr)
        return entry.keysText;
    juce::StringArray keys;
    for (const auto& k : entry.keys)
        keys.add (describe (k));
    return keys.joinIntoString (", ");
}
}
