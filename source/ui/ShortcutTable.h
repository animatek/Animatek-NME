#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

// Every keyboard shortcut of the editor, in one table (issue #110).
//
// The handlers (MainComponent, the canvas, the overlays, the Mutator) ask the table which
// action a key press means and run the ones they know; the Keyboard Shortcuts window and the
// menus read their key texts from it. So the keys, the window and the menus can no longer
// drift apart.
//
// Step 2: people can change the keys in the Keyboard Shortcuts window. The table holds the
// defaults; what someone changed is kept on top of it (setKey, saved with saveCustomKeys in the
// user settings), and match/keysOf/menuText read the two together. No action is ever left
// without a key, and the fixed rows (Escape, Enter, the arrows) cannot be changed.
//
// Rows with no action are documentation only: mouse gestures, and the keys that stay fixed
// whatever happens (Escape, Enter, the arrows), which their handlers test for themselves.
namespace Shortcuts
{
enum class Action
{
    None,

    // File
    NewPatch, OpenPatch, Save, SaveAs, PresetBrowser, PatchSettings, SynthSettings,
    MidiSetup, EditorOptions, Quit,

    // Edit
    Undo, Redo, SelectAll, Cut, Copy, Paste, Duplicate, DeleteSelection,
    Randomize, RandomizeGaussian,

    // Canvas
    ModuleHelp, OverlayValues, OverlayMorphGroups, OverlayKnobs, OverlayMidiCtrls, OverlayModuleCosts,
    ZoomToSelection, ResetZoom, ZoomIn, ZoomOut, CycleTheme, Wireframe, HardwareLook,
    ToggleLeftPanel, ToggleRightPanel, ShakeCables, ToggleAllCables, LockSlot,

    // Slots
    SlotA, SlotB, SlotC, SlotD,
    ToggleSlotA, ToggleSlotB, ToggleSlotC, ToggleSlotD,
    FocusMode, ZenMode, PerformanceMode,
    MoveSlotLeft, MoveSlotRight, MoveSlotUp, MoveSlotDown,

    // Floaters
    KnobFloater, KeyboardFloater, PatchNotes, PatchMutator, SysexMonitor,

    // Patch Mutator window
    MutatorFocus1, MutatorFocus2, MutatorFocus3, MutatorFocus4,
    MutatorFocus5, MutatorFocus6, MutatorFocus7, MutatorFocus8,
    MutatorToMother, MutatorToFather, MutatorMutateFocused, MutatorMutate,
    MutatorRandomize, MutatorInterpolate, MutatorCross, MutatorSaveToTemp,
};

// Where a key is looked up. The editor's handlers fall through to one another (a key the canvas
// does not take reaches the main window), so they share one space; the Mutator window keeps its
// own letters, which mean nothing anywhere else.
enum class Scope { Editor, Mutator };

struct Key
{
    int code = 0;              // upper case for letters; '+' and '-' stand for their families
    int mods = 0;              // juce::ModifierKeys flags; commandModifier is Cmd on macOS, Ctrl elsewhere
    bool shiftOptional = false;   // matches with Shift held as well (Ctrl++ needs Shift on most layouts)
};

struct Entry
{
    Action action = Action::None;     // None: a row of the window only
    Scope scope = Scope::Editor;
    const char* group = "";           // the window's group
    const char* label = nullptr;      // the window's text
    std::vector<Key> keys;            // defaults; the first is the one the menus show
    const char* keysText = nullptr;   // a documentation row's keys (gestures, fixed keys)
    bool fixed = false;               // not to be reassigned (Escape, Enter, arrows)
};

struct Group { const char* name; const char* note; };

const std::vector<Entry>& entries();
const std::vector<Group>& groups();

// The entry of an action; nullptr for None
const Entry* find(Action action);
// The name it is saved under in the user settings ("file.save"); stable across versions
const char* idOf(Action action);

// The keys an action answers to now: someone's own, or the table's defaults
const std::vector<Key>& keysOf(Action action);
bool isCustom(Action action);

// What a key press means in that scope, None if nothing. The key is read the way the platform
// delivers it (X11 hands over Ctrl+8 as DEL and Ctrl+Shift+1 as '!', the keypad minus as a soft
// hyphen) and folded onto the table's keys.
Action match(const juce::KeyPress& key, Scope scope);

// "Ctrl+Shift+S". Ctrl on every platform, as the menus have always written it: the macOS menus
// turn it into the Command symbol.
juce::String describe(const Key& key);
// The same for people to read: "Cmd+Shift+S" on macOS, where Control is "Ctrl"
juce::String displayText(const Key& key);
// The first key of an action, for its menu item
juce::String menuText(Action action);
// The first key of an action, for a tooltip or a message ("Inspector (Ctrl+I)")
juce::String keyText(Action action);
// The keys column of the window for an entry, alternatives separated by ", "
juce::String windowText(const Entry& entry);

// ── Changing the keys (step 2) ───────────────────────────────────────────────

// A key press as the table writes keys: folded the way match folds it
Key keyFromPress(const juce::KeyPress& press);

// Why that key cannot be given to anything in that scope ("Escape is fixed"); empty if it can
juce::String refusal(const Key& key, Scope scope);

// The other action of that scope that already answers to the key; None if it is free
Action holderOf(const Key& key, Scope scope, Action except = Action::None);

// Gives an action's key number `index` (0 = the first, the one the menus show) a new key.
// If another action had it, it takes the old key instead (a swap), so nothing is left without
// a key. Returns false, changing nothing, if the key is refused or the index is out of range.
bool setKey(Action action, size_t index, const Key& key);
void resetKeys(Action action);
void resetAllKeys();
bool anyCustom();

// What someone changed, as one line for the user settings, and back. Unknown names, broken
// keys and anything that would clash are skipped on the way in.
juce::String saveCustomKeys();
void loadCustomKeys(const juce::String& saved);

// The user settings key they are kept under
inline constexpr const char* settingsKey = "customShortcuts";
}
