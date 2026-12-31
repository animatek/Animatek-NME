#include <algorithm>
#include "ColorScheme.h"
#include "InspectorPanel.h"
#include "AppTheme.h"
#include "protocol/KnobAssignmentMessage.h"
#include "../format/ValueFormatters.h"
#include "../model/ThemeData.h"
#include <cmath>

// ─── Morph groups: names here, colours from the theme (ColorScheme::shown) ──
static const char* kGroupNames[4] = { "Macro 1", "Macro 2", "Macro 3", "Macro 4" };

// Which sections are folded away. Shared by every inspector and remembered
// between runs, matching how the main window's own panel toggles behave: a
// display preference, not per-window state.
static juce::PropertiesFile* inspectorSettings = nullptr;
static bool presetsSectionCollapsed = false;
static bool paramsSectionCollapsed  = false;
static bool morphsSectionCollapsed  = false;
static bool knobsSectionCollapsed   = false;
static bool ctrlsSectionCollapsed   = false;

// The presets that ship with the editor sit in a group of their own inside the
// section, folded away by default: there are 29 for the Drum Synthesizer alone,
// and a flat list buries the few you saved yourself under a wall of names.
static bool factoryPresetsCollapsed = true;

static void setCollapsed(bool& flag, const char* key, bool collapsed)
{
    flag = collapsed;
    if (inspectorSettings != nullptr)
    {
        inspectorSettings->setValue(key, collapsed);
        inspectorSettings->saveIfNeeded();
    }
}

// The value a typed string asks for, or -1 when it asks for nothing we can
// place. Values are shown in the parameter's own units, so that is what gets
// typed back: the range is at most 128 steps, so the honest way to read "440Hz"
// or "C#3" is to format every step and look for it. An exact match wins; short
// of that the number at the front of what was typed picks the nearest step,
// which is what makes "440" land on 440Hz and "9.5" on the 9.45s next to it.
static int valueFromText(const ParameterDescriptor& pd, const juce::String& typed)
{
    const auto wanted = typed.trim();
    if (wanted.isEmpty())
        return -1;

    for (int v = pd.minValue; v <= pd.maxValue; ++v)
        if (ValueFormatters::format(pd, v).trim().equalsIgnoreCase(wanted))
            return v;

    // getDoubleValue stops at the first character that cannot belong to a
    // number, so "9.45s" reads as 9.45 and "C#3" as 0 — hence the digit test,
    // which keeps a mistyped note name from being read as "the lowest value".
    if (!wanted.containsAnyOf("0123456789"))
        return -1;

    const double target = wanted.getDoubleValue();
    int best = -1;
    double bestDistance = 0.0;
    for (int v = pd.minValue; v <= pd.maxValue; ++v)
    {
        const auto text = ValueFormatters::format(pd, v).trim();
        if (!text.containsAnyOf("0123456789"))
            continue;
        const double distance = std::abs(text.getDoubleValue() - target);
        if (best < 0 || distance < bestDistance)
        {
            best = v;
            bestDistance = distance;
        }
    }
    return best;
}

// Built-ins always sort before user presets, so a count is all the layout needs.
static int countFactory(const std::vector<ModulePreset>& list)
{
    int n = 0;
    for (const auto& p : list)
        if (p.builtIn)
            ++n;
    return n;
}

// A built-in row is hidden while the Factory group is folded.
static bool presetRowHidden(const ModulePreset& p)
{
    return p.builtIn && factoryPresetsCollapsed;
}

// ─── AssignmentsListComponent ────────────────────────────────────────────────
// Shows morph assignments, knob assignments, and MIDI CC assignments.
// Two modes: single module or patch-wide.
class AssignmentsListComponent : public juce::Component
{
public:
    // ── Morph row ──
    struct MorphRow
    {
        int           group;        // 0-3
        int           paramIndex;
        int           section;
        Module*       module = nullptr;   // valid only within one rebuild
        Parameter*    param  = nullptr;
        juce::String  paramName;
        juce::String  moduleName;
    };

    // ── Parameter row ──
    // Every knob, slider and button the selected module has, as a name and the
    // figure it currently reads. The Parameter is held rather than a copy of its
    // value: a knob turned on the canvas has to show here without anyone having
    // to tell the list about it.
    struct ParamRow
    {
        Parameter*   param = nullptr;
        juce::String name;

        // A parameter the module wears as a button rather than a knob. Those
        // read as a state, not a figure, so the row shows a button carrying the
        // state's own name and clicking it steps to the next one, exactly as
        // clicking the button on the module's face does. `labels` comes from the
        // module face and is indexed by raw value, empty on the plain on/off
        // switches that carry no lettering.
        bool                      isSwitch = false;
        std::vector<juce::String> labels;
    };

    // ── Knob/CC row ──
    struct HwRow
    {
        juce::String  label;        // "Knob 3" or "CC 74"
        juce::String  paramName;
        juce::String  moduleName;   // empty in single-module mode
        int           section;
        int           moduleId;
        int           paramIndex;
        bool          isMorphFader = false;  // Morph A/B fader carrier — removed via its own callback
    };

    // Morph callbacks
    std::function<void(Module*, int section, int paramIndex, int group)>        onRemove;
    std::function<void(Module*, int section, int paramIndex, int span, int dir)> onRangeChange;
    // Knob/CC remove callbacks (section, moduleId, paramId)
    std::function<void(int section, int moduleId, int paramId)> onKnobRemove;
    std::function<void(int section, int moduleId, int paramId)> onCtrlRemove;
    std::function<void()> onMorphFaderKnobRemove;   // remove the Morph A/B fader knob
    // Preset callbacks, by index into the selected module type's preset list
    std::function<void(int)> onPresetRecall;
    std::function<void(int)> onPresetDelete;
    std::function<void(int)> onPresetRename;
    std::function<void()>    onPresetSave;
    std::function<void()>    onPresetsCollapsedChanged;
    // Parameter edits: live while the value moves, then once for the whole
    // gesture so it undoes in one step.
    std::function<void(Module*, int section, int paramIndex, int value)> onParamValue;
    std::function<void(Module*, int section, int paramIndex, int oldValue, int newValue)> onParamValueComplete;

    AssignmentsListComponent()
    {
        setInterceptsMouseClicks(true, false);
        // Recalling a preset gives this list the keyboard, so the arrows can
        // walk the rest of them without going back to the mouse (issue #60).
        setWantsKeyboardFocus(true);

        addChildComponent(valueEditor);
        valueEditor.setBorder(juce::BorderSize<int>(1));
        valueEditor.onReturnKey = [this] { finishValueEdit(true); };
        valueEditor.onEscapeKey = [this] { finishValueEdit(false); };
        valueEditor.onFocusLost = [this] { finishValueEdit(true); };
    }

    // The module type whose presets belong on screen, empty when nothing single
    // is selected. Kept as its own accessor so paint, hit testing and height all
    // agree on when the section exists.
    juce::String presetType() const
    {
        if (module == nullptr || presetLibrary == nullptr)
            return {};
        auto* desc = module->getDescriptor();
        return desc != nullptr ? desc->name : juce::String();
    }

    const std::vector<ModulePreset>& presets() const
    {
        static const std::vector<ModulePreset> none;
        auto type = presetType();
        return type.isEmpty() ? none : presetLibrary->forType(type);
    }

    // The section carries its Save row even with nothing saved yet, which is the
    // only thing that makes saving discoverable at all.
    bool hasPresetSection() const { return presetType().isNotEmpty(); }
    // Collapsed, only the title row with its chevron is drawn and hit tested.
    bool presetRowsVisible() const { return hasPresetSection() && !presetsSectionCollapsed; }

    // Morph A/B fader carrier knob (-1 = none); shown in the patch-wide view.
    void setMorphFaderKnob(int knobIndex, int carrierGroup)
    {
        if (morphFaderKnob == knobIndex && morphFaderCarrierGroup == carrierGroup) return;
        morphFaderKnob = knobIndex;
        morphFaderCarrierGroup = carrierGroup;
        rebuild();
    }

    void setModule(Module* m, int sec)
    {
        // Held as a reference, not a pointer: the patch can destroy this module
        // between two of our repaints, and the rows below used to be read from
        // it afterwards (issue #61).
        moduleRef = m != nullptr ? ModuleRef { sec, m->getContainerIndex() } : ModuleRef {};
        // Don't clear patch - needed for knob/CC lookups in single-module mode
        singleSection = sec;
        selectedPreset = -1;   // a different module, a different preset list
        rebuild();
    }

    void setPatchWide(Patch* p)
    {
        moduleRef.clear();
        patch = p;
        singleSection = -1;
        selectedPreset = -1;
        rebuild();
    }

    // ── Preset selection (issue #60) ──

    // The preset indices actually on screen, in the order they are drawn. Built
    // from the layout rather than from the library, so a collapsed Factory
    // folder is skipped by the arrows exactly as it is skipped by the eye.
    std::vector<int> visiblePresetRows() const
    {
        std::vector<int> rows;
        for (const auto& row : layout)
            if (row.kind == RowKind::PresetRow)
                rows.push_back(row.index);
        return rows;
    }

    // Everything that loads a preset comes through here: the click, and each
    // press of an arrow key.
    void recallPreset(int index)
    {
        selectedPreset = index;
        grabKeyboardFocus();
        scrollPresetIntoView(index);
        repaint();
        if (onPresetRecall) onPresetRecall(index);
    }

    // The list lives in a viewport taller than itself, so walking off the
    // bottom would otherwise load presets you cannot see.
    void scrollPresetIntoView(int index)
    {
        auto* viewport = findParentComponentOfClass<juce::Viewport>();
        if (viewport == nullptr) return;

        const auto rowBounds = boundsOf(RowKind::PresetRow, index);
        if (rowBounds.isEmpty()) return;

        const int top = viewport->getViewPositionY();
        const int bottom = top + viewport->getViewHeight();

        if (rowBounds.getY() < top)
            viewport->setViewPosition(viewport->getViewPositionX(), rowBounds.getY());
        else if (rowBounds.getBottom() > bottom)
            viewport->setViewPosition(viewport->getViewPositionX(),
                                      rowBounds.getBottom() - viewport->getViewHeight());
    }

    // Up and down walk the preset list and load as they go, which is the whole
    // point: auditioning is the gesture, not selecting and then confirming.
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (!presetRowsVisible())
            return false;
        if (key != juce::KeyPress::upKey && key != juce::KeyPress::downKey)
            return false;

        const auto rows = visiblePresetRows();
        if (rows.empty())
            return false;

