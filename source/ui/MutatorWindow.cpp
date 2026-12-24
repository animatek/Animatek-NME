#include "MutatorWindow.h"
#include "AppLookAndFeel.h"
#include "ShortcutTable.h"
#include "AppTheme.h"
#include "ColorScheme.h"
#include "SkeuoDraw.h"
#include "../model/Mutator.h"
#include "../model/Patch.h"

#include <cmath>

namespace
{
constexpr int kBoxW = 84, kBoxH = 96;
constexpr int kTempH = 44, kVarH = 52;
constexpr int kPad = 24, kGap = 10;
constexpr int kNaturalW = kPad * 2 + 8 * kBoxW + 7 * kGap;
constexpr int kNarrowPad = 14;   // with four boxes across (layoutNarrow)

const juce::Colour& bg()       { return AppTheme::palette().backgroundMain; }
const juce::Colour& panelBg()  { return AppTheme::palette().backgroundPanel; }
const juce::Colour& border()   { return AppTheme::palette().borderColor; }
const juce::Colour& text()     { return AppTheme::palette().textPrimary; }
const juce::Colour& textDim()  { return AppTheme::palette().textMuted; }
const juce::Colour& accent()   { return AppTheme::palette().accentActive; }
}

// ============================================================================
// KnobLookAndFeel — same drawing as the canvas module knobs (e.g. the Level
// knob on "2 Outputs"): compact circle at 0.78 scale, grip line, ±135° ticks,
// or the flat one when the modules wear it.
// ============================================================================
class MutatorPanel::KnobLookAndFeel : public AppLookAndFeel
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider&) override
    {
        const auto area = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                                 static_cast<float>(width), static_cast<float>(height));
        const auto centre = area.getCentre();
        // Same proportions as PatchCanvas::paintKnobs for a size-21 XML knob
        const float sz = juce::jmin(area.getWidth(), area.getHeight()) * 0.78f;
        const float radius = sz * 0.5f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        if (const auto& cs = ColorScheme::shown(); cs.flatKnobs)
        {
            skeuo::drawFlatKnob(g, centre.x, centre.y, radius * 1.12f, sliderPos, 0.0f, false, {},
                                skeuo::flatKnobColours(cs.knobBase, cs.knobBorder, cs.knobGrip,
                                                       cs.moduleText, cs.gridBackground, cs.knobArc));
            return;
        }

        g.setColour(AppTheme::palette().textSecondary);
        g.fillEllipse(centre.x - radius, centre.y - radius, sz, sz);
        g.setColour(AppTheme::palette().borderColor);
        g.drawEllipse(centre.x - radius, centre.y - radius, sz, sz, 1.0f);

        // Travel-limit tick marks outside the circle
        g.setColour(AppTheme::palette().textMuted);
        for (float a : { rotaryStartAngle, rotaryEndAngle })
        {
            const float sa = std::sin(a), ca = std::cos(a);
            g.drawLine(centre.x + sa * radius * 1.08f, centre.y - ca * radius * 1.08f,
                       centre.x + sa * radius * 1.45f, centre.y - ca * radius * 1.45f, 1.5f);
        }

        // Grip line
        const float sa = std::sin(angle), ca = std::cos(angle);
        g.setColour(AppTheme::palette().backgroundMain);
        g.drawLine(centre.x + sa * radius * 0.3f, centre.y - ca * radius * 0.3f,
                   centre.x + sa * radius * 0.85f, centre.y - ca * radius * 0.85f, 1.5f);
    }
};

