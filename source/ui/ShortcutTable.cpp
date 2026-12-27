#include "ShortcutTable.h"

#include <map>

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
 #define NME_SC_REROUTE      "Cmd+drag connector"
#else
 #define NME_SC_ZOOM_WHEEL   "Ctrl+wheel"
 #define NME_SC_REROUTE      "Ctrl+drag connector"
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
        { A::Cut,       E, "Edit", "Cut modules",                  { k ('X', cmd) } },
        { A::Copy,      E, "Edit", "Copy modules",                 { k ('C', cmd) } },
        { A::Paste,     E, "Edit", "Paste modules",                { k ('V', cmd) } },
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
        { A::ZoomIn,          E, "Canvas", "Zoom in",             { k ('+', cmd, true) } },
        { A::ZoomOut,         E, "Canvas", "Zoom out",            { k ('-', cmd, true) } },
        doc ("Canvas", NME_SC_ZOOM_WHEEL, "Zoom around the pointer"),
        { A::CycleTheme,       E, "Canvas", "Cycle colour theme",            { k ('T', cmd) } },
        { A::Wireframe,        E, "Canvas", "Toggle wireframe modules",      { wireframeKey } },
        { A::HardwareLook,     E, "Canvas", "Toggle hardware look",          { hardwareKey } },
        { A::ToggleLeftPanel,  E, "Canvas", "Toggle inspector panel (left)", { k ('I', cmd) } },
        { A::ToggleRightPanel, E, "Canvas", "Toggle patch browser (right)",  { k ('I', cmd | shift) } },
        { A::ShakeCables,      E, "Canvas", "Shake cables",                  { k ('S') } },
        { A::ToggleAllCables,  E, "Canvas", "Show or hide all cables",       { k ('C') } },
        { A::LockSlot,         E, "Canvas", "Lock opening to the active slot: no slot question until unlocked",
              { k ('L', cmd) } },
        doc ("Canvas", "Middle-drag", "Pan canvas"),
        doc ("Canvas", NME_SC_REROUTE,
             "Re-route: lift the cable off that end and drop it on another connector (Alt works too)"),
        doc ("Canvas", "Double-click-hold connector",
             "With Editor Options > Cables > Cable drag set to Clavia: lift its cable, like the re-route. In Clavia "
             "and Drag off a drop on the empty canvas removes it and Esc puts it back"),
        doc ("Canvas", "Drag connector",
             "With Cable drag set to Drag off: lift its cable (NME and Clavia: start a new cable)"),
        doc ("Canvas", "Shift+drag connector",
             "With Cable drag set to Drag off: start a new cable from a connector that already has one"),

        // Slots
        { A::SlotA, E, "Slots", "Switch to slot A (opens it if closed)", { k ('1', cmd) } },
        { A::SlotB, E, "Slots", "Switch to slot B", { k ('2', cmd) } },
        { A::SlotC, E, "Slots", "Switch to slot C", { k ('3', cmd) } },
        { A::SlotD, E, "Slots", "Switch to slot D", { k ('4', cmd) } },
        { A::ToggleSlotA, E, "Slots", "Show or hide slot A's sub-window", { k ('1', slotToggleMods) } },
        { A::ToggleSlotB, E, "Slots", "Show or hide slot B's sub-window", { k ('2', slotToggleMods) } },
        { A::ToggleSlotC, E, "Slots", "Show or hide slot C's sub-window", { k ('3', slotToggleMods) } },
        { A::ToggleSlotD, E, "Slots", "Show or hide slot D's sub-window", { k ('4', slotToggleMods) } },
        // F4 first: macOS owns F11 for Show Desktop (issue #55); F11 stays as an alias
        { A::FocusMode, E, "Slots", "Focus mode: blow the focused slot up, and back",
              { k (juce::KeyPress::F4Key), k (juce::KeyPress::F11Key) } },
        { A::ZenMode, E, "Slots", "Zen mode: panels away, every module zoomed to fill the area; again to restore",
              { k (juce::KeyPress::F6Key) } },
        { A::PerformanceMode, E, "Slots",
              "Performance mode: no panels, bars or cables, only the modules and the header macros; "
              "Esc or the same key to leave",
              { k (juce::KeyPress::F6Key, shift) } },
        doc ("Slots", "Maximise button", "The same, on that sub-window's title bar"),
        { A::MoveSlotLeft,  E, "Slots", "Move the focused slot to the tile on the left",
              { k (juce::KeyPress::leftKey,  cmd | shift) }, nullptr, true },
        { A::MoveSlotRight, E, "Slots", "Move the focused slot to the tile on the right",
              { k (juce::KeyPress::rightKey, cmd | shift) }, nullptr, true },
        { A::MoveSlotUp,    E, "Slots", "Move the focused slot up (2x2 only)",
              { k (juce::KeyPress::upKey,    cmd | shift) }, nullptr, true },
        { A::MoveSlotDown,  E, "Slots", "Move the focused slot down (2x2 only)",
              { k (juce::KeyPress::downKey,  cmd | shift) }, nullptr, true },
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
        doc ("Floaters", "Other letters, digits and signs", "Nothing, while Caps Lock is on (Shift+Z still resets the zoom)"),

        // Patch Mutator. Shift goes through: the letters have always matched in either case.
        { A::MutatorFocus1, M, "Mutator", "Focus Mother",  { k ('1', 0, true) } },
        { A::MutatorFocus2, M, "Mutator", "Focus child 1", { k ('2', 0, true) } },
        { A::MutatorFocus3, M, "Mutator", "Focus child 2", { k ('3', 0, true) } },
        { A::MutatorFocus4, M, "Mutator", "Focus child 3", { k ('4', 0, true) } },
        { A::MutatorFocus5, M, "Mutator", "Focus child 4", { k ('5', 0, true) } },
        { A::MutatorFocus6, M, "Mutator", "Focus child 5", { k ('6', 0, true) } },
        { A::MutatorFocus7, M, "Mutator", "Focus child 6", { k ('7', 0, true) } },
        { A::MutatorFocus8, M, "Mutator", "Focus Father",  { k ('8', 0, true) } },
        { A::MutatorToMother, M, "Mutator", "Copy the focused sound to Mother", { k ('O', 0, true) } },
        { A::MutatorToFather, M, "Mutator", "Copy the focused sound to Father", { k ('T', 0, true) } },
        { A::MutatorMutateFocused, M, "Mutator", "Mutate from the focused sound", { k ('E', 0, true) } },
        { A::MutatorMutate,      M, "Mutator", "Mutate: 6 children from Mother", { k ('U', 0, true) } },
        { A::MutatorRandomize,   M, "Mutator", "Randomize: 6 random children", { k ('N', 0, true) } },
        { A::MutatorInterpolate, M, "Mutator", "Interpolate Mother -> Father", { k ('I', 0, true) } },
        { A::MutatorCross,       M, "Mutator", "Cross Mother + Father", { k ('X', 0, true) } },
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
        { "Sub-window", "Randomize, Save and Save as, with their keys from the Edit and File groups, act on the "
                        "slot and the selection of the sub-window that has the focus." },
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
        for (const auto& k : keysOf (e.action))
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