        const int delta = key == juce::KeyPress::downKey ? 1 : -1;

        // Nothing recalled yet: the first press takes the end the arrow points
        // away from, so either key is a way in.
        auto it = std::find(rows.begin(), rows.end(), selectedPreset);
        if (it == rows.end())
        {
            recallPreset(delta > 0 ? rows.front() : rows.back());
            return true;
        }

        const int at = static_cast<int>(std::distance(rows.begin(), it)) + delta;
        // Stops at the ends rather than wrapping: a list you are auditioning
        // should not jump back to the top under your fingers.
        if (at < 0 || at >= static_cast<int>(rows.size()))
            return true;

        recallPreset(rows[static_cast<size_t>(at)]);
        return true;
    }

    /** The module on show, or nullptr when there is none or it has been
        deleted since it was chosen. */
    Module* resolveModule() const
    {
        return patch != nullptr ? patch->getModule(moduleRef) : nullptr;
    }

    /** True when the rows were built from a module the patch no longer has.
        A delete, or an undone add, repaints this list before the rebuild that
        follows reaches it, and the rows hold Parameter pointers into that
        module: they must not be drawn from or clicked on in between. */
    bool rowsAreStale() const
    {
        return moduleRef.isValid() && resolveModule() == nullptr;
    }

    void rebuild()
    {
        // A rebuild throws away the rows the editor is anchored to, so whatever
        // was being typed is committed first rather than left hanging over a row
        // that no longer means the same thing.
        finishValueEdit(true);

        morphRows.clear();
        knobRows.clear();
        ctrlRows.clear();
        paramRows.clear();

        // Resolved once for the whole rebuild. The rows below hold Parameter
        // pointers into it, and they are only ever read between one rebuild
        // and the next, which is why they are safe.
        module = resolveModule();

        // Two sections: what the selected module has (parameters, presets), and the assignments
        // of the whole patch, always, each row naming the module it belongs to.
        if (module != nullptr)
            buildParamsFromModule(module);
        if (patch != nullptr)
        {
            buildMorphsFromPatch();
            buildHwFromPatch();
        }
        else if (module == nullptr)
        {
            setSize(1, 1);
            repaint();
            return;
        }

        // Morph A/B fader carrier knob (global — shown in the patch-wide view).
        // Its real assignment lives on the morph pseudo-section, so it never
        // appears in the normal knob list; surface it here so it can be removed.
        if (morphFaderKnob >= 0
            && KnobAssignmentMessage::isValidKnob(morphFaderKnob))
        {
            HwRow row;
            row.label = KnobAssignmentMessage::getKnobName(morphFaderKnob);
            row.paramName = "Morph A/B Fader";
            row.section = 2;
            row.moduleId = 1;
            row.paramIndex = morphFaderCarrierGroup;
            row.isMorphFader = true;
            knobRows.push_back(row);
        }

        // Sort morph rows by group, then module name, then paramIndex
        std::sort(morphRows.begin(), morphRows.end(), [](const MorphRow& a, const MorphRow& b) {
            if (a.group != b.group) return a.group < b.group;
            if (a.moduleName != b.moduleName) return a.moduleName < b.moduleName;
            return a.paramIndex < b.paramIndex;
        });

        // With a module selected, the knobs, MIDI CC and macros shown are that module's own;
        // with none selected they are all of the patch's.
        if (module != nullptr)
        {
            const auto isThisModule = [this](const HwRow& r)
            {
                return r.section == moduleRef.section && r.moduleId == moduleRef.containerIndex;
            };
            knobRows.erase(std::remove_if(knobRows.begin(), knobRows.end(),
                                          [&](const HwRow& r) { return !isThisModule(r); }), knobRows.end());
            ctrlRows.erase(std::remove_if(ctrlRows.begin(), ctrlRows.end(),
                                          [&](const HwRow& r) { return !isThisModule(r); }), ctrlRows.end());
            morphRows.erase(std::remove_if(morphRows.begin(), morphRows.end(),
                                           [this](const MorphRow& r) { return r.module != module; }), morphRows.end());
        }

        buildLayout();
        setSize(getWidth() > 0 ? getWidth() : 200, juce::jmax(layoutHeight, 10));
        repaint();
    }

    void resized() override { rebuild(); }

    // ── Layout constants ──
    static constexpr int topPad       = 4;
    static constexpr int sectionTitleH = 30;
    static constexpr int groupHeaderH = 22;
    static constexpr int rowH         = 30;
    static constexpr int xBtnW        = 20;
    static constexpr int assignRowH   = 40;   // an assignment: the parameter and where it goes, the module under it
    static constexpr int amountW      = 56;
    // Wider than the morph amount: it holds a formatted reading, not a number,
    // and "1.00kHz" or "-12(Oct)" has to fit.
    static constexpr int valueW       = 70;
    static constexpr int marginX      = 6;
    static constexpr int sectionGap   = 8;

    // Text sizes, named rather than written into each drawText, both because a
    // future editor-wide zoom then has one place to scale and because the old
    // 9-11pt literals made a knob assignment hard to read at a glance.
    static constexpr float fontRow      = 13.0f;  // parameter and preset names
    static constexpr float fontRowSmall = 11.0f;  // module name above a parameter
    static constexpr float fontBadge    = 11.0f;  // "Knob 3" / "CC 74"
    static constexpr float fontTitle    = 12.0f;  // section titles
    static constexpr float fontSmall    = 11.0f;  // x glyphs, amounts

    // ── Layout ──
    // Every row the list can show, worked out once. Painting, hit testing and
    // the overall height all read this rather than each walking the sections
    // and counting pixels for themselves, which is how a fourth section and a
    // fold on each of them would otherwise get three chances to disagree. It is
    // also what lets the value editor be dropped exactly over the cell it edits.
    enum class RowKind
    {
        ParamsTitle, ParamRow,
        MorphsTitle, MorphGroupHeader, MorphRow,
        KnobsTitle, KnobRow,
        CtrlsTitle, CtrlRow,
        PresetsTitle, FactoryHeader, PresetRow, PresetSave
    };
    struct LayoutRow { RowKind kind; int index; juce::Rectangle<int> bounds; };

    void buildLayout()
    {
        layout.clear();
        const int w = juce::jmax(getWidth(), 1);
        int y = topPad;

        auto add = [&](RowKind kind, int index, int h)
        {
            layout.push_back({ kind, index, { 0, y, w, h } });
            y += h;
        };

        // The selected module's parameters, then the knobs and MIDI CC assigned in the patch,
        // then its macros, and the module's presets last. A section with nothing in it is not drawn.
        if (!paramRows.empty())
        {
            add(RowKind::ParamsTitle, -1, sectionTitleH);
            if (!paramsSectionCollapsed)
                for (int i = 0; i < (int)paramRows.size(); ++i)
                    add(RowKind::ParamRow, i, rowH);
            y += sectionGap;
        }

        if (!knobRows.empty())
        {
            add(RowKind::KnobsTitle, -1, sectionTitleH);
            if (!knobsSectionCollapsed)
                for (int i = 0; i < (int)knobRows.size(); ++i)
                    add(RowKind::KnobRow, i, assignRowH);
            y += sectionGap;
        }

        if (!ctrlRows.empty())
        {
            add(RowKind::CtrlsTitle, -1, sectionTitleH);
            if (!ctrlsSectionCollapsed)
                for (int i = 0; i < (int)ctrlRows.size(); ++i)
                    add(RowKind::CtrlRow, i, assignRowH);
            y += sectionGap;
        }

        if (!morphRows.empty())
        {
            add(RowKind::MorphsTitle, -1, sectionTitleH);
            if (!morphsSectionCollapsed)
            {
                for (int i = 0; i < (int)morphRows.size(); ++i)
                    add(RowKind::MorphRow, i, assignRowH);
            }
            y += sectionGap;
        }

        if (hasPresetSection())
        {
            add(RowKind::PresetsTitle, -1, sectionTitleH);
            if (!presetsSectionCollapsed)
            {
                const auto& list = presets();
                if (countFactory(list) > 0)
                    add(RowKind::FactoryHeader, -1, rowH);
                for (int i = 0; i < (int)list.size(); ++i)
                    if (!presetRowHidden(list[size_t(i)]))
                        add(RowKind::PresetRow, i, rowH);
                add(RowKind::PresetSave, -1, rowH);
            }
        }

        layoutHeight = y + topPad;
    }

    // Where one particular row ended up, empty when it is not on screen.
    // Which preset row was last recalled, so it can be marked and the arrows
    // have somewhere to start. -1 while none has been.
    int selectedPreset = -1;

    juce::Rectangle<int> boundsOf(RowKind kind, int index) const
    {
        for (const auto& row : layout)
            if (row.kind == kind && row.index == index)
                return row.bounds;
        return {};
    }

    // The boxed number at the right end of a parameter row: what a drag turns
    // and what a double-click opens for typing.
    juce::Rectangle<int> valueCellFor(juce::Rectangle<int> rowBounds) const
    {
        return { rowBounds.getRight() - marginX - valueW, rowBounds.getY() + 3,
                 valueW, rowBounds.getHeight() - 6 };
    }

    // ── Hit testing ──
    enum class HitType { None, MorphX, MorphAmount, KnobX, CtrlX,
                         PresetRecall, PresetDelete, PresetSave, PresetsHeader,
                         FactoryHeader, ParamValue,
                         ParamsHeader, MorphsHeader, KnobsHeader, CtrlsHeader };
    struct HitResult { HitType type = HitType::None; int rowIdx = -1; };

    HitResult findHit(juce::Point<int> pos) const
    {
        for (const auto& row : layout)
        {
            if (!row.bounds.contains(pos))
                continue;

            switch (row.kind)
            {
                case RowKind::ParamsTitle:  return { HitType::ParamsHeader,  -1 };
                case RowKind::MorphsTitle:  return { HitType::MorphsHeader,  -1 };
                case RowKind::KnobsTitle:   return { HitType::KnobsHeader,   -1 };
                case RowKind::CtrlsTitle:   return { HitType::CtrlsHeader,   -1 };
                case RowKind::PresetsTitle: return { HitType::PresetsHeader, -1 };
                case RowKind::FactoryHeader:return { HitType::FactoryHeader, -1 };

                case RowKind::ParamRow:
                    return { HitType::ParamValue, row.index };

                case RowKind::MorphRow:
                {
                    if (pos.x >= getWidth() - marginX - xBtnW - 4)
                        return { HitType::MorphX, row.index };
                    if (pos.x >= getWidth() - marginX - xBtnW - 6 - amountW)
                        return { HitType::MorphAmount, row.index };
                    return {};
                }

                case RowKind::KnobRow:
                    if (pos.x >= getWidth() - marginX - xBtnW - 4)
                        return { HitType::KnobX, row.index };
                    return {};

                case RowKind::CtrlRow:
                    if (pos.x >= getWidth() - marginX - xBtnW - 4)
                        return { HitType::CtrlX, row.index };
                    return {};

                case RowKind::PresetRow:
                {
                    const auto& list = presets();
                    if (row.index < 0 || row.index >= (int)list.size())
                        return {};
                    // The x sits at the right end, mirroring the module's own
                    // preset menu; built-ins have none, so a click there recalls.
                    const bool onX = !list[size_t(row.index)].builtIn
                                   && pos.x >= getWidth() - marginX - xBtnW;
                    return { onX ? HitType::PresetDelete : HitType::PresetRecall, row.index };
                }

                case RowKind::PresetSave:
                    return { HitType::PresetSave, -1 };

                case RowKind::MorphGroupHeader:
                    return {};
            }
        }
        return {};
    }

    // ── Paint ──
    void paint(juce::Graphics& g) override
    {
        g.fillAll(AppTheme::palette().backgroundPanel);

        // Every row holds a Parameter* the patch owns. Deleting the module (or
        // undoing its add) repaints through here before anyone rebuilds, and
        // reading those is reading freed memory: a hard crash on macOS and
        // silently wrong bytes on Linux (issue #61). Draw nothing until the
        // rebuild that is on its way replaces them.
        if (rowsAreStale())
            return;

        bool isGlobal = (patch != nullptr);
        bool hasAny = !paramRows.empty() || !morphRows.empty() || !knobRows.empty()
                    || !ctrlRows.empty() || hasPresetSection();

        if (!hasAny)
        {
            // Nothing to show, and nothing is said about it
            return;
        }

        // One ink for every section heading, taken from the theme rather than
        // written down here (issue #68). The three colours these used to be
        // were picked against a dark panel: on Nord Classic and the other light
        // themes a pale grey-blue, an amber and a sky blue on a light ground
        // all came out too faint to read, and being three of them made the
        // headings look like they meant three different things when they only
        // divide the panel up. textPrimary is near-white on the dark themes and
        // near-black on the light ones, which is the same rule the macro
        // captions follow (AppTheme::macroLabelInk).
        const juce::Colour sectionInk = AppTheme::palette().textSecondary;

        for (const auto& row : layout)
        {
            const int y = row.bounds.getY();
            switch (row.kind)
            {
                case RowKind::ParamsTitle:
                    paintSectionTitle(g, y, "Parameters", sectionInk);
                    paintCollapseChevron(g, y, sectionInk, paramsSectionCollapsed, sectionTitleH);
                    break;
                case RowKind::ParamRow:
                    paintParamRow(g, row.bounds, row.index);
                    break;

                case RowKind::MorphsTitle:
                    paintSectionTitle(g, y, "Macros", sectionInk);
                    paintCollapseChevron(g, y, sectionInk, morphsSectionCollapsed, sectionTitleH);
                    break;
                case RowKind::MorphGroupHeader:
                    paintGroupHeader(g, y, morphRows[size_t(row.index)].group);
                    break;
                case RowKind::MorphRow:
                    paintMorphRow(g, y, row.index, morphRows[size_t(row.index)], isGlobal);
                    break;

                case RowKind::KnobsTitle:
                    paintSectionTitle(g, y, "Knobs", sectionInk);
                    paintCollapseChevron(g, y, sectionInk, knobsSectionCollapsed, sectionTitleH);
                    break;
                case RowKind::KnobRow:
                    paintHwRow(g, y, row.index, knobRows[size_t(row.index)], isGlobal,
                               juce::Colour(0xff8D969F));
                    break;

                case RowKind::CtrlsTitle:
                    paintSectionTitle(g, y, "MIDI CC", sectionInk);
                    paintCollapseChevron(g, y, sectionInk, ctrlsSectionCollapsed, sectionTitleH);
                    break;
                case RowKind::CtrlRow:
                    paintHwRow(g, y, row.index, ctrlRows[size_t(row.index)], isGlobal,
                               juce::Colour(0xffaa8844));
                    break;

                case RowKind::PresetsTitle:
                    paintSectionTitle(g, y, "Presets", sectionInk);
                    paintCollapseChevron(g, y, sectionInk, presetsSectionCollapsed, sectionTitleH);
                    break;
                case RowKind::FactoryHeader:
                    paintFactoryHeader(g, y, countFactory(presets()));
                    break;
                case RowKind::PresetRow:
                {
                    const auto& list = presets();
                    if (row.index >= 0 && row.index < (int)list.size())
                        paintPresetRow(g, y, list[size_t(row.index)], row.index == selectedPreset);
                    break;
                }
                case RowKind::PresetSave:
                    paintPresetSaveRow(g, y);
                    break;
            }
        }
    }

    // Pointing down while the section is folded ("open me"), up while it is open ("fold me away"),
    // as in the patch browser's banks.
    void paintCollapseChevron(juce::Graphics& g, int y, juce::Colour col,
                              bool collapsed, int height)
    {
        const float cx = static_cast<float>(getWidth() - marginX - 8);
        const float cy = static_cast<float>(y) + height * 0.5f;
        const float s  = 3.5f;

        juce::Path chevron;
        if (!collapsed)
        {
            chevron.startNewSubPath(cx - s * 1.4f, cy + s * 0.7f);
            chevron.lineTo(cx, cy - s * 0.7f);
            chevron.lineTo(cx + s * 1.4f, cy + s * 0.7f);
        }
        else
        {
            chevron.startNewSubPath(cx - s * 1.4f, cy - s * 0.7f);
            chevron.lineTo(cx, cy + s * 0.7f);
            chevron.lineTo(cx + s * 1.4f, cy - s * 0.7f);
        }
        g.setColour(col);
        g.strokePath(chevron, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // Reads as a folder inside the section: same indent as the rows, its own
    // chevron, and a count so the size of what is folded away is visible.
    void paintFactoryHeader(juce::Graphics& g, int y, int count)
    {
        g.setColour(AppTheme::palette().textSecondary);
        g.setFont(AppTheme::uiFont(fontRow));
        g.drawText("Factory (" + juce::String(count) + ")",
                   marginX, y, getWidth() - marginX * 2 - 16, rowH,
                   juce::Justification::centredLeft);
        paintCollapseChevron(g, y, AppTheme::palette().textSecondary,
                             factoryPresetsCollapsed, rowH);
    }

    void paintPresetRow(juce::Graphics& g, int y, const ModulePreset& preset, bool selected)
    {
        const auto& theme = AppTheme::palette();

        // Recalling a preset changed the module and left no trace of which one
        // it was, so a list of eight was eight identical rows and no way back
        // to the one you liked (issue #60). The recalled row is now marked.
        if (selected)
        {
            g.setColour(theme.buttonActive);
            g.fillRect(marginX - 4, y + 1, getWidth() - (marginX - 4) * 2, rowH - 2);
        }

        g.setColour(selected ? theme.textPrimary : theme.textSecondary);
        g.setFont(AppTheme::uiFont(fontRow));
        g.drawText(preset.name, marginX, y, getWidth() - marginX * 2 - xBtnW, rowH,
                   juce::Justification::centredLeft, true);

        if (!preset.builtIn)
        {
            g.setColour(theme.textMuted);
            g.setFont(AppTheme::uiFont(fontRow + 1.0f));
            g.drawText(juce::String::fromUTF8("\xc3\x97"), getWidth() - marginX - xBtnW, y,
                       xBtnW, rowH, juce::Justification::centred);
        }
    }

    // A parameter and what it currently reads, in its own units. The number is
    // a cell rather than plain text because it is a control: drag it to walk the
    // value, double-click it to type one in.
    void paintParamRow(juce::Graphics& g, juce::Rectangle<int> bounds, int i)
    {
        if (i < 0 || i >= (int)paramRows.size())
            return;
        const auto& r = paramRows[size_t(i)];
        const auto& theme = AppTheme::palette();

        // Flat rows: no stripes. The row being dragged is the only one that lights up.
        if (dragRow == i)
        {
            g.setColour(theme.buttonHover);
            g.fillRect(bounds);
        }

        const auto cell = valueCellFor(bounds);

        g.setColour(theme.textSecondary);
        g.setFont(AppTheme::uiFont(fontRow));
        g.drawText(r.name, marginX + 4, bounds.getY(),
                   cell.getX() - marginX - 8, bounds.getHeight(),
                   juce::Justification::centredLeft, true);

        // While one is being typed into, the editor is sitting on top of it.
        if (editingRow == i)
            return;

        if (r.isSwitch)
        {
            paintSwitchCell(g, cell, r);
            return;
        }

        g.setColour(theme.inputBackground);
        g.fillRoundedRectangle(cell.toFloat(), 5.0f);
        g.setColour(theme.borderColor.withAlpha(dragRow == i ? 1.0f : 0.45f));
        g.drawRoundedRectangle(cell.toFloat().reduced(0.5f), 5.0f, 1.0f);
        g.setColour(theme.textPrimary);
        g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),
                                               12.0f * AppTheme::uiFontScale(), juce::Font::plain)));
        g.drawText(valueTextOf(r), cell, juce::Justification::centred, false);
    }

    juce::String valueTextOf(const ParamRow& r) const
    {
        if (r.param == nullptr)
            return {};
        const auto* pd = r.param->getDescriptor();
        return pd == nullptr ? juce::String(r.param->getValue())
                             : ValueFormatters::format(ValueFormatters::inModule(module, *pd), r.param->getValue());
    }

    // A parameter the module wears as a button, drawn as one: lit while it is on
    // (anything above its lowest state), carrying the name of the state it is in.
    void paintSwitchCell(juce::Graphics& g, juce::Rectangle<int> cell, const ParamRow& r)
    {
        const auto& theme = AppTheme::palette();
        const auto* pd    = r.param->getDescriptor();
        const int   value = r.param->getValue();
        // Only a two-state switch lights up. A selector carries a different
        // legend for each of its states (LP, BP, HP), so lighting it from the
        // second one on would read as "HP is more on than LP".
        const bool  twoState = pd != nullptr && pd->maxValue - pd->minValue == 1;
        const bool  isOn     = twoState && value > pd->minValue;

        g.setColour(isOn ? theme.buttonActive : theme.buttonBackground);
        g.fillRoundedRectangle(cell.toFloat(), 3.0f);
        g.setColour(theme.borderColor);
        g.drawRoundedRectangle(cell.toFloat(), 3.0f, 1.0f);

        // The lit fill is whatever the theme uses for a pressed button, so the
        // lettering has to be picked off the fill rather than from the palette:
        // one of the themes lights it in a colour that dark text belongs on.
        g.setColour(isOn ? theme.buttonActive.contrasting(0.8f)
                         : (twoState ? theme.textSecondary : theme.textPrimary));
        g.setFont(AppTheme::uiFont(fontRowSmall));
        g.drawText(switchTextOf(r), cell.reduced(3, 0), juce::Justification::centred, false);
    }

    // What the button says in the state it is in: the module's own lettering
    // first, then whatever the parameter formats to, and On/Off as the last
    // resort for the plain switches that have neither.
    juce::String switchTextOf(const ParamRow& r) const
    {
        const int value = r.param->getValue();
        if (value >= 0 && value < (int)r.labels.size() && r.labels[size_t(value)].isNotEmpty())
            return r.labels[size_t(value)];

        const auto formatted = valueTextOf(r);
        if (formatted != juce::String(value))
            return formatted;

        const auto* pd = r.param->getDescriptor();
        if (pd != nullptr && pd->maxValue - pd->minValue == 1)
            return value > pd->minValue ? "On" : "Off";
        return formatted;
    }

    // Stepping a switch on to its next state, wrapping at the end, the way
    // clicking the button on the module's face does. Recorded as a whole
    // gesture at once: there is no drag to wait for.
    void toggleSwitch(int rowIdx)
    {
        if (rowIdx < 0 || rowIdx >= (int)paramRows.size())
            return;
        const auto& r = paramRows[size_t(rowIdx)];
        if (r.param == nullptr) return;
        const auto* pd = r.param->getDescriptor();
        if (pd == nullptr) return;

        const int oldValue = r.param->getValue();
        int newValue = oldValue + 1;
        if (newValue > pd->maxValue)
            newValue = pd->minValue;
        if (newValue == oldValue)
            return;

        r.param->setValue(newValue);
        if (onParamValue)         onParamValue(module, singleSection, pd->index, newValue);
        if (onParamValueComplete) onParamValueComplete(module, singleSection, pd->index,
                                                       oldValue, newValue);
        repaint();
    }

    void paintPresetSaveRow(juce::Graphics& g, int y)
    {
        const auto& theme = AppTheme::palette();
        auto row = juce::Rectangle<int>(marginX, y + 2, getWidth() - marginX * 2, rowH - 4);
        g.setColour(theme.borderColor.withAlpha(0.6f));
        g.drawRoundedRectangle(row.toFloat().reduced(0.5f), 3.0f, 1.0f);
        g.setColour(theme.textSecondary);
        g.setFont(AppTheme::uiFont(fontRowSmall));
        g.drawText("+ Save current settings", row, juce::Justification::centred);
    }

    // ── Mouse handling ──
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (rowsAreStale())
            return;   // see paint(): the rows point at a module the patch no longer has

        auto hr = findHit(e.getPosition());

        // Clicking anywhere else puts away whatever was being typed, keeping it.
        if (editingRow >= 0 && !(hr.type == HitType::ParamValue && hr.rowIdx == editingRow))
            finishValueEdit(true);

        if (hr.type == HitType::None) return;

        if (hr.type == HitType::ParamValue)
        {
            if (e.mods.isRightButtonDown()) return;

            // A switch has nothing to type or to drag: every click steps it on,
            // so a two-state one flips and a selector walks round its options.
            if (paramRows[size_t(hr.rowIdx)].isSwitch)
            {
                toggleSwitch(hr.rowIdx);
                return;
            }

            // Double-click types an exact figure in. A knob has 128 steps and no
            // way to say "440Hz"; this is the way to say it.
            if (e.getNumberOfClicks() >= 2)
            {
                beginValueEdit(hr.rowIdx);
                return;
            }

            auto* p = paramRows[size_t(hr.rowIdx)].param;
            if (p == nullptr) return;
            dragKind     = DragKind::ParamValue;
            dragRow      = hr.rowIdx;
            dragStartY   = e.getPosition().y;
            dragStartVal = p->getValue();
            repaint();
            return;
        }

        if (hr.type == HitType::ParamsHeader)
        { toggleSection(paramsSectionCollapsed, "inspectorParamsCollapsed"); return; }
        if (hr.type == HitType::MorphsHeader)
        { toggleSection(morphsSectionCollapsed, "inspectorMorphsCollapsed"); return; }
        if (hr.type == HitType::KnobsHeader)
        { toggleSection(knobsSectionCollapsed, "inspectorKnobsCollapsed"); return; }
        if (hr.type == HitType::CtrlsHeader)
        { toggleSection(ctrlsSectionCollapsed, "inspectorCtrlsCollapsed"); return; }

        // Right-clicking a preset row offers renaming, which has nowhere else to
        // go: the row already recalls on its left and deletes on its right.
        if (e.mods.isRightButtonDown())
        {
            if (hr.type != HitType::PresetRecall && hr.type != HitType::PresetDelete)
                return;
            const auto& list = presets();
            if (hr.rowIdx < 0 || hr.rowIdx >= (int)list.size()) return;
            if (list[size_t(hr.rowIdx)].builtIn) return;   // built-ins are not the user's to name

            juce::PopupMenu menu;
            menu.addItem(1, "Rename...");
            const int row = hr.rowIdx;
            menu.showMenuAsync(juce::PopupMenu::Options{}, [this, row](int result) {
                if (result == 1 && onPresetRename) onPresetRename(row);
            });
            return;
        }

        if (hr.type == HitType::MorphX)
        {
            auto& r = morphRows[size_t(hr.rowIdx)];
            int savedParamIndex = r.paramIndex;
            int savedSection = r.section;
            Module* savedModule = r.module;
            Parameter* p = r.param;
            if (p) { p->setMorphGroup(-1); p->setMorphRange(0); }
            rebuild();
            if (onRemove) onRemove(savedModule, savedSection, savedParamIndex, -1);
            return;
        }

        if (hr.type == HitType::MorphAmount)
        {
            dragKind     = DragKind::MorphAmount;
            dragRow      = hr.rowIdx;
            dragStartY   = e.getPosition().y;
            dragStartVal = morphRows[size_t(hr.rowIdx)].param
                         ? morphRows[size_t(hr.rowIdx)].param->getMorphRange() : 0;
            return;
        }

        if (hr.type == HitType::KnobX)
        {
            auto& r = knobRows[size_t(hr.rowIdx)];
            if (r.isMorphFader)
            {
                if (onMorphFaderKnobRemove) onMorphFaderKnobRemove();
            }
            else if (onKnobRemove)
            {
                onKnobRemove(r.section, r.moduleId, r.paramIndex);
            }
            rebuild();
            return;
        }

        if (hr.type == HitType::CtrlX)
        {
            auto& r = ctrlRows[size_t(hr.rowIdx)];
            if (onCtrlRemove) onCtrlRemove(r.section, r.moduleId, r.paramIndex);
            rebuild();
            return;
        }

        if (hr.type == HitType::PresetsHeader)
        {
            toggleSection(presetsSectionCollapsed, "inspectorPresetsCollapsed");
            return;
        }

        if (hr.type == HitType::FactoryHeader)
        {
            toggleSection(factoryPresetsCollapsed, "inspectorFactoryPresetsCollapsed");
            return;
        }

        // The owner performs these against the library and calls back in to
        // rebuild, so the list on screen can never disagree with what was written.
        if (hr.type == HitType::PresetRecall)
        {
            recallPreset(hr.rowIdx);
            return;
        }
        if (hr.type == HitType::PresetDelete)
        {
            if (onPresetDelete) onPresetDelete(hr.rowIdx);
            return;
        }
        if (hr.type == HitType::PresetSave)
        {
            if (onPresetSave) onPresetSave();
            return;
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        const int dy = dragStartY - e.getPosition().y;   // up is more

        if (dragKind == DragKind::MorphAmount)
        {
            if (dragRow < 0 || dragRow >= (int)morphRows.size()) return;
            auto& r = morphRows[size_t(dragRow)];
            if (r.param == nullptr) return;
            int val = juce::jlimit(-127, 127, dragStartVal + dy);
            r.param->setMorphRange(val);
            int span = std::abs(val);
            int dir  = (val >= 0) ? 0 : 1;
            if (onRangeChange) onRangeChange(r.module, r.section, r.paramIndex, span, dir);
            repaint();
            return;
        }

        if (dragKind == DragKind::ParamValue)
        {
            if (dragRow < 0 || dragRow >= (int)paramRows.size()) return;
            const auto& r = paramRows[size_t(dragRow)];
            if (r.param == nullptr) return;
            const auto* pd = r.param->getDescriptor();
            if (pd == nullptr) return;

            const int val = juce::jlimit(pd->minValue, pd->maxValue, dragStartVal + dy);
            if (val == r.param->getValue()) return;
            r.param->setValue(val);
            if (onParamValue) onParamValue(module, singleSection, pd->index, val);
            repaint();
        }
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        // One undo step for the whole drag, from where it started to where it
        // was let go, the same way the canvas records a knob.
        if (dragKind == DragKind::ParamValue && dragRow >= 0 && dragRow < (int)paramRows.size())
        {
            const auto& r = paramRows[size_t(dragRow)];
            if (r.param != nullptr && r.param->getValue() != dragStartVal)
                if (const auto* pd = r.param->getDescriptor())
                    if (onParamValueComplete)
                        onParamValueComplete(module, singleSection, pd->index,
                                             dragStartVal, r.param->getValue());
        }

        dragKind = DragKind::None;
        dragRow  = -1;
        repaint();
    }

    // ── Typing a value in ──
    void beginValueEdit(int rowIdx)
    {
        if (rowIdx < 0 || rowIdx >= (int)paramRows.size())
            return;
        const auto& r = paramRows[size_t(rowIdx)];
        if (r.param == nullptr || r.param->getDescriptor() == nullptr)
            return;
        if (r.isSwitch)
            return;   // a switch is clicked, never typed into

        const auto cell = valueCellFor(boundsOf(RowKind::ParamRow, rowIdx));
        if (cell.isEmpty())
            return;

        editingRow = rowIdx;
        const auto& theme = AppTheme::palette();
        valueEditor.setColour(juce::TextEditor::backgroundColourId, theme.inputBackground);
        valueEditor.setColour(juce::TextEditor::textColourId, theme.textPrimary);
        valueEditor.setColour(juce::TextEditor::outlineColourId, theme.buttonActive);
        valueEditor.setColour(juce::TextEditor::focusedOutlineColourId, theme.buttonActive);
        valueEditor.setFont(AppTheme::uiFont(fontRowSmall));
        valueEditor.setJustification(juce::Justification::centred);
        valueEditor.setBounds(cell);
        valueEditor.setText(valueTextOf(r), false);
        valueEditor.setVisible(true);
        valueEditor.selectAll();
        valueEditor.grabKeyboardFocus();
        repaint();
    }

    void finishValueEdit(bool commit)
    {
        if (editingRow < 0)
            return;

        // Cleared first: hiding the editor takes the focus away, which calls
        // straight back in here, and the second pass must find nothing to do.
        const int row = editingRow;
        const auto typed = valueEditor.getText();
        editingRow = -1;
        valueEditor.setVisible(false);

        if (commit)
            applyTypedValue(row, typed);
        repaint();
    }

    void applyTypedValue(int rowIdx, const juce::String& typed)
    {
        if (rowIdx < 0 || rowIdx >= (int)paramRows.size())
            return;
        const auto& r = paramRows[size_t(rowIdx)];
        if (r.param == nullptr) return;
        const auto* pd = r.param->getDescriptor();
        if (pd == nullptr) return;

        const int newValue = valueFromText(ValueFormatters::inModule(module, *pd), typed);
        const int oldValue = r.param->getValue();
        if (newValue < 0 || newValue == oldValue)
            return;

        r.param->setValue(newValue);
        if (onParamValue)         onParamValue(module, singleSection, pd->index, newValue);
        if (onParamValueComplete) onParamValueComplete(module, singleSection, pd->index,
                                                       oldValue, newValue);
    }

