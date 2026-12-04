#include <doctest.h>
#include "ui/ShortcutTable.h"

#include <set>

// Issue #110: every shortcut in one table, which the handlers, the Keyboard Shortcuts window and
// the menus all read (step 1); and the keys people change on top of it (step 2).

using Shortcuts::Action;
using Shortcuts::Scope;

namespace
{
constexpr int cmd   = juce::ModifierKeys::commandModifier;
constexpr int shift = juce::ModifierKeys::shiftModifier;
constexpr int alt   = juce::ModifierKeys::altModifier;

Action press (int code, int mods = 0, Scope scope = Scope::Editor)
{
    return Shortcuts::match (juce::KeyPress (code, juce::ModifierKeys (mods), 0), scope);
}

// The modifier sets a key answers to
std::set<int> modsOf (const Shortcuts::Key& k)
{
    std::set<int> out { k.mods };
    if (k.shiftOptional)
        out.insert (k.mods | shift);
    return out;
}
}

TEST_CASE ("every action is in the table once, with a key")
{
    for (int a = static_cast<int> (Action::None) + 1; a <= static_cast<int> (Action::MutatorSaveToTemp); ++a)
    {
        int count = 0;
        for (const auto& e : Shortcuts::entries())
            if (static_cast<int> (e.action) == a)
            {
                ++count;
                CHECK_MESSAGE (! e.keys.empty(), "action " << a << " has no key");
            }
        CHECK_MESSAGE (count == 1, "action " << a << " appears " << count << " times");
    }
}

TEST_CASE ("no two actions share a key in the same scope")
{
    const auto& table = Shortcuts::entries();
    for (size_t i = 0; i < table.size(); ++i)
        for (size_t j = i + 1; j < table.size(); ++j)
        {
            const auto& a = table[i];
            const auto& b = table[j];
            if (a.action == Action::None || b.action == Action::None || a.scope != b.scope)
                continue;
            for (const auto& ka : a.keys)
                for (const auto& kb : b.keys)
                {
                    if (ka.code != kb.code)
                        continue;
                    for (int m : modsOf (ka))
                        CHECK_MESSAGE (modsOf (kb).count (m) == 0,
                                       Shortcuts::describe (ka) << " is both " << static_cast<int> (a.action)
                                           << " and " << static_cast<int> (b.action));
                }
        }
}

TEST_CASE ("the window's rows are where they belong")
{
    std::set<juce::String> groupNames;
    for (const auto& g : Shortcuts::groups())
        groupNames.insert (g.name);

    const char* previousGroup = nullptr;
    for (const auto& e : Shortcuts::entries())
    {
        CHECK (groupNames.count (e.group) == 1);
        // A line with no text of its own is shown in the one above it, of its own group
        if (e.label == nullptr)
            CHECK ((previousGroup != nullptr && juce::String (previousGroup) == e.group));
        // A row of the window only has something to show
        if (e.action == Action::None)
            CHECK ((e.keysText != nullptr && e.label != nullptr));
        previousGroup = e.group;
    }
}

TEST_CASE ("Escape, Enter and the arrows stay fixed")
{
    bool escape = false, enter = false, arrows = false;
    for (const auto& e : Shortcuts::entries())
    {
        if (e.keysText == nullptr)
            continue;
        const juce::String text (e.keysText);
        escape = escape || (text == "Escape" && e.fixed);
        enter  = enter  || (text.startsWith ("Enter") && e.fixed);
        arrows = arrows || (text == "Arrow keys" && e.fixed);
    }
    CHECK (escape);
    CHECK (enter);
    CHECK (arrows);

    for (const auto& e : Shortcuts::entries())
        for (const auto& k : e.keys)
            if (k.code == juce::KeyPress::leftKey || k.code == juce::KeyPress::rightKey
                || k.code == juce::KeyPress::upKey || k.code == juce::KeyPress::downKey
                || k.code == juce::KeyPress::escapeKey || k.code == juce::KeyPress::returnKey)
                CHECK (e.fixed);
}

TEST_CASE ("keys are read in either case and with their aliases")
{
    CHECK (press ('s', cmd) == Action::Save);
    CHECK (press ('S', cmd | shift) == Action::SaveAs);
    CHECK (press ('s', cmd | shift) == Action::SaveAs);
    CHECK (press ('z', cmd) == Action::Undo);
    CHECK (press ('Z', cmd | shift) == Action::Redo);
    CHECK (press ('y', cmd) == Action::Redo);
    CHECK (press (juce::KeyPress::F3Key) == Action::OverlayModuleCosts);
    CHECK (press (juce::KeyPress::F10Key) == Action::OverlayModuleCosts);
    CHECK (press (juce::KeyPress::F11Key) == Action::FocusMode);
    CHECK (press (juce::KeyPress::F6Key, shift) == Action::PerformanceMode);
    CHECK (press (juce::KeyPress::deleteKey) == Action::DeleteSelection);
    CHECK (press (juce::KeyPress::backspaceKey) == Action::DeleteSelection);
}