// ============================================================================
// SnapshotBox — one sound: Mother, Child, Father, Temp Storage or Variation
// ============================================================================
class MutatorPanel::SnapshotBox : public juce::Component,
                                  public juce::DragAndDropTarget
{
public:
    SnapshotBox(MutatorPanel& ownerPanel, int boxIndex, juce::String boxLabel)
        : owner(ownerPanel), index(boxIndex), label(std::move(boxLabel)) {}

    ParamSnapshot snap;
    bool focused = false;

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        // No fill of its own, like every control: a faint wash of the text colour says the box
        // holds a sound, and an empty one is only its outline
        if (snap.filled)
        {
            g.setColour(text().withAlpha(0.05f));
            g.fillRoundedRectangle(r, 4.0f);
        }

        // Chromosome: the sound walked as a path (Mutator::chromosomePath), fitted
        // to the box. Children of one mother walk alike; a new module bends it.
        if (snap.filled && !snap.entries.empty())
        {
            auto plot = r.reduced(5.0f);
            plot.removeFromTop(14.0f);
            const auto points = Mutator::chromosomePath(snap);
            if (points.size() > 1)
            {
                float minX = points[0].first, maxX = minX, minY = points[0].second, maxY = minY;
                for (const auto& p : points)
                {
                    minX = juce::jmin(minX, p.first);  maxX = juce::jmax(maxX, p.first);
                    minY = juce::jmin(minY, p.second); maxY = juce::jmax(maxY, p.second);
                }
                const float w = juce::jmax(1.0f, maxX - minX), h = juce::jmax(1.0f, maxY - minY);
                const float scale = 0.9f * juce::jmin(plot.getWidth() / w, plot.getHeight() / h);
                const float cx = (minX + maxX) * 0.5f, cy = (minY + maxY) * 0.5f;
                juce::Path path;
                for (size_t i = 0; i < points.size(); ++i)
                {
                    const juce::Point<float> pt { plot.getCentreX() + (points[i].first - cx) * scale,
                                                  plot.getCentreY() + (points[i].second - cy) * scale };
                    if (i == 0) path.startNewSubPath(pt); else path.lineTo(pt);
                }
                g.setColour(accent().withAlpha(0.85f));
                g.strokePath(path, juce::PathStrokeType(1.0f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
            }
        }

        g.setColour(focused ? accent()
                            : AppLookAndFeel::outlineColour(true, dragOver).withMultipliedAlpha(snap.filled ? 1.0f : 0.6f));
        g.drawRoundedRectangle(r, 4.0f, focused ? 2.0f : 1.0f);

        // Mother and Father are the parents: their name in the accent
        const bool parent = index == kMother || index == kFather;
        g.setColour(parent && snap.filled ? accent() : (snap.filled ? text() : textDim()));
        g.setFont(AppTheme::uiFont(11.5f).withStyle("Bold"));
        g.drawText(label, getLocalBounds().removeFromTop(18), juce::Justification::centred, false);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { owner.showBoxMenu(index); return; }
        owner.focusBox(index, true);
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (!snap.filled) return;
        owner.copyToParent(index, kMother);
        owner.generate(GenOp::Mutate);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (snap.filled && !owner.isDragAndDropActive() && e.getDistanceFromDragStart() > 6)
            owner.startDragging(juce::var(index), this);
    }

    bool isInterestedInDragSource(const SourceDetails& details) override
    {
        return details.description.isInt() && static_cast<int>(details.description) != index;
    }
    void itemDragEnter(const SourceDetails&) override { dragOver = true; repaint(); }
    void itemDragExit(const SourceDetails&) override { dragOver = false; repaint(); }
    void itemDropped(const SourceDetails& details) override
    {
        dragOver = false;
        owner.boxDropped(static_cast<int>(details.description), index,
                         juce::ModifierKeys::getCurrentModifiers());
        repaint();
    }

private:
    MutatorPanel& owner;
    int index;
    juce::String label;
    bool dragOver = false;
};

// ============================================================================
// MutatorPanel
// ============================================================================
MutatorPanel::MutatorPanel()
{
    setWantsKeyboardFocus(true);
    startTimerHz(5);   // follows the patch layout while shown (timerCallback)
    knobLnF = std::make_unique<KnobLookAndFeel>();

    auto addBox = [this](int i, const juce::String& lbl) {
        auto b = std::make_unique<SnapshotBox>(*this, i, lbl);
        addAndMakeVisible(*b);
        boxes.push_back(std::move(b));
    };
    addBox(kMother, "MOTHER (1)");
    for (int c = 1; c <= 6; ++c)
        addBox(c, "Child " + juce::String(c + 1));
    addBox(kFather, "FATHER (8)");
    for (int t = 0; t < 24; ++t)
        addBox(kTempFirst + t, juce::String(t + 1));
    for (int v = 0; v < 8; ++v)
        addBox(kVarFirst + v, "Var " + juce::String(v + 1));

    for (auto* b : { &motherFromPatchBtn, &mutateBtn, &randomizeBtn, &interpolateBtn, &crossBtn })
        addAndMakeVisible(*b);

    motherFromPatchBtn.onClick = [this] {
        if (onCaptureCurrent) { box(kMother).snap = onCaptureCurrent(); box(kMother).repaint(); }
    };
    mutateBtn.onClick      = [this] { generate(GenOp::Mutate); };
    randomizeBtn.onClick   = [this] { generate(GenOp::Randomize); };
    interpolateBtn.onClick = [this] { generate(GenOp::Interpolate); };
    crossBtn.onClick       = [this] { generate(GenOp::Cross); };

    refreshShortcutTooltips();

    auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& name,
                            double init, bool plusMinus) {
        s.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        // % readout above the knob, G2-style
        s.setTextBoxStyle(juce::Slider::TextBoxAbove, true, 60, 16);
        s.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                              juce::MathConstants<float>::pi * 2.75f, true);
        s.setRange(0.0, 1.0, 0.01);
        s.textFromValueFunction = [plusMinus](double v) {
            return (plusMinus ? juce::String("+/-") : juce::String())
                 + juce::String(juce::roundToInt(v * 100)) + "%";
        };
        s.setValue(init, juce::dontSendNotification);
        s.updateText();
        s.setLookAndFeel(knobLnF.get());
        addAndMakeVisible(s);
        l.setText(name, juce::dontSendNotification);
        l.setJustificationType(juce::Justification::centred);
        l.setFont(AppTheme::uiFont(12.5f).withStyle("Bold"));
        addAndMakeVisible(l);
    };
    setupKnob(probSlider, probLabel, "Probability", Mutator::probabilityForRange(0.19f), false);
    setupKnob(rangeSlider, rangeLabel, "Range", 0.19, true);
    // The G2 stops Range at half the span: past that a mutation is a new sound
    rangeSlider.setRange(0.0, Mutator::kMaxRange, 0.01);
    rangeSlider.setValue(0.19, juce::dontSendNotification);
    setupKnob(crossProbSlider, crossProbLabel, "Probability", 0.15, false);

    // Linked (G2 default): a wide range changes few parameters, a narrow one many,
    // by the G2's own curve (Mutator::probabilityForRange)
    linkToggle.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(linkToggle);

    // Cross mode: Sequential (default) or Independent
    crossModeToggle.setButtonText("Seq / Ind");
    crossModeToggle.setTooltip("Sequential (default): parent switches at each gene\nIndependent: each gene picks parent separately");
    addAndMakeVisible(crossModeToggle);
    probSlider.onValueChange = [this] {
        if (linkToggle.getToggleState() && !adjustingLinked)
        {
            adjustingLinked = true;
            rangeSlider.setValue(Mutator::rangeForProbability(static_cast<float>(probSlider.getValue())),
                                 juce::sendNotificationSync);
            adjustingLinked = false;
        }
    };
    rangeSlider.onValueChange = [this] {
        if (linkToggle.getToggleState() && !adjustingLinked)
        {
            adjustingLinked = true;
            probSlider.setValue(Mutator::probabilityForRange(static_cast<float>(rangeSlider.getValue())),
                                juce::sendNotificationSync);
            adjustingLinked = false;
        }
    };

    // Audition morph time (applies when clicking a sound)
    auditionLabel.setText("Audition", juce::dontSendNotification);
    auditionLabel.setJustificationType(juce::Justification::centredRight);
    auditionLabel.setFont(AppTheme::uiFont(12.5f).withStyle("Bold"));
    addAndMakeVisible(auditionLabel);
    auditionTimeBox.addItem("Instant", 1);
    auditionTimeBox.addItem("0.5 s", 2);
    auditionTimeBox.addItem("1 s", 3);
    auditionTimeBox.addItem("2 s", 4);
    auditionTimeBox.addItem("5 s", 5);
    auditionTimeBox.addItem("10 s", 6);
    auditionTimeBox.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(auditionTimeBox);

    tempLabel.setText("TEMPORARY STORAGE", juce::dontSendNotification);
    variationsLabel.setText(juce::String::fromUTF8("VARIATIONS  \xc2\xb7  drag a sound here to store it"),
                            juce::dontSendNotification);
    quickLockLabel.setText(juce::String::fromUTF8("QUICK LOCKS  \xc2\xb7  lit = not evolved, Solo = only this one"),
                           juce::dontSendNotification);
    for (auto* l : { &tempLabel, &variationsLabel, &quickLockLabel })
    {
        l->setFont(AppTheme::uiFont(12.5f).withStyle("Bold"));
        addAndMakeVisible(*l);
    }

    for (int i = 0; i < kNumMutCategories; ++i)
    {
        lockBtn[i] = std::make_unique<juce::TextButton>(
            mutCategoryName(static_cast<MutCategory>(i)));
        lockBtn[i]->setClickingTogglesState(true);
        addAndMakeVisible(*lockBtn[i]);

        soloBtn[i] = std::make_unique<juce::TextButton>("Solo");
        soloBtn[i]->setClickingTogglesState(true);
        addAndMakeVisible(*soloBtn[i]);
    }

    applyTheme();
    setSize(kNaturalW, layoutAll(kNaturalW, false));
}