private:
    // ── Paint helpers ──
    void paintSectionTitle(juce::Graphics& g, int y, const juce::String& title, juce::Colour col)
    {
        // A title and a hairline above it: no wash, so the sections divide the panel without
        // shouting over the rows they hold.
        g.setColour(AppTheme::palette().borderColor);
        g.fillRect(0, y, getWidth(), 1);
        g.setColour(col);
        g.setFont(AppTheme::uiFont(fontTitle).withStyle("Bold"));
        g.drawText(title.toUpperCase(), marginX, y, getWidth() - marginX * 2, sectionTitleH,
                   juce::Justification::centredLeft);
    }

    void paintGroupHeader(juce::Graphics& g, int y, int group)
    {
        juce::Colour gc = ColorScheme::shown().morphColor[group];
        // The macro's colour as a dot, and its name in the theme's ink: the dot says which
        // macro this is, and green Macro 2 disappeared as text on light themes.
        g.setColour(gc);
        g.fillEllipse(static_cast<float>(marginX + 4), static_cast<float>(y) + groupHeaderH * 0.5f - 4.0f, 8.0f, 8.0f);
        g.setFont(AppTheme::uiFont(12.0f).withStyle("Bold"));
        g.setColour(AppTheme::palette().textPrimary);
        g.drawText(kGroupNames[group], marginX + 18, y, getWidth() - marginX * 2, groupHeaderH,
                   juce::Justification::centredLeft);
    }

    // An assignment row: an icon that says what kind it is, "parameter -> where it goes" with
    // an arrow, the module it belongs to under that, and the cross at the right. Macros, knobs
    // and MIDI CC all draw through here, so they read as one family told apart by their icon.
    enum class AssignIcon { Macro, Knob, Cc };

    void paintAssignIcon(juce::Graphics& g, AssignIcon kind, juce::Rectangle<float> r, juce::Colour c)
    {
        const float cx = r.getCentreX(), cy = r.getCentreY();
        switch (kind)
        {
            case AssignIcon::Macro:
            {
                // an arch, in the macro's own colour
                juce::Path arch;
                arch.startNewSubPath(cx - 7.0f, cy + 6.0f);
                arch.cubicTo(cx - 7.0f, cy - 8.0f, cx + 7.0f, cy - 8.0f, cx + 7.0f, cy + 6.0f);
                g.setColour(c);
                g.strokePath(arch, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::rounded));
                break;
            }
            case AssignIcon::Knob:
                g.setColour(c);
                g.drawEllipse(cx - 8.0f, cy - 8.0f, 16.0f, 16.0f, 1.6f);
                g.drawLine(cx, cy, cx + 4.0f, cy - 4.5f, 1.8f);
                break;
            case AssignIcon::Cc:
            {
                auto pill = juce::Rectangle<float>(r.getX(), cy - 8.0f, 28.0f, 16.0f);
                g.setColour(c.withAlpha(0.22f));
                g.fillRoundedRectangle(pill, 4.0f);
                g.setColour(c.withAlpha(0.8f));
                g.drawRoundedRectangle(pill.reduced(0.5f), 4.0f, 1.0f);
                g.setFont(AppTheme::uiFont(10.0f).withStyle("Bold"));
                g.drawText("CC", pill.toNearestInt(), juce::Justification::centred, false);
                break;
            }
        }
    }

    // Where the cross is: right edge, centred in the row
    juce::Rectangle<int> removeCellFor(int y) const
    {
        return { getWidth() - marginX - xBtnW, y + (assignRowH - xBtnW) / 2, xBtnW, xBtnW };
    }

    void paintAssignRow(juce::Graphics& g, int y, AssignIcon kind, juce::Colour iconColour,
                        const juce::String& paramName, const juce::String& target,
                        const juce::String& moduleName, bool isGlobal, int reserveRight, bool lastRow)
    {
        const auto& pal = AppTheme::palette();
        const int w = getWidth();

        // A hairline between rows, so each assignment stands apart. Not under the last one of a
        // section: the next section's title brings its own rule, and two lines in a row is noise.
        if (!lastRow)
        {
            g.setColour(pal.borderColor.withAlpha(0.5f));
            g.fillRect(marginX, y + assignRowH - 1, w - marginX * 2, 1);
        }

        paintAssignIcon(g, kind, { static_cast<float>(marginX + 2), static_cast<float>(y + (assignRowH - 24) / 2), 30.0f, 24.0f },
                        iconColour);

        // Remove: a light cross
        {
            const auto c = removeCellFor(y).toFloat().getCentre();
            g.setColour(pal.textMuted);
            g.drawLine(c.x - 3.5f, c.y - 3.5f, c.x + 3.5f, c.y + 3.5f, 1.4f);
            g.drawLine(c.x - 3.5f, c.y + 3.5f, c.x + 3.5f, c.y - 3.5f, 1.4f);
        }

        const int textX = marginX + 38;
        const int textRight = w - marginX - xBtnW - 6 - reserveRight;
        const int textW = juce::jmax(0, textRight - textX);
        const bool twoLines = isGlobal && moduleName.isNotEmpty();
        const int lineY = twoLines ? y + 5 : y + (assignRowH - 18) / 2;

        // "parameter -> target"
        const juce::Font font(AppTheme::uiFont(fontRow));
        const juce::Font targetFont(AppTheme::uiFont(fontRow).withStyle("Bold"));
        const float targetW = targetFont.getStringWidthFloat(target);
        const float arrowW = 22.0f;
        const float paramMax = juce::jmax(0.0f, static_cast<float>(textW) - arrowW - targetW);
        const float paramW = juce::jmin(font.getStringWidthFloat(paramName), paramMax);

        g.setColour(pal.textPrimary);
        g.setFont(font);
        g.drawText(paramName, textX, lineY, static_cast<int>(paramW) + 1, 18, juce::Justification::centredLeft, true);

        const float ax = static_cast<float>(textX) + paramW + 5.0f;
        const float ay = static_cast<float>(lineY) + 9.0f;
        g.setColour(pal.textMuted);
        g.drawLine(ax, ay, ax + 10.0f, ay, 1.4f);
        g.drawLine(ax + 10.0f, ay, ax + 6.5f, ay - 3.0f, 1.4f);
        g.drawLine(ax + 10.0f, ay, ax + 6.5f, ay + 3.0f, 1.4f);

        g.setColour(kind == AssignIcon::Macro ? iconColour : pal.textSecondary);
        g.setFont(targetFont);
        g.drawText(target, static_cast<int>(ax + 15.0f), lineY, static_cast<int>(targetW) + 2, 18,
                   juce::Justification::centredLeft, false);

        // The module it belongs to, small, underneath
        if (twoLines)
        {
            g.setColour(pal.textMuted);
            g.setFont(AppTheme::uiFont(fontRowSmall));
            g.drawText(moduleName, textX, y + 23, textW, 14, juce::Justification::centredLeft, true);
        }
    }

    void paintMorphRow(juce::Graphics& g, int y, int i, const MorphRow& r, bool isGlobal)
    {
        const juce::Colour gc = ColorScheme::shown().morphColor[r.group];
        paintAssignRow(g, y, AssignIcon::Macro, gc, r.paramName, kGroupNames[r.group], r.moduleName,
                       isGlobal, amountW + 6, i == static_cast<int>(morphRows.size()) - 1);

        // Amount: how far the macro moves it, to the left of the cross
        if (r.param != nullptr)
        {
            const int morphRange = r.param->getMorphRange();
            const auto cross = removeCellFor(y);
            juce::Rectangle<int> amRect(cross.getX() - 6 - amountW, y + (assignRowH - 20) / 2, amountW, 20);
            g.setColour(AppTheme::palette().inputBackground);
            g.fillRoundedRectangle(amRect.toFloat(), 5.0f);
            const float fraction = static_cast<float>(morphRange) / 127.0f;
            const float midXf = amRect.getX() + amRect.getWidth() * 0.5f;
            const float barW = std::abs(fraction) * (amRect.getWidth() * 0.5f);
            const float barX = (fraction >= 0.0f) ? midXf : midXf - barW;
            g.setColour(gc.withAlpha(0.75f));
            g.fillRoundedRectangle(barX, float(amRect.getY()), barW, float(amRect.getHeight()), 4.0f);
            g.setColour(AppTheme::palette().borderColor);
            g.drawVerticalLine(int(midXf), float(amRect.getY()), float(amRect.getBottom()));
            g.setColour(juce::Colours::white.withAlpha(0.92f));
            g.setFont(AppTheme::uiFont(10.0f));
            g.drawText(juce::String(morphRange), amRect, juce::Justification::centred);
            g.setColour(gc.withAlpha(0.4f));
            g.drawRoundedRectangle(amRect.toFloat().reduced(0.5f), 5.0f, 1.0f);
        }
    }

    void paintHwRow(juce::Graphics& g, int y, int i, const HwRow& r, bool isGlobal, juce::Colour accent)
    {
        const bool isCc = r.label.startsWith("CC");
        const bool last = i == static_cast<int>((isCc ? ctrlRows.size() : knobRows.size())) - 1;
        paintAssignRow(g, y, isCc ? AssignIcon::Cc : AssignIcon::Knob,
                       isCc ? accent : AppTheme::palette().textSecondary,
                       r.paramName, r.label, r.moduleName, isGlobal, 0, last);
    }

    void paintParamName(juce::Graphics& g, int x, int y, int w,
                        const juce::String& paramName, const juce::String& moduleName, bool isGlobal)
    {
        if (isGlobal && moduleName.isNotEmpty())
        {
            g.setColour(AppTheme::palette().textMuted);
            g.setFont(AppTheme::uiFont(fontRowSmall));
            g.drawText(moduleName, x, y, w, rowH / 2, juce::Justification::bottomLeft, true);
            g.setColour(AppTheme::palette().textPrimary);
            g.setFont(AppTheme::uiFont(fontRowSmall));
            g.drawText(paramName, x, y + rowH / 2, w, rowH / 2, juce::Justification::topLeft, true);
        }
        else
        {
            g.setColour(AppTheme::palette().textPrimary);
            g.setFont(AppTheme::uiFont(fontRow));
            g.drawText(paramName, x, y, w, rowH, juce::Justification::centredLeft, true);
        }
    }

    // Folding a section changes how tall the list is, so the panel relays out
    // and the choice is remembered between runs.
    void toggleSection(bool& flag, const char* key)
    {
        setCollapsed(flag, key, !flag);
        if (onPresetsCollapsedChanged) onPresetsCollapsedChanged();
    }

    // ── Build helpers ──
    // Only the parameters that are really the module's own: "morph" entries are
    // the morph pseudo-parameters and "custom" ones are display state this
    // editor invented, and neither is a knob anybody turns here.
    void buildParamsFromModule(Module* m)
    {
        // The module's own face, when the panel has been given the theme: it is
        // what says which parameters are buttons rather than knobs.
        const ModuleTheme* face = nullptr;
        if (themeData != nullptr && m->getDescriptor() != nullptr)
            face = themeData->getModuleTheme(m->getDescriptor()->componentId);

        for (auto& p : m->getParameters())
        {
            const auto* pd = p.getDescriptor();
            if (pd == nullptr || pd->paramClass != "parameter")
                continue;
            if (pd->maxValue <= pd->minValue)
                continue;
            // A frame's variant fills the frame's parameter count with placeholders G1-Mods
            // names "unused N" (make_nme_data.py): kept in the data and the dumps, not a knob
            if (m->getDescriptor() != nullptr && m->getDescriptor()->frame >= 0
                && pd->name.startsWith("unused"))
                continue;

            ParamRow row;
            row.param = &p;
            row.name  = pd->name.isNotEmpty() ? pd->name
                                              : "param " + juce::String(pd->index);

            if (face != nullptr)
                for (const auto& tb : face->buttons)
                {
                    if (tb.componentId != pd->componentId)
                        continue;
                    // Increment pairs are the up/down arrows beside a display and
                    // call buttons run a method rather than hold a value, so
                    // neither is a state this row could show or step.
                    if (tb.isIncrement || tb.isCall)
                        break;
                    row.isSwitch = true;
                    row.labels   = tb.labels;
                    break;
                }

            paramRows.push_back(std::move(row));
        }
    }

    void buildMorphsFromModule(Module* m, int sec)
    {
        for (auto& p : m->getParameters())
        {
            int g = p.getMorphGroup();
            if (g < 0 || g > 3) continue;
            auto* pd = p.getDescriptor();
            if (pd == nullptr) continue;
            morphRows.push_back({ g, pd->index, sec, m, const_cast<Parameter*>(&p),
                                  pd->name, juce::String() });
        }
    }

    void buildMorphsFromPatch()
    {
        if (patch == nullptr) return;
        for (const auto& ma : patch->morphAssignments)
        {
            auto& container = patch->getContainer(ma.section);
            auto* mod = container.getModuleByIndex(ma.module);
            if (mod == nullptr) continue;
            auto* param = mod->getParameter(ma.param);
            if (param == nullptr) continue;
            auto* pd = param->getDescriptor();
            auto* md = mod->getDescriptor();
            morphRows.push_back({ ma.morph, ma.param, ma.section, mod, param,
                                  pd ? pd->name : "?",
                                  md ? md->fullname : mod->getTitle() });
        }
    }

    void buildHwFromModule(Module* m, int sec)
    {
        if (patch == nullptr) return;
        int modId = m->getContainerIndex();

        // Knob assignments for this module
        for (int k = 0; k < 23; ++k)
        {
            if (!KnobAssignmentMessage::isValidKnob(k)) continue;
            const auto& ka = patch->knobAssignments[static_cast<size_t>(k)];
            if (!ka.assigned || ka.section != sec || ka.module != modId) continue;
            auto* param = m->getParameter(ka.param);
            auto* pd = param ? param->getDescriptor() : nullptr;
            knobRows.push_back({ KnobAssignmentMessage::getKnobName(k),
                                 pd ? pd->name : "param " + juce::String(ka.param),
                                 juce::String(), sec, modId, ka.param });
        }

        // MIDI CC assignments for this module
        for (const auto& ca : patch->ctrlAssignments)
        {
            if (ca.section != sec || ca.module != modId) continue;
            auto* param = m->getParameter(ca.param);
            auto* pd = param ? param->getDescriptor() : nullptr;
            ctrlRows.push_back({ "CC " + juce::String(ca.control),
                                 pd ? pd->name : "param " + juce::String(ca.param),
                                 juce::String(), sec, modId, ca.param });
        }
    }

    void buildHwFromPatch()
    {
        if (patch == nullptr) return;

        // All knob assignments
        for (int k = 0; k < 23; ++k)
        {
            if (!KnobAssignmentMessage::isValidKnob(k)) continue;
            const auto& ka = patch->knobAssignments[static_cast<size_t>(k)];
            if (!ka.assigned) continue;

            // A knob driving one of the four morph groups. There is no module
            // to look up: section 2 is the patch's own morph pseudo-section,
            // module 1, param 0-3, which is why these never used to appear here
            // at all while the Knob Floater showed them (issue #63). The Morph
            // A/B fader's carrier lives on the same section and gets a row of
            // its own further down, so it is left out here.
            if (ka.section == 2)
            {
                if (ka.param >= 0 && ka.param < 4 && k != morphFaderKnob)
                    knobRows.push_back({ KnobAssignmentMessage::getKnobName(k),
                                         kGroupNames[ka.param], "Morph",
                                         ka.section, ka.module, ka.param });
                continue;
            }

            auto& container = patch->getContainer(ka.section);
            auto* mod = container.getModuleByIndex(ka.module);
            if (mod == nullptr) continue;
            auto* param = mod->getParameter(ka.param);
            auto* pd = param ? param->getDescriptor() : nullptr;
            auto* md = mod->getDescriptor();
            knobRows.push_back({ KnobAssignmentMessage::getKnobName(k),
                                 pd ? pd->name : "?",
                                 md ? md->fullname : mod->getTitle(),
                                 ka.section, ka.module, ka.param });
        }

        // All MIDI CC assignments
        for (const auto& ca : patch->ctrlAssignments)
        {
            auto& container = patch->getContainer(ca.section);
            auto* mod = container.getModuleByIndex(ca.module);
            if (mod == nullptr) continue;
            auto* param = mod->getParameter(ca.param);
            auto* pd = param ? param->getDescriptor() : nullptr;
            auto* md = mod->getDescriptor();
            ctrlRows.push_back({ "CC " + juce::String(ca.control),
                                 pd ? pd->name : "?",
                                 md ? md->fullname : mod->getTitle(),
                                 ca.section, ca.module, ca.param });
        }
    }

    // ── State ──
