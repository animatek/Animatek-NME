#pragma once

#include "AppTheme.h"
#include <juce_gui_basics/juce_gui_basics.h>

// A search field with a list under it, opened where the pointer is: type to filter, arrows or hover
// to navigate, Enter or a click to choose, Escape or a click outside to close. Closing it deletes it.
// Which rows there are and what choosing one does is up to each kind: Quick Add, the MIDI controllers.
class SearchPopup : public juce::Component,
                    public juce::TextEditor::Listener,
                    public juce::KeyListener,
                    private juce::ComponentListener
{
public:
    ~SearchPopup() override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

    // TextEditor::Listener
    void textEditorTextChanged(juce::TextEditor&) override { refilter(); }
    void textEditorReturnKeyPressed(juce::TextEditor&) override { confirmSelection(); }
    void textEditorEscapeKeyPressed(juce::TextEditor&) override { dismiss(); }

    // KeyListener (for arrow keys)
    using juce::Component::keyPressed;
    bool keyPressed(const juce::KeyPress& key, juce::Component* origin) override;

    // Mouse: click a row to choose it, hover to select; registered as a global mouse
    // listener so a click anywhere outside the popup dismisses it
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    void inputAttemptWhenModal() override { dismiss(); }

    void grabFocusNow() { searchField.grabKeyboardFocus(); }

protected:
    const int popupWidth = AppTheme::uiSize(400);
    const int rowHeight  = AppTheme::uiSize(30);

    // `hint`: what the empty field says. `nothingFound`: what the list says when no row is left.
    SearchPopup(const juce::String& hint, const juce::String& nothingFound, int maxVisibleRows);

    // Fills the list and puts it on screen, as close to `screenPos` as it fits: inside `parent`, or
    // in a window of its own without one. It asks for the rows, so each kind calls it at the end of
    // its own constructor.
    void openAt(juce::Point<int> screenPos, juce::Component* parent);
    void refilter();
    void selectRow(int row);   // scrolls it into view

    // The rows for this text, and which one starts out selected (-1: none).
    virtual int filter(const juce::String& text) = 0;
    virtual int rowCount() const = 0;
    virtual void paintRow(juce::Graphics& g, int row, juce::Rectangle<int> area, bool isSelected) = 0;
    virtual void choose(int row) = 0;
    // A row that is only there to be read is never highlighted, and choosing it does nothing.
    virtual bool canChoose(int /*row*/) const { return true; }
    // True when the click was for something of the row's own (Quick Add's star).
    virtual bool clickInRow(int /*row*/, juce::Point<int> /*pos*/) { return false; }

private:
    // A plugin's window may be closed with the popup open inside it
    void componentBeingDeleted(juce::Component&) override { delete this; }

    const int fieldHeight = AppTheme::uiSize(48);

    void confirmSelection();
    void dismiss();
    int totalHeight(int rows) const;
    int rowIndexAt(juce::Point<int> localPos) const;  // -1 if not on a row

    const juce::String hint, nothingFound;
    int maxVisible;
    juce::TextEditor searchField;
    int selectedIdx = -1;
    int scrollOffset = 0;  // index of the first visible row
    juce::Time lastMouseDownTime;  // dedup: events arrive direct AND via global listener
    juce::Point<int> lastMousePos;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SearchPopup)
};