TEST_CASE ("plain letters, and letters with Ctrl, are different actions")
{
    CHECK (press ('c') == Action::ToggleAllCables);
    CHECK (press ('c', cmd) == Action::Copy);
    CHECK (press ('z') == Action::ZoomToSelection);
    CHECK (press ('Z', shift) == Action::ResetZoom);
    CHECK (press ('s') == Action::ShakeCables);
    CHECK (press ('q') == Action::None);
}

TEST_CASE ("zoom takes plus and minus however the layout delivers them")
{
    CHECK (press ('+', cmd) == Action::ZoomIn);
    CHECK (press ('+', cmd | shift) == Action::ZoomIn);   // Shift+= on most layouts
    CHECK (press ('=', cmd) == Action::ZoomIn);
    CHECK (press (juce::KeyPress::numberPadAdd, cmd) == Action::ZoomIn);
    CHECK (press ('-', cmd) == Action::ZoomOut);
    CHECK (press (0xad, cmd) == Action::ZoomOut);          // the keypad minus on X11
    CHECK (press ('+') == Action::None);                  // without Ctrl it steps a control
}

#if ! JUCE_MAC
TEST_CASE ("X11's stand-ins for digits under Ctrl")
{
    CHECK (press (0x7f, cmd) == Action::PatchMutator);     // Ctrl+8 arrives as DEL
    CHECK (press ('!', cmd | shift) == Action::ToggleSlotA);
    CHECK (press ('"', cmd | shift) == Action::ToggleSlotB);   // Spanish
    CHECK (press ('@', cmd | shift) == Action::ToggleSlotB);   // US
    CHECK (press (0xB7, cmd | shift) == Action::ToggleSlotC);  // Spanish middle dot
    CHECK (press ('$', cmd | shift) == Action::ToggleSlotD);
    CHECK (press ('1', cmd) == Action::SlotA);
}

TEST_CASE ("the menus show the keys as they always have")
{
    CHECK (Shortcuts::menuText (Action::Save) == "Ctrl+S");
    CHECK (Shortcuts::menuText (Action::SaveAs) == "Ctrl+Shift+S");
    CHECK (Shortcuts::menuText (Action::Redo) == "Ctrl+Shift+Z");
    CHECK (Shortcuts::menuText (Action::EditorOptions) == "Ctrl+,");
    CHECK (Shortcuts::menuText (Action::ZoomIn) == "Ctrl++");
    CHECK (Shortcuts::menuText (Action::ZoomOut) == "Ctrl+-");
    CHECK (Shortcuts::menuText (Action::ResetZoom) == "Shift+Z");
    CHECK (Shortcuts::menuText (Action::MoveSlotLeft) == "Ctrl+Shift+Left");
    CHECK (Shortcuts::menuText (Action::PerformanceMode) == "Shift+F6");
    CHECK (Shortcuts::menuText (Action::ToggleSlotA) == "Ctrl+Shift+1");
    CHECK (Shortcuts::menuText (Action::Wireframe) == "Ctrl+W");
    CHECK (Shortcuts::menuText (Action::OverlayModuleCosts) == "F3");
}
#endif

TEST_CASE ("the Mutator's letters are its own")
{
    CHECK (press ('o', 0, Scope::Mutator) == Action::MutatorToMother);
    CHECK (press ('O', shift, Scope::Mutator) == Action::MutatorToMother);
    CHECK (press ('3', 0, Scope::Mutator) == Action::MutatorFocus3);
    CHECK (press ('s', 0, Scope::Mutator) == Action::MutatorSaveToTemp);
    CHECK (press ('o') == Action::None);                       // nothing in the editor
    CHECK (press ('s', cmd, Scope::Mutator) == Action::None);  // Ctrl keys are the editor's
}

TEST_CASE ("the window's key texts")
{
    auto textOf = [] (Action a) { return Shortcuts::windowText (*Shortcuts::find (a)); };
    CHECK (textOf (Action::Redo) == "Ctrl+Shift+Z, Ctrl+Y");
    CHECK (textOf (Action::DeleteSelection) == "Delete, Backspace");
    CHECK (textOf (Action::OverlayModuleCosts) == "F3, F10");
    CHECK (textOf (Action::FocusMode) == "F4, F11");
    CHECK (textOf (Action::Cut) == "Ctrl+X");
}