public:
    // Which module the rows were built from. The pointer is re-resolved by
    // every rebuild and is only valid between one rebuild and the next; the
    // reference beside it is what survives (issue #61).
    ModuleRef              moduleRef;
    Module*                module        = nullptr;
    Patch*                 patch         = nullptr;
    // Presets are shown for whichever single module is selected. The list is
    // read straight from the library rather than copied, so a save or a delete
    // made anywhere else is on screen at the next rebuild.
    const ModulePresetLibrary* presetLibrary = nullptr;
    // The module faces, for telling a button apart from a knob. Null until the
    // owner hands them over, and every parameter reads as a number then.
    const ThemeData*           themeData     = nullptr;
private:
    int                    singleSection = -1;
    int                    morphFaderKnob = -1;         // physical knob driving the A/B fader
    int                    morphFaderCarrierGroup = -1; // spare morph group used as carrier
    std::vector<MorphRow>  morphRows;
    std::vector<HwRow>     knobRows;
    std::vector<HwRow>     ctrlRows;
    std::vector<ParamRow>  paramRows;

    std::vector<LayoutRow> layout;
    int layoutHeight = 0;

    enum class DragKind { None, MorphAmount, ParamValue };
    DragKind dragKind = DragKind::None;
    int dragRow      = -1;
    int dragStartY   = 0;
    int dragStartVal = 0;

    // One editor, kept for the life of the list and moved onto whichever value
    // is being typed into. A per-edit editor would have to be destroyed from
    // inside its own focus-lost callback, which is a trap this sidesteps.
    juce::TextEditor valueEditor;
    int editingRow = -1;
};