juce::String displayText (const Key& key)
{
   #if JUCE_MAC
    juce::String out;
    if ((key.mods & juce::ModifierKeys::ctrlModifier) != 0) out << "Ctrl+";
    if ((key.mods & cmd) != 0)   out << "Cmd+";
    if ((key.mods & shift) != 0) out << "Shift+";
    if ((key.mods & alt) != 0)   out << "Alt+";
    return out + keyName (key.code);
   #else
    return describe (key);
   #endif
}

juce::String menuText (Action action)
{
    const auto& keys = keysOf (action);
    return keys.empty() ? juce::String() : describe (keys.front());
}

juce::String keyText (Action action)
{
    const auto& keys = keysOf (action);
    return keys.empty() ? juce::String() : displayText (keys.front());
}

juce::String windowText (const Entry& entry)
{
    if (entry.keysText != nullptr)
        return entry.keysText;
    juce::StringArray keys;
    for (const auto& k : keysOf (entry.action))
        keys.add (displayText (k));
    return keys.joinIntoString (", ");
}

// ── Changing the keys ────────────────────────────────────────────────────────

namespace
{
// Stable names for the user settings: an action's place in the enum may move, its name not.
struct Named { Action action; const char* id; };
const Named names[] = {
    { A::NewPatch, "file.new" }, { A::OpenPatch, "file.open" }, { A::Save, "file.save" },
    { A::SaveAs, "file.saveAs" }, { A::PresetBrowser, "file.presetBrowser" },
    { A::PatchSettings, "file.patchSettings" }, { A::SynthSettings, "file.synthSettings" },
    { A::MidiSetup, "file.midiSetup" }, { A::EditorOptions, "file.editorOptions" }, { A::Quit, "file.quit" },
    { A::Undo, "edit.undo" }, { A::Redo, "edit.redo" }, { A::SelectAll, "edit.selectAll" },
    { A::Cut, "edit.cut" }, { A::Copy, "edit.copy" }, { A::Paste, "edit.paste" },
    { A::Duplicate, "edit.duplicate" }, { A::DeleteSelection, "edit.delete" },
    { A::Randomize, "edit.randomize" }, { A::RandomizeGaussian, "edit.randomizeGaussian" },
    { A::ModuleHelp, "canvas.moduleHelp" }, { A::OverlayValues, "canvas.overlayValues" },
    { A::OverlayMorphGroups, "canvas.overlayMorphGroups" }, { A::OverlayKnobs, "canvas.overlayKnobs" },
    { A::OverlayMidiCtrls, "canvas.overlayMidiCtrls" }, { A::OverlayModuleCosts, "canvas.overlayModuleCosts" },
    { A::ZoomToSelection, "canvas.zoomToSelection" }, { A::ResetZoom, "canvas.resetZoom" },
    { A::ZoomIn, "canvas.zoomIn" }, { A::ZoomOut, "canvas.zoomOut" }, { A::CycleTheme, "canvas.cycleTheme" },
    { A::Wireframe, "canvas.wireframe" }, { A::HardwareLook, "canvas.hardwareLook" },
    { A::ToggleLeftPanel, "canvas.toggleInspector" }, { A::ToggleRightPanel, "canvas.toggleBrowser" },
    { A::ShakeCables, "canvas.shakeCables" }, { A::ToggleAllCables, "canvas.toggleCables" },
    { A::LockSlot, "canvas.lockSlot" },
    { A::SlotA, "slots.a" }, { A::SlotB, "slots.b" }, { A::SlotC, "slots.c" }, { A::SlotD, "slots.d" },
    { A::ToggleSlotA, "slots.toggleA" }, { A::ToggleSlotB, "slots.toggleB" },
    { A::ToggleSlotC, "slots.toggleC" }, { A::ToggleSlotD, "slots.toggleD" },
    { A::FocusMode, "slots.focusMode" }, { A::ZenMode, "slots.zenMode" },
    { A::PerformanceMode, "slots.performanceMode" },
    { A::MoveSlotLeft, "slots.moveLeft" }, { A::MoveSlotRight, "slots.moveRight" },
    { A::MoveSlotUp, "slots.moveUp" }, { A::MoveSlotDown, "slots.moveDown" },
    { A::KnobFloater, "floaters.knobs" }, { A::KeyboardFloater, "floaters.keyboard" },
    { A::PatchNotes, "floaters.patchNotes" }, { A::PatchMutator, "floaters.mutator" },
    { A::SysexMonitor, "floaters.sysexMonitor" },
    { A::MutatorFocus1, "mutator.focus1" }, { A::MutatorFocus2, "mutator.focus2" },
    { A::MutatorFocus3, "mutator.focus3" }, { A::MutatorFocus4, "mutator.focus4" },
    { A::MutatorFocus5, "mutator.focus5" }, { A::MutatorFocus6, "mutator.focus6" },
    { A::MutatorFocus7, "mutator.focus7" }, { A::MutatorFocus8, "mutator.focus8" },
    { A::MutatorToMother, "mutator.toMother" }, { A::MutatorToFather, "mutator.toFather" },
    { A::MutatorMutateFocused, "mutator.mutateFocused" }, { A::MutatorMutate, "mutator.mutate" },
    { A::MutatorRandomize, "mutator.randomize" }, { A::MutatorInterpolate, "mutator.interpolate" },
    { A::MutatorCross, "mutator.cross" }, { A::MutatorSaveToTemp, "mutator.saveToTemp" },
};

// What people changed, on top of the table. Message thread only, like every key handler.
std::map<Action, std::vector<Key>>& custom()
{
    static std::map<Action, std::vector<Key>> m;
    return m;
}

const std::vector<Key> noKeys;

bool sameKey (const Key& a, const Key& b)
{
    return a.code == b.code && a.mods == b.mods && a.shiftOptional == b.shiftOptional;
}

// Two keys some press would match both of
bool overlap (const Key& a, const Key& b)
{
    if (a.code != b.code)
        return false;
    auto answers = [] (const Key& k, int mods) { return k.mods == mods || (k.shiftOptional && (k.mods | shift) == mods); };
    return answers (a, b.mods) || answers (b, a.mods)
        || (a.shiftOptional && b.shiftOptional && (a.mods | shift) == (b.mods | shift));
}

void store (Action action, std::vector<Key> keys)
{
    const auto* e = find (action);
    bool asDefault = e != nullptr && e->keys.size() == keys.size();
    for (size_t i = 0; asDefault && i < keys.size(); ++i)
        asDefault = sameKey (keys[i], e->keys[i]);
    if (asDefault)
        custom().erase (action);
    else
        custom()[action] = std::move (keys);
}

bool isArrow (int code)
{
    return code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey
        || code == juce::KeyPress::upKey   || code == juce::KeyPress::downKey;
}
}