MutatorPanel::~MutatorPanel()
{
    stopTimer();
    for (auto* s : { &probSlider, &rangeSlider, &crossProbSlider })
        s->setLookAndFeel(nullptr);
}

void MutatorPanel::applyTheme()
{
    auto styleBtn = [](juce::TextButton& b) {
        b.setColour(juce::TextButton::buttonColourId, AppTheme::palette().buttonBackground);
        b.setColour(juce::TextButton::buttonOnColourId, AppTheme::palette().buttonActive);
        b.setColour(juce::TextButton::textColourOffId, AppTheme::palette().textSecondary);
        b.setColour(juce::TextButton::textColourOnId, AppTheme::palette().accentActive);
    };
    for (auto* b : { &motherFromPatchBtn, &mutateBtn, &randomizeBtn, &interpolateBtn, &crossBtn })
        styleBtn(*b);
    for (int i = 0; i < kNumMutCategories; ++i) { styleBtn(*lockBtn[i]); styleBtn(*soloBtn[i]); }

    for (auto* s : { &probSlider, &rangeSlider, &crossProbSlider })
    {
        s->setColour(juce::Slider::textBoxTextColourId, AppTheme::palette().textSecondary);
        s->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s->setColour(juce::Slider::textBoxBackgroundColourId, AppTheme::palette().inputBackground);
    }
    for (auto* l : { &probLabel, &rangeLabel, &crossProbLabel, &auditionLabel })
        l->setColour(juce::Label::textColourId, AppTheme::palette().textSecondary);
    for (auto* l : { &quickLockLabel, &tempLabel, &variationsLabel })
        l->setColour(juce::Label::textColourId, AppTheme::palette().textMuted);
    // Mutate is the main action
    mutateBtn.setColour(juce::TextButton::buttonColourId, AppTheme::palette().accentActive);
    mutateBtn.setColour(juce::TextButton::textColourOffId, AppTheme::palette().backgroundMain);
    linkToggle.setColour(juce::ToggleButton::textColourId, AppTheme::palette().textSecondary);
    linkToggle.setColour(juce::ToggleButton::tickColourId, AppTheme::palette().accentWarning);
    auditionTimeBox.setColour(juce::ComboBox::backgroundColourId, AppTheme::palette().inputBackground);
    auditionTimeBox.setColour(juce::ComboBox::outlineColourId, AppTheme::palette().borderColor);
    auditionTimeBox.setColour(juce::ComboBox::textColourId, AppTheme::palette().textSecondary);
    auditionTimeBox.setColour(juce::ComboBox::arrowColourId, AppTheme::palette().accentWarning);
    repaint();
}

