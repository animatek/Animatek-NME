#include "SearchPopup.h"
#include "AppTheme.h"

SearchPopup::SearchPopup(const juce::String& hint_, const juce::String& nothingFound_, int maxVisibleRows)
    : hint(hint_), nothingFound(nothingFound_), maxVisible(maxVisibleRows)
{
    searchField.setFont(juce::Font(AppTheme::uiFont(14.0f)));
    searchField.setIndents(12, 0);
    searchField.setJustification(juce::Justification::centredLeft);
    searchField.setColour(juce::TextEditor::backgroundColourId, AppTheme::palette().inputBackground);
    searchField.setColour(juce::TextEditor::textColourId, AppTheme::palette().textPrimary);
    searchField.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    searchField.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    searchField.addListener(this);
    searchField.addKeyListener(this);
    addAndMakeVisible(searchField);
}

SearchPopup::~SearchPopup()
{
    juce::Desktop::getInstance().removeGlobalMouseListener(this);
    if (auto* parent = getParentComponent())
        parent->removeComponentListener(this);
}

void SearchPopup::openAt(juce::Point<int> screenPos, juce::Component* parent)
{
    refilter();

    juce::Rectangle<int> room;
    if (parent != nullptr)
    {
        room = parent->getLocalBounds();
        screenPos = parent->getLocalPoint(nullptr, screenPos);
        parent->addChildComponent(this);
        parent->addComponentListener(this);
    }
    else
    {
        // Add as desktop component (screen coordinates)
        addToDesktop(juce::ComponentPeer::windowIsTemporary
                     | juce::ComponentPeer::windowHasDropShadow);

        // Clamp to the screen the mouse is actually on (not the primary display, or
        // the popup jumps to another monitor on a multi-head setup).
        const auto& displays = juce::Desktop::getInstance().getDisplays();
        auto* display = displays.getDisplayForPoint(screenPos);
        if (display == nullptr)
            display = displays.getPrimaryDisplay();
        room = display ? display->userArea : juce::Rectangle<int>(0, 0, 1920, 1080);
    }

    // Never more rows than fit there: a plugin's window can be smaller than the whole list
    if (const int fit = (room.getHeight() - totalHeight(0)) / rowHeight; fit < maxVisible)
    {
        maxVisible = juce::jmax(1, fit);
        refilter();
    }
    int px = juce::jlimit(room.getX(), juce::jmax(room.getX(), room.getRight()  - getWidth()),  screenPos.x);
    int py = juce::jlimit(room.getY(), juce::jmax(room.getY(), room.getBottom() - getHeight()), screenPos.y);
    setTopLeftPosition(px, py);
    lastMousePos = juce::Desktop::getMousePosition();
    setVisible(true);

    // Dismiss on any click outside the popup (see mouseDown)
    juce::Desktop::getInstance().addGlobalMouseListener(this);
}

int SearchPopup::totalHeight(int rows) const
{
    return fieldHeight + rows * rowHeight + 4;
}

void SearchPopup::refilter()
{
    selectedIdx = filter(searchField.getText());
    if (selectedIdx >= 0 && (selectedIdx >= rowCount() || !canChoose(selectedIdx)))
        selectedIdx = -1;
    scrollOffset = juce::jlimit(0, juce::jmax(0, rowCount() - maxVisible), selectedIdx - maxVisible / 2);
    setSize(popupWidth, totalHeight(juce::jlimit(1, maxVisible, rowCount())));
    repaint();
}

void SearchPopup::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour(AppTheme::palette().backgroundPanel);
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(AppTheme::palette().borderColor);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    // Separator under search field
    g.setColour(AppTheme::palette().borderColor);
    g.fillRect(10, fieldHeight, popupWidth - 20, 1);

    // The rows on view (a window of maxVisible starting at scrollOffset)
    int y = fieldHeight + 1;
    const int visible = juce::jmin(rowCount() - scrollOffset, maxVisible);
    for (int v = 0; v < visible; ++v)
    {
        const int i = scrollOffset + v;
        const juce::Rectangle<int> row(0, y, popupWidth, rowHeight);
        if (i == selectedIdx)
        {
            g.setColour(AppTheme::palette().buttonBackground);
            g.fillRoundedRectangle(row.reduced(8, 1).toFloat(), 6.0f);
        }
        paintRow(g, i, row, i == selectedIdx);
        y += rowHeight;
    }

    // Scrollbar indicator when the list overflows
    if (rowCount() > maxVisible)
    {
        const float listH  = (float)(maxVisible * rowHeight);
        const float ratio  = (float)maxVisible / (float)rowCount();
        const float thumbH = juce::jmax(18.0f, listH * ratio);
        const float maxOff = (float)(rowCount() - maxVisible);
        const float thumbY = (float)(fieldHeight + 1)
                           + (listH - thumbH) * ((float)scrollOffset / maxOff);
        g.setColour(AppTheme::palette().borderColor);
        g.fillRoundedRectangle((float)popupWidth - 5.0f, thumbY, 3.0f, thumbH, 1.5f);
    }

    if (rowCount() == 0)
    {
        g.setColour(AppTheme::palette().textMuted);
        g.setFont(juce::Font(AppTheme::uiFont(13.0f)));
        g.drawText(nothingFound, 0, fieldHeight + 4, popupWidth, rowHeight,
                   juce::Justification::centred);
    }
}