const char* idOf (Action action)
{
    for (const auto& n : names)
        if (n.action == action)
            return n.id;
    return "";
}

const std::vector<Key>& keysOf (Action action)
{
    auto it = custom().find (action);
    if (it != custom().end())
        return it->second;
    const auto* e = find (action);
    return e != nullptr ? e->keys : noKeys;
}

bool isCustom (Action action) { return custom().count (action) != 0; }
bool anyCustom()              { return ! custom().empty(); }

Key keyFromPress (const juce::KeyPress& press)
{
    const int mods = press.getModifiers().getRawFlags() & juce::ModifierKeys::allKeyboardModifiers;
    return { foldCode (press.getKeyCode(), mods), mods, false };
}

juce::String refusal (const Key& key, Scope scope)
{
    const int c = key.code;
    if (c == 0)
        return "That key cannot be read";
    if (c == juce::KeyPress::escapeKey)
        return "Escape is fixed: it cancels and clears";
    if (c == juce::KeyPress::returnKey)
        return "Enter is fixed: it opens Quick Add";
    if (c == juce::KeyPress::tabKey)
        return "Tab is fixed: it moves the keyboard focus";
    if (isArrow (c))
        return "The arrow keys are fixed: they nudge modules and move slots";
    if ((c == '+' || c == '-') && (key.mods & cmd) == 0)
        return "+ and - are fixed: they step the control under the pointer";
    if (scope == Scope::Mutator && (key.mods & (cmd | juce::ModifierKeys::ctrlModifier)) != 0)
        return "The Mutator's keys go without Ctrl: Ctrl keys are the editor's";
    for (const auto& e : entries())
        if (e.fixed && e.action != Action::None && e.scope == scope)
            for (const auto& k : keysOf (e.action))
                if (overlap (k, key))
                    return displayText (key) + " belongs to \"" + juce::String (e.label) + "\", which stays fixed";
    return {};
}