void MutatorPanel::clearAll()
{
    for (auto& b : boxes) { b->snap = ParamSnapshot(); b->focused = false; b->repaint(); }
    focusedIndex = -1;
    layout.clear();   // a new patch: the next look takes its layout as it is
}

// The G2 adds a new module to every stored sound and drops a deleted one from
// all of them, so the drawings follow the patch at once. NME's add/delete
// callbacks belong to the synth link and undo goes around them, so the panel
// looks at the layout instead.
void MutatorPanel::timerCallback()
{
    if (!isShowing() || !onModuleTypes || !onCaptureCurrent) return;
    auto now = onModuleTypes();
    if (now == layout) return;

    if (layout.empty())
    {
        // A patch just arrived (or the panel just opened): as on the G2, Mother and
        // Father start as the patch itself, so Mutate works without setting them
        const auto current = onCaptureCurrent();
        for (int parent : { kMother, kFather })
            if (!box(parent).snap.filled && current.filled)
            {
                box(parent).snap = current;
                box(parent).repaint();
            }
    }
    else
    {
        const auto current = onCaptureCurrent();
        for (int i = 0; i < kVarFirst; ++i)
        {
            if (!box(i).snap.filled) continue;
            box(i).snap = Mutator::conform(box(i).snap, current, layout, now);
            box(i).repaint();
        }
        if (onLayoutChanged) onLayoutChanged(layout, now);
    }
    layout = std::move(now);
}

void MutatorPanel::setVariations(const PatchVariations& vars)
{
    for (int v = 0; v < PatchVariations::kNumSlots; ++v)
    {
        box(kVarFirst + v).snap = vars.slots[v];
        box(kVarFirst + v).repaint();
    }
}

void MutatorPanel::paint(juce::Graphics& g)
{
    g.fillAll(bg());
    g.setColour(border().withAlpha(0.7f));
    const int pad = getWidth() < kNaturalW ? kNarrowPad : kPad;
    for (int ry : ruleYs)
        g.fillRect(pad, ry, getWidth() - pad * 2, 1);
}

void MutatorPanel::resized()
{
    layoutAll(getWidth(), true);
}