// ─── InspectorPanel ──────────────────────────────────────────────────────────

InspectorPanel::InspectorPanel()
{
    titleLabel.setText("Inspector", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(AppTheme::uiFont(15.0f).withStyle("Bold")));
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(titleLabel);

    nameLabel.setText("Name", juce::dontSendNotification);
    nameLabel.setFont(juce::Font(AppTheme::uiFont(11.0f).withStyle("Bold")));
    nameLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(nameLabel);

    nameEditor.setFont(juce::Font(AppTheme::uiFont(15.0f).withStyle("Bold")));
    nameEditor.setSelectAllWhenFocused(true);
    nameEditor.setIndents(6, 0);
    nameEditor.setTooltip("Click to rename this module");
    nameEditor.setInputRestrictions(Module::kMaxTitleLength);
    nameEditor.addListener(this);
    nameEditor.setEnabled(false);
    addAndMakeVisible(nameEditor);

    sectionLabel.setFont(juce::Font(AppTheme::uiFont(11.0f).withStyle("Bold")));
    sectionLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(sectionLabel);

    // Shares the section row, right-aligned: what this one module costs the DSP
    // while the header bar shows what the whole patch costs (issue #31).
    dspLabel.setFont(juce::Font(AppTheme::uiFont(11.0f).withStyle("Bold")));
    dspLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(dspLabel);

    // Assignments list (morphs + knobs + CCs)
    assignmentsList = std::make_unique<AssignmentsListComponent>();
    assignmentsList->onRemove = [this](Module* mod, int section, int paramIndex, int /*group*/)
    {
        if (onMorphGroupChanged && mod)
            onMorphGroupChanged(section, mod, paramIndex, -1);
        repaint();
    };
    assignmentsList->onRangeChange = [this](Module* mod, int section, int paramIndex, int span, int dir)
    {
        if (onMorphRangeChanged && mod)
            onMorphRangeChanged(section, mod, paramIndex, span, dir);
        repaint();
    };

    assignmentsList->onKnobRemove = [this](int section, int moduleId, int paramId)
    {
        if (onKnobRemoved) onKnobRemoved(section, moduleId, paramId, -1);
    };
    assignmentsList->onCtrlRemove = [this](int section, int moduleId, int paramId)
    {
        if (onMidiCtrlRemoved) onMidiCtrlRemoved(section, moduleId, paramId, -1);
    };
    assignmentsList->onMorphFaderKnobRemove = [this]()
    {
        if (onMorphFaderKnobRemove) onMorphFaderKnobRemove();
    };

    assignmentsList->onParamValue = [this](Module* mod, int section, int paramIndex, int value)
    {
        if (onParameterChanged && mod) onParameterChanged(section, mod, paramIndex, value);
    };
    assignmentsList->onParamValueComplete = [this](Module* mod, int section, int paramIndex,
                                                   int oldValue, int newValue)
    {
        if (onParameterEditComplete && mod)
            onParameterEditComplete(section, mod, paramIndex, oldValue, newValue);
    };

    assignmentsList->onPresetRecall = [this](int index)
    {
        if (auto* m = currentModule()) if (onPresetRecall) onPresetRecall(currentSection(), m, index);
    };
    assignmentsList->onPresetDelete = [this](int index)
    {
        if (auto* m = currentModule()) if (onPresetDelete) onPresetDelete(currentSection(), m, index);
    };
    assignmentsList->onPresetRename = [this](int index)
    {
        if (auto* m = currentModule()) if (onPresetRename) onPresetRename(currentSection(), m, index);
    };
    assignmentsList->onPresetSave = [this]()
    {
        if (auto* m = currentModule()) if (onPresetSave) onPresetSave(currentSection(), m);
    };
    // Folding the section changes how tall the list is, so the panel relays out.
    assignmentsList->onPresetsCollapsedChanged = [this]() { refreshMorphList(); };

    morphViewport.setViewedComponent(assignmentsList.get(), false);
    morphViewport.setScrollBarsShown(true, false);
    morphViewport.setScrollBarThickness(6);
    addAndMakeVisible(morphViewport);

    applyTheme();
}