Action holderOf (const Key& key, Scope scope, Action except)
{
    for (const auto& e : entries())
    {
        if (e.action == Action::None || e.action == except || e.scope != scope)
            continue;
        for (const auto& k : keysOf (e.action))
            if (overlap (k, key))
                return e.action;
    }
    return Action::None;
}

bool setKey (Action action, size_t index, const Key& pressed)
{
    const auto* e = find (action);
    if (e == nullptr || e->fixed || index >= keysOf (action).size())
        return false;
    if (refusal (pressed, e->scope).isNotEmpty())
        return false;

    // The Mutator's letters answer in either case, as its own always have
    Key key = pressed;
    key.shiftOptional = e->scope == Scope::Mutator && key.mods == 0;

    auto mine = keysOf (action);
    const Key old = mine[index];
    if (sameKey (old, key))
        return true;

    // Already one of its own other keys: the two change places
    for (size_t j = 0; j < mine.size(); ++j)
        if (j != index && overlap (mine[j], key))
            mine[j] = old;

    // Another action's: that one takes the old key, so nothing is left without one
    const auto other = holderOf (key, e->scope, action);
    if (other != Action::None)
    {
        auto theirs = keysOf (other);
        for (auto& k : theirs)
            if (overlap (k, key))
                k = old;
        store (other, std::move (theirs));
    }

    mine[index] = key;
    store (action, std::move (mine));
    return true;
}