int MutatorPanel::layoutAll(int w, bool apply)
{
    if (w < kNaturalW)
        return layoutNarrow(w, apply);

    auto put = [apply](juce::Component& c, int x, int y, int cw, int ch) {
        if (apply) c.setBounds(x, y, cw, ch);
    };
    if (apply) ruleYs.clear();
    auto rule = [&](int y) { if (apply) ruleYs.push_back(y); };

    // ── Controls row: prob/range + Link | audition | cross prob ─────────────
    int y = 14;
    put(probLabel,  kPad,        y, 80, 16);
    put(probSlider, kPad + 10,   y + 18, 60, 58);
    put(linkToggle, kPad + 92,   y + 34, 70, 24);
    put(rangeLabel, kPad + 176,  y, 80, 16);
    put(rangeSlider, kPad + 186, y + 18, 60, 58);

    put(auditionLabel,   w / 2 - 80, y + 38, 70, 24);
    put(auditionTimeBox, w / 2 - 6,  y + 36, 104, 30);

    if (apply) crossProbLabel.setText("Probability", juce::dontSendNotification);
    put(crossProbLabel,  w - kPad - 200, y, 80, 16);
    put(crossProbSlider, w - kPad - 190, y + 18, 60, 58);
    put(crossModeToggle, w - kPad - 110, y + 34, 110, 24);
    y += 76 + 12;
    rule(y);
    y += 12;

    // ── Operation buttons ────────────────────────────────────────────────────
    {
        const int widths[5] = { 128, 92, 108, 112, 80 };
        // Mutate first: it is the thing most used
        juce::TextButton* btns[5] = { &mutateBtn, &randomizeBtn, &interpolateBtn, &crossBtn, &motherFromPatchBtn };
        const int order[5] = { 1, 2, 3, 4, 0 };
        int x = kPad;
        for (int i = 0; i < 5; ++i)
        {
            const int bw = i == 4 ? widths[0] : widths[order[i]];
            put(*btns[i], i == 4 ? w - kPad - bw : x, y, bw, 34);
            x += bw + 8;
        }
    }
    y += 34 + 16;

    // ── Mother | Children | Father ───────────────────────────────────────────
    int x = kPad;
    for (int i = 0; i <= kFather; ++i)
    {
        put(box(i), x, y, kBoxW, kBoxH);
        x += kBoxW + kGap;
    }
    y += kBoxH + 16;
    rule(y);
    y += 14;

    // ── Temporary storage 3 x 8 ──────────────────────────────────────────────
    put(tempLabel, kPad, y, 460, 18);
    y += 26;
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 8; ++col)
            put(box(kTempFirst + row * 8 + col),
                kPad + col * (kBoxW + kGap), y + row * (kTempH + kGap), kBoxW, kTempH);
    y += 3 * (kTempH + kGap) + 4;
    rule(y);
    y += 14;

    // ── Variations row ───────────────────────────────────────────────────────
    put(variationsLabel, kPad, y, w - kPad * 2, 18);
    y += 26;
    for (int v = 0; v < 8; ++v)
        put(box(kVarFirst + v), kPad + v * (kBoxW + kGap), y, kBoxW, kVarH);
    y += kVarH + 16;
    rule(y);
    y += 14;

    // ── Quick locks ──────────────────────────────────────────────────────────
    put(quickLockLabel, kPad, y, w - kPad * 2, 18);
    y += 26;
    const int qlW = (w - kPad * 2 - 6 * 8) / 7;
    for (int i = 0; i < kNumMutCategories; ++i)
    {
        if (apply)
        {
            lockBtn[i]->setBounds(kPad + i * (qlW + 8), y, qlW, 30);
            soloBtn[i]->setBounds(kPad + i * (qlW + 8), y + 34, qlW, 22);
        }
    }
    y += 56 + kPad;
    return y;
}