InspectorPanel::~InspectorPanel() = default;

void InspectorPanel::applyTheme()
{
    const auto& theme = AppTheme::palette();
    titleLabel.setColour(juce::Label::textColourId, theme.textPrimary);
    nameLabel.setColour(juce::Label::textColourId, theme.textMuted);
    sectionLabel.setColour(juce::Label::textColourId, theme.textMuted);
    dspLabel.setColour(juce::Label::textColourId, theme.textMuted);
    nameEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    nameEditor.setColour(juce::TextEditor::textColourId, theme.textPrimary);
    nameEditor.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    nameEditor.setColour(juce::TextEditor::focusedOutlineColourId, theme.buttonActive);
    morphViewport.sendLookAndFeelChange();
    if (assignmentsList)
        assignmentsList->repaint();
    repaint();
}

void InspectorPanel::setPatch(Patch* p)
{
    currentPatch = p;

    // Detaching: the assignments list caches its own Patch and Module pointers,
    // so they must be dropped here or they outlive the patch being replaced.
    if (p == nullptr)
    {
        currentRef.clear();
        assignmentsList->setPatchWide(nullptr);
        return;
    }

    if (currentModule() == nullptr)
    {
        titleLabel.setText("Inspector", juce::dontSendNotification);
        sectionLabel.setText("Nothing selected", juce::dontSendNotification);
        dspLabel.setText({}, juce::dontSendNotification);
        nameLabel.setVisible(false);
        nameEditor.setVisible(false);
        assignmentsList->setPatchWide(p);
        resized();
        repaint();
    }
}