// The field's own hint goes away as soon as it has the cursor, and here it always has it
void SearchPopup::paintOverChildren(juce::Graphics& g)
{
    if (!searchField.isEmpty())
        return;
    g.setColour(AppTheme::palette().textMuted);
    g.setFont(searchField.getFont());
    g.drawText(hint, searchField.getBounds().withTrimmedLeft(16), juce::Justification::centredLeft);
}

void SearchPopup::resized()
{
    searchField.setBounds(10, 7, popupWidth - 20, fieldHeight - 14);
}

bool SearchPopup::keyPressed(const juce::KeyPress& key, juce::Component*)
{
    const bool up = key.getKeyCode() == juce::KeyPress::upKey;
    if (!up && key.getKeyCode() != juce::KeyPress::downKey)
        return false;

    const int step = up ? -1 : 1;
    for (int i = selectedIdx + step; juce::isPositiveAndBelow(i, rowCount()); i += step)
        if (canChoose(i))
        {
            selectRow(i);
            break;
        }
    return true;
}

void SearchPopup::selectRow(int row)
{
    selectedIdx = row;
    if (selectedIdx < scrollOffset)
        scrollOffset = selectedIdx;
    else if (selectedIdx >= scrollOffset + maxVisible)
        scrollOffset = selectedIdx - maxVisible + 1;
    repaint();
}

int SearchPopup::rowIndexAt(juce::Point<int> localPos) const
{
    if (!getLocalBounds().contains(localPos) || localPos.y <= fieldHeight)
        return -1;
    int v = (localPos.y - fieldHeight - 1) / rowHeight;
    if (v >= juce::jmin(rowCount() - scrollOffset, maxVisible))
        return -1;
    return scrollOffset + v;
}

void SearchPopup::mouseDown(const juce::MouseEvent& e)
{
    // Clicks on the popup arrive twice: direct dispatch plus the global mouse
    // listener. Handle each physical click once or star toggles double-fire.
    if (e.eventTime == lastMouseDownTime)
        return;
    lastMouseDownTime = e.eventTime;

    auto local = e.getEventRelativeTo(this).getPosition();

    // Defer dismissal/selection: we may be inside the global mouse dispatch,
    // and dismiss() deletes this component
    juce::Component::SafePointer<SearchPopup> safe(this);

    if (!getLocalBounds().contains(local))  // global listener: click outside
    {
        juce::MessageManager::callAsync([safe]() {
            if (safe != nullptr) safe->dismiss();
        });
        return;
    }

    int row = rowIndexAt(local);
    if (row >= 0)
    {
        if (clickInRow(row, local) || !canChoose(row))
            return;

        selectedIdx = row;
        repaint();
        juce::MessageManager::callAsync([safe]() {
            if (safe != nullptr) safe->confirmSelection();
        });
    }
}

void SearchPopup::mouseMove(const juce::MouseEvent& e)
{
    // JUCE also reports a move when the popup changes size under a mouse that is standing still.
    // Following that one would take the highlight away from what is being typed.
    if (e.getScreenPosition() == lastMousePos)
        return;
    lastMousePos = e.getScreenPosition();

    int row = rowIndexAt(e.getEventRelativeTo(this).getPosition());
    if (row >= 0 && row != selectedIdx && canChoose(row))
    {
        selectedIdx = row;
        repaint();
    }
}

void SearchPopup::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // Global listener also forwards wheel events from elsewhere — only react
    // when the cursor is over the popup
    auto local = e.getEventRelativeTo(this).getPosition();
    if (!getLocalBounds().contains(local))
        return;

    const int maxOffset = juce::jmax(0, rowCount() - maxVisible);
    if (maxOffset == 0)
        return;

    const int step = wheel.deltaY < 0 ? 3 : -3;
    int newOffset = juce::jlimit(0, maxOffset, scrollOffset + step);
    if (newOffset == scrollOffset)
        return;

    scrollOffset = newOffset;
    // Keep the highlight under the cursor while the rows slide beneath it
    int row = rowIndexAt(local);
    if (row >= 0 && canChoose(row))
        selectedIdx = row;
    repaint();
}

void SearchPopup::confirmSelection()
{
    if (selectedIdx >= 0)
        choose(selectedIdx);
    else if (rowCount() > 0)
        return;   // nothing highlighted yet: Enter is not an answer
    dismiss();
}

void SearchPopup::dismiss()
{
    removeFromDesktop();
    delete this;
}