// Four boxes across, for a column: the parents and the children first, then the variations, and
// what is used less further down, where the owner scrolls to it.
int MutatorPanel::layoutNarrow(int w, bool apply)
{
    constexpr int pad = kNarrowPad, gap = 8, boxH = 84;
    const int inner = w - pad * 2, boxW = (inner - 3 * gap) / 4;
    const auto put = [apply](juce::Component& c, int x, int y, int cw, int ch) {
        if (apply) c.setBounds(x, y, cw, ch);
    };
    if (apply) ruleYs.clear();
    int y = 12;
    const auto rule = [&] { if (apply) ruleYs.push_back(y); y += 13; };
    // Boxes in rows of four, from one index
    const auto rows = [&](int first, int count, int h) {
        for (int i = 0; i < count; ++i)
            put(box(first + i), pad + (i % 4) * (boxW + gap), y + (i / 4) * (h + gap), boxW, h);
        y += (count + 3) / 4 * (h + gap) + 4;
    };

    // Probability - Link - Range, and at the right the one Cross uses, which says so: there is no
    // room here to tell the two probabilities apart by where they are
    if (apply) crossProbLabel.setText("Cross", juce::dontSendNotification);
    put(probLabel,       pad,            y, 84, 16);
    put(probSlider,      pad + 12,       y + 18, 60, 58);
    put(linkToggle,      pad + 84,       y + 34, 66, 24);
    put(rangeLabel,      pad + 150,      y, 80, 16);
    put(rangeSlider,     pad + 160,      y + 18, 60, 58);
    put(crossProbLabel,  w - pad - 168,  y, 72, 16);
    put(crossProbSlider, w - pad - 162,  y + 18, 60, 58);
    put(crossModeToggle, w - pad - 96,   y + 34, 96, 24);
    y += 76 + 12;

    juce::TextButton* ops[4] = { &mutateBtn, &randomizeBtn, &interpolateBtn, &crossBtn };
    for (int i = 0; i < 4; ++i)
        put(*ops[i], pad + i * (boxW + gap), y, boxW, 34);
    y += 34 + gap;
    put(motherFromPatchBtn, pad, y, boxW * 2 + gap - 40, 30);
    put(auditionLabel, w - pad - 104 - 78, y, 74, 30);
    put(auditionTimeBox, w - pad - 104, y, 104, 30);
    y += 30 + 12;

    rows(kMother, 8, boxH);   // Mother, the six children and Father
    rule();
    put(variationsLabel, pad, y, inner, 18);
    y += 24;
    rows(kVarFirst, 8, kVarH);
    rule();
    put(quickLockLabel, pad, y, inner, 18);
    y += 24;
    for (int i = 0; i < kNumMutCategories; ++i)
    {
        const int x = pad + (i % 4) * (boxW + gap), top = y + (i / 4) * (30 + 4 + 22 + gap);
        put(*lockBtn[i], x, top, boxW, 30);
        put(*soloBtn[i], x, top + 34, boxW, 22);
    }
    y += (kNumMutCategories + 3) / 4 * (30 + 4 + 22 + gap) + 4;
    rule();
    put(tempLabel, pad, y, inner, 18);
    y += 24;
    rows(kTempFirst, kVarFirst - kTempFirst, kTempH);
    return y + pad - gap;
}

ParamSnapshot MutatorPanel::generateFor(Patch& patch, GenOp op, const ParamSnapshot& mother,
                                        const ParamSnapshot& father, const GenParams& gp)
{
    bool anySolo = false;
    for (int i = 0; i < kNumMutCategories; ++i)
        anySolo = anySolo || gp.solo[i];

    // Locked = Parameter::locked, module excluded, or filtered by Quick Locks
    const Mutator::LockPredicate isLocked =
        [&patch, &gp, anySolo](int section, int moduleId, int paramId) {
            auto* mod = patch.getContainer(section).getModuleByIndex(moduleId);
            if (!mod) return true;
            if (mod->isExcludedFromMutation()) return true;
            const auto* param = mod->getParameter(paramId);
            if (!param || param->isLocked()) return true;

            const auto* md = mod->getDescriptor();
            const auto* pd = param->getDescriptor();
            if (!md || !pd) return true;

            // Output modules (1/2/4 Output) set overall volume and routing,
            // not timbre — never mutate them, even when Solo is active.
            if (md->category == "In/Out" && md->name.endsWithIgnoreCase("Output"))
                return true;

            if (anySolo)
            {
                for (int i = 0; i < kNumMutCategories; ++i)
                    if (gp.solo[i] && mutCategoryMatches(static_cast<MutCategory>(i), *md, *pd))
                        return false;
                return true;  // solo active: everything else is locked
            }
            for (int i = 0; i < kNumMutCategories; ++i)
                if (gp.lock[i] && mutCategoryMatches(static_cast<MutCategory>(i), *md, *pd))
                    return true;
            return false;
        };

    auto& rng = juce::Random::getSystemRandom();
    switch (op)
    {
        case GenOp::Mutate:      return Mutator::mutate(mother, patch, gp.mutateProb, gp.mutateRange, rng, isLocked);
        case GenOp::Randomize:   return Mutator::randomize(mother, patch, rng, isLocked);
        case GenOp::Interpolate: return Mutator::interpolate(mother, father, gp.interpT);
        case GenOp::Cross:       return Mutator::cross(mother, father, gp.crossProb, rng, gp.independentCross);
    }
    return {};
}