namespace
{
// Anything someone changed that now clashes, with the table or with itself, goes back to the
// defaults, until nothing does. Swaps undone halfway (a reset, or settings edited by hand) end here.
void dropClashes()
{
    for (bool clean = false; ! clean;)
    {
        clean = true;
        for (const auto& e : entries())
        {
            if (! isCustom (e.action))
                continue;
            const auto& keys = keysOf (e.action);
            bool clash = false;
            for (size_t i = 0; i < keys.size() && ! clash; ++i)
            {
                clash = holderOf (keys[i], e.scope, e.action) != Action::None;
                for (size_t j = i + 1; j < keys.size() && ! clash; ++j)
                    clash = overlap (keys[i], keys[j]);
            }
            if (clash)
            {
                custom().erase (e.action);
                clean = false;
                break;
            }
        }
    }
}
}

void resetKeys (Action action)
{
    // Its defaults may be somebody else's now: whatever took them goes back too
    custom().erase (action);
    dropClashes();
}

void resetAllKeys() { custom().clear(); }

juce::String saveCustomKeys()
{
    // "file.save=83:4:0|edit.redo=90:5:0,89:4:0": the key code, the modifier flags and
    // whether Shift may be held too
    juce::StringArray out;
    for (const auto& [action, keys] : custom())
    {
        juce::StringArray ks;
        for (const auto& k : keys)
            ks.add (juce::String (k.code) + ":" + juce::String (k.mods) + ":" + (k.shiftOptional ? "1" : "0"));
        out.add (juce::String (idOf (action)) + "=" + ks.joinIntoString (","));
    }
    return out.joinIntoString ("|");
}

void loadCustomKeys (const juce::String& saved)
{
    custom().clear();
    for (const auto& item : juce::StringArray::fromTokens (saved, "|", ""))
    {
        const auto id = item.upToFirstOccurrenceOf ("=", false, false).trim();
        Action action = Action::None;
        for (const auto& n : names)
            if (id == n.id)
                action = n.action;
        const auto* e = find (action);
        if (e == nullptr || e->fixed)
            continue;

        std::vector<Key> keys;
        for (const auto& t : juce::StringArray::fromTokens (item.fromFirstOccurrenceOf ("=", false, false), ",", ""))
        {
            const auto parts = juce::StringArray::fromTokens (t, ":", "");
            if (parts.size() != 3)
                break;
            const Key k { parts[0].getIntValue(), parts[1].getIntValue(), parts[2] == "1" };
            if (refusal (k, e->scope).isNotEmpty())
                break;
            keys.push_back (k);
        }
        // One key for each of the table's: that is all the window can change
        if (keys.size() == e->keys.size())
            store (action, std::move (keys));
    }

    dropClashes();
}
}
