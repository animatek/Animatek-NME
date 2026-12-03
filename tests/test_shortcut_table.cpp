#include <doctest.h>
#include "ui/ShortcutTable.h"

#include <set>

// Issue #110, step 1: every shortcut in one table, which the handlers, the Keyboard Shortcuts
// window and the menus all read.

using Shortcuts::Action;
using Shortcuts::Scope;

namespace
{
constexpr int cmd   = juce::ModifierKeys::commandModifier;
constexpr int shift = juce::ModifierKeys::shiftModifier;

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
    CHECK (textOf (Action::Cut) == "Ctrl+X / C / V");
}

