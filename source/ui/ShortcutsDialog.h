#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AppTheme.h"
#include "FlatCloseButton.h"
#include "ShortcutTable.h"
#include <functional>
#include <vector>

// Keyboard Shortcuts, laid out like Editor Options: the groups (File, Edit, Canvas...) in a list at the
// left, the shortcuts of the one chosen at the right with the action on the left and the keys on the
// right, and a filter on top that searches every group at once.
//
// The keys can be changed there (#110): click a key cap and press the new combination, Esc cancels.
// A key another action has is offered as a swap, so no action is ever left without one; the fixed
// rows (Escape, Enter, the arrows, the gestures) are not clickable. The arrow beside a changed row
// puts its keys back, and Restore Defaults puts back all of them.
class ShortcutsDialog : public juce::Component
{
public:
    ShortcutsDialog();

    // Closes it from outside, as its own close does; a second press of what opened it
    void dismiss() { close(); }
    // For the picture-taking run: which group shows, and what the filter says
    void showGroupForSnapshot (int index) { showGroup (index); }
    void setFilterForSnapshot (const juce::String& t) { filter.setText (t, juce::dontSendNotification); rebuildLines(); }
    // ...and a key being taught, as a click on its cap starts it
    void learnForSnapshot (Shortcuts::Action action, int cap) { rebuildLines(); startLearning (action, cap); }

    // After any change of keys, for whoever keeps them (the user settings) and shows them (the menus)
    std::function<void()> onKeysChanged;

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override { AppTheme::drawWindowFrame (g, getLocalBounds()); }
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { draggingWindow = false; }

    // Opens it on the desktop, centred on the parent's window
    static ShortcutsDialog* show (juce::Component* parent);

private:
    using Action = Shortcuts::Action;

    // What the list shows now: a heading, a shortcut or a line of explanation
    struct Line
    {
        enum Kind { Heading, Shortcut, Note } kind;
        juce::String a, b;              // Shortcut: the keys, then the action's text
        Action action = Action::None;   // None: a row that only documents
        bool editable = false;
        bool custom = false;
    };

    class List : public juce::Component
    {
    public:
        explicit List (ShortcutsDialog& o) : owner (o) {}
        void paint (juce::Graphics& g) override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent& e) override;

        std::vector<Line> lines;
        static int heightOf (const Line& l);
        int totalHeight() const;

    private:
        // Where a line's key caps (right to left: the last alternative first) and its reset arrow are
        struct Layout { std::vector<juce::Rectangle<float>> caps; juce::Rectangle<float> reset; int textRight = 0; };
        Layout layoutOf (const Line& l, juce::Rectangle<int> row) const;
        juce::StringArray capTexts (const Line& l) const;
        // The line under a point, and its row; -1 if none
        int lineAt (juce::Point<int> p, juce::Rectangle<int>& row) const;

        ShortcutsDialog& owner;
        int hoverLine = -1, hoverCap = -1;
        bool hoverReset = false;
    };

    void close();
    void showGroup (int index);
    void rebuildLines();
    juce::Rectangle<int> groupButtonBounds (int index) const;
    juce::Rectangle<int> restoreButtonBounds() const;

    // Changing a key
    void startLearning (Action action, int cap);
    void stopLearning();
    void learn (const juce::KeyPress& press);
    void applyPending();
    void keysChanged (const juce::String& message);
    void say (const juce::String& message, bool warning = false);

    static constexpr int dialogW = 880, dialogH = 640, titleBarH = 40, sidebarW = 200, footerH = 52;

    FlatCloseButton closeButton;
    juce::TextEditor filter;
    juce::Viewport viewport;
    List list { *this };
    juce::TextButton swapButton { "Swap" }, cancelButton { "Cancel" };
    juce::ComponentDragger dragger;
    bool draggingWindow = false;
    int group = 0;

    Action learning = Action::None;   // the action whose key is being changed
    int learningCap = -1;             // which of its keys

    // A key someone else has, waiting for Swap or Cancel
    struct Pending { Action action = Action::None; int cap = -1; Shortcuts::Key key; } pending;

    juce::String message;
    bool messageIsWarning = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShortcutsDialog)
};