void InspectorPanel::setModule(Module* module, int section)
{
    if (module == nullptr) { clearModule(); return; }

    currentRef = { section, module->getContainerIndex() };

    auto* desc = module->getDescriptor();
    titleLabel.setText(desc ? desc->fullname : "Module", juce::dontSendNotification);
    sectionLabel.setText(section == 1 ? "POLY AREA" : "COMMON AREA", juce::dontSendNotification);
    dspLabel.setText(desc ? formatDspCost(desc->cycles) + " DSP" : juce::String(),
                     juce::dontSendNotification);
    nameLabel.setVisible(true);
    nameEditor.setVisible(true);
    nameEditor.setEnabled(true);
    nameEditor.setText(module->getTitle(), juce::dontSendNotification);

    // In single-module mode, the list needs access to the patch for knob/CC lookups
    if (currentPatch != nullptr)
        assignmentsList->patch = currentPatch;
    assignmentsList->setModule(module, section);
    resized();
    repaint();
}

void InspectorPanel::clearModule()
{
    currentRef.clear();
    nameEditor.setText("", juce::dontSendNotification);
    nameEditor.setEnabled(false);
    dspLabel.setText({}, juce::dontSendNotification);

    if (currentPatch != nullptr)
    {
        titleLabel.setText("Inspector", juce::dontSendNotification);
        sectionLabel.setText("Nothing selected", juce::dontSendNotification);
        nameLabel.setVisible(false);
        nameEditor.setVisible(false);
        assignmentsList->setPatchWide(currentPatch);
    }
    else
    {
        titleLabel.setText("Inspector", juce::dontSendNotification);
        sectionLabel.setText("", juce::dontSendNotification);
        nameLabel.setVisible(true);
        nameEditor.setVisible(true);
        assignmentsList->setModule(nullptr, -1);
    }
    resized();
    repaint();
}

void InspectorPanel::refreshMorphList()
{
    // Deleting the selected module, or undoing its add, repaints through here.
    // The reference simply stops resolving, and the panel falls back to the
    // patch-wide view instead of reading a module that is gone (issue #61).
    if (currentRef.isValid() && currentModule() == nullptr)
    {
        assignmentsList->moduleRef.clear();
        assignmentsList->module = nullptr;
        clearModule();
        return;
    }

    assignmentsList->rebuild();
    resized();
    repaint();
}

void InspectorPanel::repaintValues()
{
    if (assignmentsList)
        assignmentsList->repaint();
}

void InspectorPanel::setThemeData(const ThemeData* themeData)
{
    assignmentsList->themeData = themeData;
    refreshMorphList();
}

void InspectorPanel::setPresetLibrary(const ModulePresetLibrary* library)
{
    assignmentsList->presetLibrary = library;
    refreshMorphList();
}

void InspectorPanel::setSharedSettings(juce::PropertiesFile* settings)
{
    inspectorSettings = settings;
    if (settings != nullptr)
    {
        presetsSectionCollapsed = settings->getBoolValue("inspectorPresetsCollapsed", false);
        factoryPresetsCollapsed = settings->getBoolValue("inspectorFactoryPresetsCollapsed", true);
        paramsSectionCollapsed  = settings->getBoolValue("inspectorParamsCollapsed", false);
        morphsSectionCollapsed  = settings->getBoolValue("inspectorMorphsCollapsed", false);
        knobsSectionCollapsed   = settings->getBoolValue("inspectorKnobsCollapsed", false);
        ctrlsSectionCollapsed   = settings->getBoolValue("inspectorCtrlsCollapsed", false);
    }
}

void InspectorPanel::setSynthModel(SynthModel model)
{
    if (synthModel == model)
        return;
    synthModel = model;
    repaint();
}

void InspectorPanel::setMorphFaderKnob(int knobIndex, int carrierGroup)
{
    assignmentsList->setMorphFaderKnob(knobIndex, carrierGroup);
    resized();
    repaint();
}