// ── Step 2: changing the keys ────────────────────────────────────────────────

namespace
{
Shortcuts::Key key (int code, int mods = 0) { return { code, mods, false }; }

// No action without a key, and no key with two actions in one scope
void checkConsistent()
{
    const auto& table = Shortcuts::entries();
    for (const auto& e : table)
        if (e.action != Action::None)
            CHECK_MESSAGE (! Shortcuts::keysOf (e.action).empty(), Shortcuts::idOf (e.action) << " lost its keys");
    for (const auto& e : table)
    {
        if (e.action == Action::None)
            continue;
        for (const auto& k : Shortcuts::keysOf (e.action))
            CHECK_MESSAGE (Shortcuts::holderOf (k, e.scope, e.action) == Action::None,
                           Shortcuts::describe (k) << " of " << Shortcuts::idOf (e.action) << " is shared");
    }
}

struct Fresh
{
    Fresh()  { Shortcuts::resetAllKeys(); }
    ~Fresh() { Shortcuts::resetAllKeys(); }
};
}

TEST_CASE ("every action has its own name for the settings")
{
    std::set<juce::String> ids;
    for (const auto& e : Shortcuts::entries())
        if (e.action != Action::None)
        {
            const juce::String id (Shortcuts::idOf (e.action));
            CHECK_MESSAGE (id.isNotEmpty(), "action " << static_cast<int> (e.action) << " has no name");
            CHECK_MESSAGE (ids.insert (id).second, id << " is used twice");
        }
}

TEST_CASE ("a free key is taken as it is")
{
    Fresh fresh;
    CHECK (Shortcuts::setKey (Action::Save, 0, key ('K', cmd)));
    CHECK (Shortcuts::isCustom (Action::Save));
    CHECK (press ('k', cmd) == Action::Save);
    CHECK (press ('s', cmd) == Action::None);
   #if ! JUCE_MAC
    CHECK (Shortcuts::menuText (Action::Save) == "Ctrl+K");
   #endif
    checkConsistent();
}

TEST_CASE ("a key another action has is swapped, never taken away")
{
    Fresh fresh;
    CHECK (Shortcuts::setKey (Action::Save, 0, key ('O', cmd)));
    CHECK (press ('o', cmd) == Action::Save);
    CHECK (press ('s', cmd) == Action::OpenPatch);   // Open got Save's old key
    CHECK (Shortcuts::isCustom (Action::OpenPatch));
    checkConsistent();

    // Swapping back leaves both as they came
    CHECK (Shortcuts::setKey (Action::Save, 0, key ('S', cmd)));
    CHECK (! Shortcuts::isCustom (Action::Save));
    CHECK (! Shortcuts::isCustom (Action::OpenPatch));
}

TEST_CASE ("one of several keys changes alone")
{
    Fresh fresh;
    CHECK (Shortcuts::setKey (Action::Redo, 1, key ('J', cmd)));   // Ctrl+Y -> Ctrl+J
    CHECK (press ('z', cmd | shift) == Action::Redo);
    CHECK (press ('j', cmd) == Action::Redo);
    CHECK (press ('y', cmd) == Action::None);

    // Its own other key: the two change places
    CHECK (Shortcuts::setKey (Action::Redo, 0, key ('J', cmd)));
    CHECK (Shortcuts::keysOf (Action::Redo).size() == 2);
    checkConsistent();
}

TEST_CASE ("the fixed keys and rows cannot be given")
{
    Fresh fresh;
    CHECK (Shortcuts::refusal (key (juce::KeyPress::escapeKey), Scope::Editor).isNotEmpty());
    CHECK (Shortcuts::refusal (key (juce::KeyPress::returnKey), Scope::Editor).isNotEmpty());
    CHECK (Shortcuts::refusal (key (juce::KeyPress::leftKey, cmd), Scope::Editor).isNotEmpty());
    CHECK (Shortcuts::refusal (key ('+'), Scope::Editor).isNotEmpty());
    CHECK (Shortcuts::refusal (key ('K', cmd), Scope::Mutator).isNotEmpty());
    CHECK (Shortcuts::refusal (key ('K', cmd), Scope::Editor).isEmpty());

    CHECK (! Shortcuts::setKey (Action::Save, 0, key (juce::KeyPress::escapeKey)));
    CHECK (! Shortcuts::setKey (Action::MoveSlotLeft, 0, key ('K', cmd)));   // a fixed row
    CHECK (! Shortcuts::setKey (Action::Save, 3, key ('K', cmd)));           // no such key
    CHECK (! Shortcuts::anyCustom());
}