MutatorPanel::GenParams MutatorPanel::currentParams(float interpT) const
{
    GenParams p;
    p.mutateProb  = static_cast<float>(probSlider.getValue());
    p.mutateRange = static_cast<float>(rangeSlider.getValue());
    p.crossProb   = static_cast<float>(crossProbSlider.getValue());
    p.interpT     = interpT;
    p.independentCross = crossModeToggle.getToggleState();
    for (int i = 0; i < kNumMutCategories; ++i)
    {
        p.lock[i] = lockBtn[i]->getToggleState();
        p.solo[i] = soloBtn[i]->getToggleState();
    }
    return p;
}

float MutatorPanel::auditionSeconds() const
{
    switch (auditionTimeBox.getSelectedId())
    {
        case 2: return 0.5f;
        case 3: return 1.0f;
        case 4: return 2.0f;
        case 5: return 5.0f;
        case 6: return 10.0f;
        default: return 0.0f;
    }
}

void MutatorPanel::refreshShortcutTooltips()
{
    // The table's own words for each, and the key it has now (#110)
    using Shortcuts::Action;
    auto tip = [](Action a) {
        return juce::String(Shortcuts::find(a)->label) + " (" + Shortcuts::keyText(a) + ")";
    };
    mutateBtn.setTooltip(tip(Action::MutatorMutate));
    randomizeBtn.setTooltip(tip(Action::MutatorRandomize));
    interpolateBtn.setTooltip(tip(Action::MutatorInterpolate));
    crossBtn.setTooltip(tip(Action::MutatorCross));
}

void MutatorPanel::focusBox(int index, bool audition)
{
    if (index < 0 || index >= kNumBoxes) return;
    if (focusedIndex >= 0) { box(focusedIndex).focused = false; box(focusedIndex).repaint(); }
    focusedIndex = index;
    box(index).focused = true;
    box(index).repaint();
    if (audition && box(index).snap.filled && onAudition)
        onAudition(box(index).snap, auditionSeconds());
    grabKeyboardFocus();
}

void MutatorPanel::copyToParent(int srcIndex, int parentIndex)
{
    if (srcIndex < 0 || srcIndex >= kNumBoxes || !box(srcIndex).snap.filled) return;
    box(parentIndex).snap = box(srcIndex).snap;
    box(parentIndex).repaint();
}

void MutatorPanel::saveFocusedToTemp()
{
    if (focusedIndex < 0 || !box(focusedIndex).snap.filled) return;
    for (int t = kTempFirst; t < kVarFirst; ++t)
    {
        if (!box(t).snap.filled)
        {
            box(t).snap = box(focusedIndex).snap;
            box(t).repaint();
            return;
        }
    }
}

void MutatorPanel::ensureMother()
{
    // Both parents are the patch until something else is put there (G2)
    if (!onCaptureCurrent) return;
    for (int parent : { kMother, kFather })
        if (!box(parent).snap.filled)
        {
            box(parent).snap = onCaptureCurrent();
            box(parent).repaint();
        }
}

void MutatorPanel::generate(GenOp op)
{
    if (!onGenerate) return;
    ensureMother();

    const auto& mother = box(kMother).snap;
    const auto& father = box(kFather).snap;
    if (!mother.filled) return;
    if ((op == GenOp::Interpolate || op == GenOp::Cross) && !father.filled) return;

    for (int c = 1; c <= 6; ++c)
    {
        const float t = static_cast<float>(c) / 7.0f;  // interpolation position
        box(c).snap = onGenerate(op, mother, father, currentParams(t));
        box(c).repaint();
    }
}

void MutatorPanel::boxDropped(int srcIndex, int dstIndex, const juce::ModifierKeys& mods)
{
    if (srcIndex < 0 || srcIndex >= kNumBoxes || !box(srcIndex).snap.filled) return;

    // Dropping on the Variations row stores the sound into that patch variation
    if (dstIndex >= kVarFirst)
    {
        if (onStoreToVariation)
            onStoreToVariation(dstIndex - kVarFirst, box(srcIndex).snap);
        return;
    }

    if (mods.isShiftDown() || mods.isCtrlDown())
    {
        // G2: Shift+drag = interpolate the two sounds, Ctrl+drag = cross them
        if (!box(dstIndex).snap.filled) return;
        box(kMother).snap = box(srcIndex).snap;
        box(kFather).snap = box(dstIndex).snap;
        box(kMother).repaint();
        box(kFather).repaint();
        generate(mods.isShiftDown() ? GenOp::Interpolate : GenOp::Cross);
        return;
    }

    box(dstIndex).snap = box(srcIndex).snap;   // plain drag = copy (overwrite)
    box(dstIndex).repaint();
}