void InspectorPanel::paint(juce::Graphics& g)
{
    const auto& theme = AppTheme::palette();
    g.fillAll(theme.backgroundPanel);

    // Miniature of the Nord Modular front-panel knob layout. The first 18
    // assignment slots map directly to the six physical columns, top-to-bottom.
    if (currentPatch != nullptr && getWidth() >= 170)
    {
        constexpr float mapW = 108.0f;
        const bool oneRow = synthModel == SynthModel::Ag1tek;
        const int rows = oneRow ? 1 : 3;
        const float mapH = oneRow ? 14.0f : 38.0f;
        constexpr float groupGap = 3.0f;
        constexpr float cellW = 12.0f;
        constexpr float groupPad = 3.0f;
        // The G1: six columns in four groups. The Micro: one column, its three knobs. AG1TEK: a row of eight.
        const std::vector<int> groupColumns = oneRow ? std::vector<int>{ 8 }
                                            : synthModel == SynthModel::Micro ? std::vector<int>{ 1 }
                                                                              : std::vector<int>{ 2, 2, 1, 1 };
        float groupsW = 0.0f;
        for (int columns : groupColumns)
            groupsW += groupPad * 2.0f + columns * cellW + groupGap;
        groupsW -= groupGap;
        auto map = juce::Rectangle<float>(static_cast<float>(getWidth() - margin) - juce::jmin(mapW, groupsW),
                                          static_cast<float>(margin) + (38.0f - mapH) * 0.5f, mapW, mapH);
        float x = map.getX();
        int knobColumn = 0;

        for (int columns : groupColumns)
        {
            const float groupW = groupPad * 2.0f + columns * cellW;
            auto group = juce::Rectangle<float>(x, map.getY(), groupW, mapH);
            g.setColour(theme.inputBackground);
            g.fillRoundedRectangle(group, 3.0f);
            g.setColour(theme.borderColor.withAlpha(0.75f));
            g.drawRoundedRectangle(group.reduced(0.5f), 3.0f, 1.0f);

            for (int col = 0; col < columns; ++col, ++knobColumn)
            {
                for (int row = 0; row < rows; ++row)
                {
                    const int knob = knobColumn * rows + row;
                    const bool assigned = currentPatch->knobAssignments[static_cast<size_t>(knob)].assigned;
                    const float cx = group.getX() + groupPad + cellW * (static_cast<float>(col) + 0.5f);
                    const float cy = group.getY() + 7.0f + static_cast<float>(row) * 12.0f;
                    auto led = juce::Rectangle<float>(cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);

                    if (assigned)
                    {
                        // A lit lens is a hardware colour, not a palette role: the
                        // accent green is deliberately darkened on light themes so
                        // status TEXT stays readable, which is the opposite of what
                        // a lamp needs — it made assigned knobs look unlit on Nord
                        // Classic. Fixed bright green instead, matching the fixed
                        // unlit colour below, with a rim highlight for the glass.
                        // The lamp colour is the theme's hardware LED (ColorScheme::ledStep): green
                        // by default, blue in Nord Classic and Mono.
                        const auto lamp = ColorScheme::shown().ledStep;
                        g.setColour(lamp.withAlpha(0.28f));
                        g.fillEllipse(led.expanded(2.0f));
                        g.setColour(lamp);
                        g.fillEllipse(led);
                        g.setColour(lamp.brighter(0.8f).withAlpha(0.75f));
                        g.drawEllipse(led.reduced(0.5f), 0.7f);
                    }
                    else
                    {
                        // The hardware's unlit lenses retain a deep green tint;
                        // using it consistently also keeps them visible on dark themes.
                        const auto lamp = ColorScheme::shown().ledStep;
                        g.setColour(lamp.withMultipliedBrightness(0.16f).withMultipliedSaturation(0.7f));
                        g.fillEllipse(led);
                        g.setColour(lamp.withMultipliedBrightness(0.32f).withMultipliedSaturation(0.6f));
                        g.drawEllipse(led.reduced(0.5f), 0.7f);
                    }
                }
            }
            x += groupW + groupGap;
        }
    }

    // "Knob panel" label beside the miniature, which is the panel's own and stays as it is
    if (currentPatch != nullptr && getWidth() >= 170)
    {
        g.setColour(theme.textMuted);
        g.setFont(AppTheme::uiFont(11.0f).withStyle("Bold"));
        auto label = juce::Rectangle<int>(margin + 2, margin, getWidth() - margin * 2 - (synthModel == SynthModel::Micro ? 44 : 116), 38);
        if (synthModel == SynthModel::Ag1tek)   // its row takes the width: the name goes on a second line
        {
            g.drawText("KNOB PANEL", label.removeFromTop(19), juce::Justification::bottomLeft, true);
            g.drawText("AG1TEK", label, juce::Justification::topLeft, true);
        }
        else
            g.drawText(synthModel == SynthModel::Micro ? "KNOB PANEL - MICRO" : "KNOB PANEL", label, juce::Justification::centredLeft, true);
    }

    // The Module block: a heading with the module's type in the accent, then its facts. Not drawn
    // at all when no module is selected.
    if (moduleShown)
    {
        const int w = getWidth();
        g.setColour(theme.borderColor);
        g.fillRect(0, moduleTopY, w, 1);

        g.setColour(theme.textMuted);
        g.setFont(AppTheme::uiFont(11.0f).withStyle("Bold"));
        const int headingH = moduleHeadingHeight();
        g.drawText("MODULE", margin + 2, moduleTopY, w / 2, moduleHeaderH, juce::Justification::centredLeft, false);

        auto* module = currentModule();
        int y = moduleTopY + headingH;
        if (module == nullptr)
            return;

        // The module's type, as Clavia calls it and not editable, in the accent. The name is the
        // title below, and says itself once. A long type wraps onto a second line, never cut.
        {
            const int typeW = w - margin * 2 - 70;
            auto layout = wrapped(titleLabel.getText(), AppTheme::uiFont(11.0f).withStyle("Bold"),
                                  theme.accentActive, juce::Justification::right, typeW);
            const float top = static_cast<float>(moduleTopY) + (static_cast<float>(headingH) - layout.getHeight()) * 0.5f;
            layout.draw(g, { static_cast<float>(margin + 70), top, static_cast<float>(typeW), layout.getHeight() });
        }

        // (the title line is the name editor, laid over this spot)
        y += moduleInfoRowH + 6;

        for (const auto& f : moduleFacts())
        {
            g.setColour(theme.textSecondary);
            g.setFont(AppTheme::uiFont(13.0f));
            g.drawText(f.label, margin + 6, y, 60, moduleInfoRowH, juce::Justification::centredLeft);
            const auto font = f.monospaced ? juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),
                                                                          12.0f * AppTheme::uiFontScale(), juce::Font::plain))
                                           : juce::Font(AppTheme::uiFont(13.0f));
            const int valueW = w - margin * 2 - 64;
            auto layout = wrapped(f.value, font, theme.textPrimary, juce::Justification::right, valueW);
            // one line sits in the middle of its row, as the label does; more start at the label's line
            const float top = f.height == moduleInfoRowH
                ? static_cast<float>(y) + (static_cast<float>(moduleInfoRowH) - layout.getHeight()) * 0.5f
                : static_cast<float>(y) + 6.0f;
            layout.draw(g, { static_cast<float>(margin + 66), top, static_cast<float>(valueW), layout.getHeight() });
            y += f.height;
        }
    }
}

juce::TextLayout InspectorPanel::wrapped(const juce::String& text, const juce::Font& font, juce::Colour colour,
                                         juce::Justification justification, int width) const
{
    juce::AttributedString s;
    s.setJustification(justification);
    s.setWordWrap(juce::AttributedString::byWord);
    s.append(text, font, colour);
    juce::TextLayout layout;
    layout.createLayout(s, static_cast<float>(juce::jmax(1, width)));
    return layout;
}

int InspectorPanel::moduleHeadingHeight() const
{
    const int typeW = getWidth() - margin * 2 - 70;
    const auto h = wrapped(titleLabel.getText(), AppTheme::uiFont(11.0f).withStyle("Bold"),
                           juce::Colours::black, juce::Justification::right, typeW).getHeight();
    return juce::jmax(moduleHeaderH, static_cast<int>(std::ceil(h)) + 16);
}

std::vector<InspectorPanel::ModuleFact> InspectorPanel::moduleFacts() const
{
    std::vector<ModuleFact> facts;
    auto* module = currentModule();
    if (module == nullptr)
        return facts;
    auto* desc = module->getDescriptor();

    const int valueW = getWidth() - margin * 2 - 64;
    auto add = [&](const juce::String& label, const juce::String& value, bool monospaced)
    {
        ModuleFact f { label, value, monospaced, moduleInfoRowH };
        const auto font = monospaced ? juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(),
                                                                    12.0f * AppTheme::uiFontScale(), juce::Font::plain))
                                     : juce::Font(AppTheme::uiFont(13.0f));
        auto layout = wrapped(value, font, juce::Colours::black, juce::Justification::right, valueW);
        if (layout.getNumLines() > 1)
            f.height = static_cast<int>(std::ceil(layout.getHeight())) + 12;
        facts.push_back(std::move(f));
    };

    // Who made it and what it comes from: the G1-Mods layer says both; Clavia's own types are Clavia's
    if (desc != nullptr)
    {
        if (desc->author.isNotEmpty())  add("By", desc->author, false);
        else if (!desc->layer)          add("By", "Clavia", false);
        if (desc->basedOn.isNotEmpty()) add("Based on", desc->basedOn, false);
    }
    add("Area", currentSection() == 1 ? "Poly" : "Common", false);
    add("DSP cost", desc != nullptr ? formatDspCost(desc->cycles) : juce::String("--"), true);
    return facts;
}

void InspectorPanel::paintOverChildren(juce::Graphics& g)
{
    // Right-edge divider so modules sitting next to the inspector stay visually
    // separate from it. Drawn over children so the scrolling content (which spans
    // the full width) can't leave it broken into segments.
    g.setColour(AppTheme::palette().borderColor);
    g.fillRect(getWidth() - 1, 0, 1, getHeight());
}

void InspectorPanel::resized()
{
    // From the top: the knob panel (its miniature, which has a place of its own and does not
    // change), then the Module block (the selected module's name, type, area and DSP cost), and
    // then the list. With no module selected there is no Module block: it is simply not there,
    // as a section of the list is not when it has nothing in it.
    const int x = margin;
    const int w = getWidth() - margin * 2;
    const bool hasMap = currentPatch != nullptr && getWidth() >= 170;

    int y = margin + (hasMap ? 38 + 10 : 0);
    moduleTopY = y;

    // The old header labels hold the texts, and are drawn by paint() now
    titleLabel.setBounds({});
    sectionLabel.setBounds({});
    dspLabel.setBounds({});
    nameLabel.setBounds({});

    moduleShown = currentModule() != nullptr;
    if (moduleShown)
    {
        y += moduleHeadingHeight();
        // The module's name is the title: the same text is what gets edited
        nameEditor.setBounds(x, y + 1, juce::jmax(0, w), moduleInfoRowH + 4);
        y += moduleInfoRowH + 6;
        for (const auto& f : moduleFacts())      // By, Based on, Area, DSP cost
            y += f.height;
        y += 8;
    }
    moduleBottomY = y;

    int remaining = getHeight() - y;
    if (remaining > 0)
    {
        morphViewport.setBounds(0, y, getWidth(), remaining);
        assignmentsList->setSize(getWidth(), assignmentsList->getHeight());
    }
}

void InspectorPanel::textEditorReturnKeyPressed(juce::TextEditor&)
{
    commitName();
    grabKeyboardFocus();
}

void InspectorPanel::textEditorFocusLost(juce::TextEditor&)
{
    commitName();
}

void InspectorPanel::commitName()
{
    auto* module = currentModule();
    if (module == nullptr) return;
    juce::String newName = nameEditor.getText().trim();
    if (newName.isEmpty()) { nameEditor.setText(module->getTitle(), juce::dontSendNotification); return; }
    juce::String oldName = module->getTitle();
    if (newName == oldName) return;
    // The undoable action applies setTitle; fall back to a direct set if unwired.
    if (onNameChanged) onNameChanged(currentSection(), module, oldName, newName);
    else module->setTitle(newName);
}