TEST_CASE ("the Mutator's new letters answer in either case")
{
    Fresh fresh;
    CHECK (Shortcuts::setKey (Action::MutatorRandomize, 0, key ('K')));
    CHECK (press ('k', 0, Scope::Mutator) == Action::MutatorRandomize);
    CHECK (press ('K', shift, Scope::Mutator) == Action::MutatorRandomize);
    CHECK (press ('k') == Action::None);   // and nothing in the editor
    checkConsistent();
}

TEST_CASE ("putting a key back undoes the swap it made")
{
    Fresh fresh;
    // A chain of three: Save takes Open's, Open's old goes to... and back again
    CHECK (Shortcuts::setKey (Action::Save, 0, key ('O', cmd)));
    CHECK (Shortcuts::setKey (Action::OpenPatch, 0, key ('N', cmd)));
    CHECK (Shortcuts::anyCustom());
    checkConsistent();

    Shortcuts::resetKeys (Action::Save);
    checkConsistent();
    CHECK (press ('s', cmd) == Action::Save);

    Shortcuts::resetAllKeys();
    CHECK (! Shortcuts::anyCustom());
    CHECK (press ('o', cmd) == Action::OpenPatch);
    CHECK (press ('n', cmd) == Action::NewPatch);
}

TEST_CASE ("the changed keys survive the user settings")
{
    Fresh fresh;
    CHECK (Shortcuts::setKey (Action::Save, 0, key ('O', cmd)));
    CHECK (Shortcuts::setKey (Action::Redo, 1, key ('J', cmd)));
    CHECK (Shortcuts::setKey (Action::MutatorCross, 0, key ('K')));
    const auto saved = Shortcuts::saveCustomKeys();
    CHECK (saved.contains ("file.save="));

    Shortcuts::resetAllKeys();
    Shortcuts::loadCustomKeys (saved);
    CHECK (press ('o', cmd) == Action::Save);
    CHECK (press ('s', cmd) == Action::OpenPatch);
    CHECK (press ('j', cmd) == Action::Redo);
    CHECK (press ('K', shift, Scope::Mutator) == Action::MutatorCross);
    CHECK (Shortcuts::saveCustomKeys() == saved);
    checkConsistent();
}

TEST_CASE ("broken or clashing settings fall back to the defaults")
{
    Fresh fresh;
    Shortcuts::loadCustomKeys ("nonsense|no.such.action=75:4:0|file.save=|edit.undo=1:2|file.new=27:0:0");
    CHECK (! Shortcuts::anyCustom());

    // Half a swap, as a hand edit would leave it: Save on Open's key, Open untouched
    Shortcuts::loadCustomKeys ("file.save=" + juce::String ((int) 'O') + ":" + juce::String (cmd) + ":0");
    CHECK (! Shortcuts::isCustom (Action::Save));
    CHECK (press ('o', cmd) == Action::OpenPatch);

    // A fixed row is not in anybody's settings to change
    Shortcuts::loadCustomKeys ("slots.moveLeft=75:" + juce::String (cmd) + ":0");
    CHECK (! Shortcuts::anyCustom());
    checkConsistent();
}

TEST_CASE ("any run of changes keeps every action with a key")
{
    Fresh fresh;
    juce::Random rng (110);
    std::vector<Action> actions;
    for (const auto& e : Shortcuts::entries())
        if (e.action != Action::None && ! e.fixed)
            actions.push_back (e.action);

    const int codes[] = { 'A', 'B', 'K', 'O', 'S', 'Z', '1', '5', juce::KeyPress::F2Key, juce::KeyPress::F6Key };
    const int modSets[] = { 0, cmd, cmd | shift, shift, alt };
    for (int i = 0; i < 2000; ++i)
    {
        const auto a = actions[static_cast<size_t> (rng.nextInt (static_cast<int> (actions.size())))];
        if (rng.nextInt (20) == 0)
        {
            Shortcuts::resetKeys (a);
            continue;
        }
        const auto n = Shortcuts::keysOf (a).size();
        Shortcuts::setKey (a, static_cast<size_t> (rng.nextInt (static_cast<int> (n))),
                           key (codes[rng.nextInt (10)], modSets[rng.nextInt (5)]));
    }
    checkConsistent();

    const auto saved = Shortcuts::saveCustomKeys();
    Shortcuts::resetAllKeys();
    Shortcuts::loadCustomKeys (saved);
    CHECK (Shortcuts::saveCustomKeys() == saved);
}