void MutatorPanel::showBoxMenu(int index)
{
    juce::PopupMenu menu;
    const bool filled = box(index).snap.filled;

    // Everything below needs a sound in the box, so an empty slot showed a menu of greyed-out
    // entries: this is the one that works on it (issue #114).
    menu.addItem(5, "Save Current Sound Here", static_cast<bool>(onCaptureCurrent));
    menu.addSeparator();
    menu.addItem(1, "Set as Mother", filled);
    menu.addItem(2, "Set as Father", filled);
    menu.addSeparator();
    juce::PopupMenu storeMenu;
    for (int v = 0; v < 8; ++v)
        storeMenu.addItem(100 + v, "Variation " + juce::String(v + 1));
    menu.addSubMenu("Store to", storeMenu, filled);
    menu.addItem(3, "Save to Temporary Storage", filled && index < kTempFirst);
    menu.addSeparator();
    menu.addItem(4, "Clear", filled && index < kVarFirst);

    menu.showMenuAsync(juce::PopupMenu::Options{}, [this, index](int result) {
        if (result == 1) copyToParent(index, kMother);
        else if (result == 2) copyToParent(index, kFather);
        else if (result == 3) { focusBox(index, false); saveFocusedToTemp(); }
        else if (result == 4) { box(index).snap = ParamSnapshot(); box(index).repaint(); }
        else if (result == 5 && onCaptureCurrent)
        {
            box(index).snap = onCaptureCurrent();
            box(index).repaint();
            // A variation slot is the patch's own, so it is stored there too, not just shown
            if (index >= kVarFirst && onStoreToVariation)
                onStoreToVariation(index - kVarFirst, box(index).snap);
        }
        else if (result >= 100 && result < 108 && onStoreToVariation)
            onStoreToVariation(result - 100, box(index).snap);
    });
}

bool MutatorPanel::keyPressed(const juce::KeyPress& key)
{
    // The focused panel gets the key before its window and its global shortcuts.
    if (onComputerKey && onComputerKey(key))
        return true;

    // Ctrl-modified keys are app-wide shortcuts — let the window forward them
    if (key.getModifiers().isCommandDown())
        return false;

    const int code = key.getKeyCode();

    // The letters are in ui/ShortcutTable (#110); the arrows below are fixed.
    using Shortcuts::Action;
    const auto action = Shortcuts::match(key, Shortcuts::Scope::Mutator);
    // 1..8 = focus Mother / Children / Father (G2 layout)
    const int box = static_cast<int>(action) - static_cast<int>(Action::MutatorFocus1);
    if (box >= 0 && box < 8) { focusBox(box, true); return true; }
    if (action == Action::MutatorToMother) { copyToParent(focusedIndex, kMother); return true; }
    if (action == Action::MutatorToFather) { copyToParent(focusedIndex, kFather); return true; }
    if (action == Action::MutatorMutateFocused)
    {
        copyToParent(focusedIndex, kMother);
        generate(GenOp::Mutate);
        return true;
    }
    if (action == Action::MutatorMutate)      { generate(GenOp::Mutate);      return true; }
    if (action == Action::MutatorRandomize)   { generate(GenOp::Randomize);   return true; }
    if (action == Action::MutatorInterpolate) { generate(GenOp::Interpolate); return true; }
    if (action == Action::MutatorCross)       { generate(GenOp::Cross);       return true; }
    if (action == Action::MutatorSaveToTemp)  { saveFocusedToTemp();          return true; }

    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        const int delta = (code == juce::KeyPress::rightKey) ? 1 : -1;
        int next = focusedIndex < 0 ? kMother : juce::jlimit(0, kNumBoxes - 1, focusedIndex + delta);
        focusBox(next, true);
        return true;
    }
    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        int next = focusedIndex;
        if (code == juce::KeyPress::downKey)
            next = focusedIndex < kTempFirst ? kTempFirst : juce::jmin(kNumBoxes - 1, focusedIndex + 8);
        else
            next = focusedIndex >= kTempFirst + 8 ? focusedIndex - 8
                 : (focusedIndex >= kTempFirst ? kMother : focusedIndex);
        focusBox(juce::jlimit(0, kNumBoxes - 1, next), true);
        return true;
    }
    return false;
}

// ============================================================================
// MutatorWindow
// ============================================================================
MutatorWindow::MutatorWindow()
    : juce::DocumentWindow("Patch Mutator", bg(), juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar(false);
    makeScaledFloater(*this, scaled, constrainer);
}

void MutatorWindow::closeButtonPressed()
{
    setVisible(false);
    if (onClosed) onClosed();
}

void MutatorWindow::applyTheme()
{
    setBackgroundColour(bg());
    panel.applyTheme();
}
