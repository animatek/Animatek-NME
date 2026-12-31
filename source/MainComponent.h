#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <utility>
#include <vector>
#include "model/ModuleDescriptions.h"
#include "model/ModulePresets.h"
#include "model/ThemeData.h"
#include "model/Patch.h"
#include "model/PatchVariations.h"
#include "model/PatchExtras.h"
#include "model/SlotSet.h"
#include "model/PchFileIO.h"
#include "model/SnipFileIO.h"
#include "model/SynthSettings.h"
#include "midi/SynthHub.h"
#include "sync/BankTransferManager.h"
#include "sync/PatchSynchronizer.h"
#include "undo/PatchActions.h"
#include "ui/MainLayout.h"
#include "ui/EditorOptionsDialog.h"
#include "ui/PatchSettingsDialog.h"
#include "ui/ShortcutsDialog.h"
#include "ui/ThemesDialog.h"
#include "ui/PresetBrowserWindow.h"
#include "ui/KnobFloaterWindow.h"
#include "ui/KeyboardFloaterWindow.h"
#include "ui/PatchNotesFloaterWindow.h"
#include "ui/MutatorWindow.h"
#include "ui/SysexMonitorWindow.h"
#include "mcp/McpEventLog.h"
#include <array>
#if NME_MCP_BRIDGE
#include "mcp/McpBridgeServer.h"
#endif

class SynthSettingsDialog;
class MidiSettingsDialog;

class MainComponent : public juce::Component,
                      public juce::MenuBarModel,
                      public juce::FileDragAndDropTarget
{
public:
    explicit MainComponent(juce::ApplicationProperties& props);
    ~MainComponent() override;

    void resized() override;
    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& key) override;

    // Patch files dropped on the window (FileDragAndDropTarget), or handed over by the
    // system (the Dock icon, Finder's Open With: NmeApplication::anotherInstanceStarted).
    // Opened exactly as File > Open / Open Slot Set would; FileDrop sorts them.
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    void openFiles(const juce::StringArray& paths);

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex(int menuIndex, const juce::String& menuName) override;
    void menuItemSelected(int menuItemID, int topLevelMenuIndex) override;

    ModuleDescriptions& getModuleDescriptions() { return moduleDescs; }
    // G1-Mods: whether the slot's synth's OS has this module (it said 3.09 on connecting).
    bool slotTakesModule(int slot, const ModuleDescriptor& d) const
    { return !SynthSlot::valid(slot) || synthHub.forSlot(slot).takesModule(d); }

    // DAW project recall (the plugin, #94): the patch in every slot and the slot on screen,
    // as a block the host keeps in the project. Restoring puts the patches back in the
    // editor only (LOCAL): nothing is sent to the synth, because a project opening is not a
    // reason to overwrite what is on a real G1.
    juce::MemoryBlock captureSessionState();
    void restoreSessionState(const juce::MemoryBlock& block);
    bool isBlankSessionSlot(int slot) const;

    // Small slot-indexed accessors for McpRequestHandler (source/mcp/), which
    // needs to reach a specific slot's model/undo state without duplicating
    // MainComponent's own slot-lookup logic or requiring friend access.
    int getActiveSlot() const { return activeSlot; }
    int getActiveSynth() const { return synthHub.activeSynth(); }
    Patch* getSlotPatch(int slot) const { return slotPatches[slot].get(); }
    const juce::File& getSlotPatchFile(int slot) const { return slotPatchFiles[slot]; }
    juce::File getPatchesFolder() const { return editorOptions.getPatchesFolder(); }
    // Write a specific slot's patch (+ .var sidecar) to disk. No UI side effects,
    // so it is safe to call from the MCP handler. Returns false if the slot is
    // empty or the write failed.
    bool saveSlotPatchToFile(int slot, const juce::File& file);
    // Upload a slot's patch to the synth and, once the upload is ACKed, store it
    // into a bank location (bankSection 0-8 = banks 1-9, position 0-98). Async:
    // returns true after initiating; on a precondition failure returns false and
    // fills `error`. For the MCP store_to_bank tool.
    bool storeSlotPatchToBank(int slot, int bankSection, int position, juce::String& error);
    juce::UndoManager& getSlotUndoManager(int slot) { return slotUndoManagers[slot]; }
    UndoContext* getSlotUndoContext(int slot) const { return slotUndoContexts[slot].get(); }
    bool isPatchTransferInProgress() const
    {
        return synthHub.active().isUploadingPatch() || synthHub.active().isFetchingPatch();
    }
    const juce::File& getPresetLibraryRoot() const { return editorOptions.presetLibraryRoot; }
    bool createEmptyPatchInSlot(int slot, const juce::String& name, bool activate,
                                juce::String& error);
    bool loadPatchFileIntoSlot(int slot, const juce::File& file, bool activate,
                               juce::String& error);
    void prepareSlotModuleDeletion(int slot);

    // What the editor already knows about the synth, for the MCP bridge's
    // read-back tools (get_synth_status, read_lights, get_events). Nothing here
    // asks the synth anything: it is the state the UI was already drawing from,
    // made visible to a client that cannot see the screen.
    const ConnectionManager& getConnectionManager() const { return synthHub.active(); }
    BankTransferManager& getBankTransfer() { return bankTransfer; }
    bool isSlotLocal(int slot) const { return slot >= 0 && slot < numSlots && slotIsLocal[slot]; }
    bool isSlotEnableStateKnown() const { return activeState().enableStateKnown; }
    const std::array<bool, 4>& getLastEnabledSlots() const { return activeState().lastEnabled; }
    const std::array<int, 4>& getSynthVoiceCounts() const { return activeState().voiceCounts; }
    const SynthSettings& getCachedSynthSettings() const { return activeState().settings; }
    // False from a disconnect until the synth that answers next sends its settings.
    bool areSynthSettingsFromThisConnection() const { return activeState().settingsKnown; }
    const ThemeData& getThemeData() const { return themeData; }
    struct LightMeterFrame
    {
        std::array<int, 128> lights {};
        std::array<int, 128> meters {};
        int slot = -1;              // the slot that had synth focus when it arrived
        juce::int64 timeMs = 0;     // 0 = no frame since the editor started
    };
    const LightMeterFrame& getLastLightMeterFrame() const { return activeState().lastLightFrame; }
    McpEventLog& getMcpEventLog() { return mcpEventLog; }
    // A morph group's dial, by the same path as dragging it in the header bar.
    bool setSlotMorphValue(int slot, int group, int value, juce::String& error);
    // Sound a note on the synth's focused slot, released after durationMs.
    bool playNoteOnSynth(int note, int durationMs, juce::String& error);
    // The MCP bridge's connection tools, by the same paths as the MIDI settings
    // dialog (which also remembers the ports once the synth answers) and the
    // "reload the patch from the synth" command.
    void connectToPorts(const juce::String& inputId, const juce::String& outputId) { handleConnectionRequest(synthHub.activeSynth(), inputId, outputId); }
    void disconnectFromSynth() { handleDisconnectionRequest(synthHub.activeSynth()); }
    const juce::String& getLastInputId() const { return activeState().lastInputId; }
    const juce::String& getLastOutputId() const { return activeState().lastOutputId; }
    // Ask the synth for the patch in a slot again; the editor's copy of that slot is
    // replaced when it arrives, like any fetch.
    bool refetchSlotFromSynth(int slot, juce::String& error);

private:
    // The four slot canvases. There is deliberately no "the canvas" accessor:
    // canvasFor() is for anything driven by the model (a patch arriving for a
    // given slot, a light/meter frame), activeCanvas() only for what genuinely
    // follows the user's focus (zoom, shake, the View menu). See docs/MDI_PLAN.md.
    PatchCanvasComponent& canvasFor(int slot);
    PatchCanvasComponent& activeCanvas();
    void wireSlotView(int slot);
    void handleSlotFileCommand(int slot, const juce::String& cmd);
    // For the editor-wide canvas flags (mutator mode): a canvas left out comes
    // back on screen still drawing the previous state.
    void repaintAllCanvases();

    void newPatch();
    void openPatch();
    void storePatchToBank();
    // One click on the header's store button: put the patch back where it came
    // from, no dialog. Falls back to storePatchToBank() when the editor does not
    // know a location (a new patch, or one opened from a file).
    void quickStoreToBank();
    // Tell the synth to write a slot's patch into a bank location, remember it
    // as that slot's home, and say so in the status bar.
    void storeAndReport(int slot, int section, int position);
    void sendStoreToBank(int slot, int section, int position);
    // Work out where a synth-fetched patch lives by looking its name up in the
    // bank list, for the case the synth never told us (a patch already sitting
    // in a slot when the editor connected). Only fills in a location that is
    // still unknown, and only when the name is unique across the banks.
    void inferSlotBankLocation(int slot);
    // Refresh the header's store button from the active slot's known location.
    void updateStoreLocationDisplay();
    // Fetch a bank patch into a named slot (browser double-click and its
    // right-click "Load to Slot A..D").
    void loadBankPatchIntoSlot(int section, int position, int slot);
    // Opening a .pch shows the slot chooser (issue #21); the chosen destination
    // and Local flag are then applied by loadPatchFromFile.
    // onDone runs once the open is over: loaded, cancelled or failed (the drop
    // queue waits on it so its slot choosers come one at a time).
    void openPatchFileWithChooser(const juce::File& file, std::function<void()> onDone = {});
    void openNextDroppedPatch();
    static void applyInterfaceScale(float scale);
    void loadPatchFromFile(const juce::File& file, int targetSlot, bool localOnly);
    bool replacePatchInSlot(int slot, std::unique_ptr<Patch> patch,
                            const juce::File& sourceFile, bool activate,
                            bool loadVariations, juce::String& error);

    // ── Slot sets ──────────────────────────────────────────────────────────
    // A named group of patches for the four slots, kept as a folder in the
    // library's Sets/ (model/SlotSet.h). In MainComponentSlotSets.cpp.
    void saveSlotSet();
    void writeSlotSet(const juce::String& name, const juce::String& notes,
                      const std::array<SlotSet::Mode, 4>& modes, bool overwrite);
    void openSlotSetWithChooser();
    void loadSlotSet(const juce::File& manifest);   // says what it will do, then loads
    void startSlotSetLoad(const SlotSet& set, const juce::File& folder);
    void slotSetLoadTick();
    void finishSlotSetLoad();
    struct SlotSetLoad
    {
        enum class Stage { Patches, Focus, Enable };
        bool active = false;
        int synth = 0;                 // the synth the whole load is for
        Stage stage = Stage::Patches;
        SlotSet set;
        juce::File folder;
        std::vector<int> pending;      // slots still to load, A to D
        int current = -1;              // the slot whose load is in flight
        bool uploading = false;        // that load went to the synth: wait for its ACK
        bool uploadAcked = false;
        int quietTicks = 0;            // ticks the upload has been over without an ACK
        int stepTicks = 0;             // ticks spent on the current step
        int settleTicks = 0;           // ticks to wait before the next step
        std::array<bool, 4> mask {};   // the enable state to leave behind
        juce::StringArray loaded;
        juce::StringArray failed;
    };
    SlotSetLoad slotSetLoad;
    // Dropped patches still to open, and whether one of them has its slot chooser up.
    juce::StringArray droppedPatchQueue;
    bool droppedPatchOpening = false;
    bool fileDragHover = false;
    std::unique_ptr<juce::Timer> slotSetLoadTimer;
    void importSnippet();
    void importSnippetFromFile(int slot, const juce::File& file);
    void importSnippetFromFile(int slot, const juce::File& file, int targetGridX, int targetGridY);
    // G1-Mods: a slot only takes their modules when its synth's OS has them (it said 3.09 on
    // connecting). Returns false, and says why on the status bar, when the slot's synth would not.
    bool slotTakesTypes(int slot, const std::vector<int>& typeIds);
    // The module bar and menus offer them while the active synth has that OS.
    void refreshModsForActiveSynth();
    void refreshMissingModules();   // every canvas's greyed modules and its notice
    void saveSnippet(SnipData snip);
    void choosePresetLibraryFolder();
    // A patch AG1TEK asked to be opened here (NordLibrary::requestOpen). It goes to a slot of the
    // editor and never to the synth: saving it is what takes it back.
    void takeHandedPatch();
    void openHandedPatch(const juce::File& file);
    bool synthsSettling();
    juce::String patchContent(const Patch& patch) const;
    juce::String slotContent(int slot);   // its .pch, without the id of its extras
    juce::File handedPatch;
    juce::uint32 startedAt = 0;
    std::unique_ptr<juce::Timer> handedPatchTimer;
    void followSharedLibrary();   // AG1TEK, open at the same time, may choose another folder
    void applyEditorOptions(const EditorOptions& opts);
#if NME_MCP_BRIDGE
    void setMcpBridgeEnabled(bool enabled);
    // The exact stdio command an MCP client (Claude Code, Claude Desktop,
    // etc.) needs to register mcp-bridge/server.py - searched relative to
    // the running executable so it works from any checkout location.
    juce::String getMcpBridgeCommand() const;
#endif
    void applyUiTheme(int index, bool persist);
    // The user picks a theme: applyUiTheme plus the render style the theme sets (#90).
    void chooseUiTheme(int index);
    // Ctrl+T, whoever has the keyboard: the main window and the floaters take it as a key press; an open
    // menu or a dialog swallows it, so a light timer watches the keyboard for those
    void cycleUiThemeFromKey();
    // Developer aid: with NME_SNAPSHOT_DIR set, the editor saves PNGs of its own windows (drawn by JUCE,
    // so nothing on the desktop is captured, on Wayland too) and quits
    void saveSnapshotsAndQuit(const juce::File& dir);
    // The menu bar's menus, one after another, then on to saveSnapshotsAndQuit
    void snapshotMenus(const juce::File& dir, int index);
    std::unique_ptr<juce::Timer> themeKeyTimer;
    juce::uint32 lastThemeKeyMs = 0;
    bool themeKeyWasDown = false;
    void importThemeFile();
    void exportCurrentTheme();
    void loadCommunityIndexCache();
    void checkCommunityThemes(bool userAsked);
    int communityNewCount() const;
    void showCommunityThemes();
    void refreshCommunityThemesWindow();
    // The one window of everything about themes (View > Themes...): opens it on a page, or moves to it
    void showThemesDialog(ThemesDialog::Page page);
    // Hands it the list of themes and which one is in use
    void syncThemesDialog();
    void installCommunityTheme(const CommunityThemes::Entry& entry);
    // New version notice (#97): a newer release tag than this build, and whether the
    // user has not opened its menu item yet (that is what the red dot on About means).
    void checkNewVersion();
    bool newVersionOut() const;
    bool newVersionUnseen() const;
    void applyThemeLive(const EditorTheme& theme);   // theme editor preview, not in the registry
    void showThemeEditor();
    void toggleWireframe();
    void toggleSlotLock();    // Ctrl+L: opens go straight to the active slot, no question (#117)
    void toggleLeftPanel();   // Ctrl+I: inspector column (issue #38)
    void toggleRightPanel();  // Ctrl+Shift+I: patch browser
    // Zen (F6): the editing view with everything but the patch out of the way.
    // Performance (Shift+F6): no panels, bars or cables, only the modules and the macros
    // of the header. Both remember what was on screen and give it back (issue #118).
    enum class ViewMode { Normal, Zen, Performance };
    void toggleViewMode(ViewMode mode);
    void leaveViewMode();
    void toggleModuleIconBar();  // View menu: the module palette strip (issue #17)
    void togglePresetBrowser();
    void showPresetBrowser();
    void toggleKnobFloater();
    void toggleKeyboardFloater();
    void ensureKeyboardFloater();
    bool playComputerKey(const juce::KeyPress& key);  // Caps Lock keyboard (#124)
    bool computerKeysAnnounced = false;
    void togglePatchNotesFloater();
    void toggleMutatorWindow();
    void toggleSysexMonitor();
    void toggleSlotOpen(int slot);  // Show/hide one slot's sub-window in the work area
    void toggleFocusMode();         // F4 (F11 alias): blow the focused sub-window up to the full area
    bool handleFloaterShortcut(const juce::KeyPress& key);  // Ctrl+1..9, T
    void showFloaterWindow(juce::DocumentWindow& window, const juce::String& settingsPrefix);
    void saveFloaterState();
    void restoreFloaterWindows();  // reopen floaters that were open last session

    // Which slots are on screen, how they are arranged, and which one has focus.
    // Kept apart from the floater state: floaters are OS windows saved in screen
    // coordinates, which mean nothing for a sub-window of the work area.
    void saveMdiLayout();
    void restoreMdiLayout();
    // Once per connection, and only once: line the open sub-windows up with the
    // slots the synth has enabled (plus the hardware-focused slot, defensively).
    // After that the windows are the user's to open and close; the enable mask
    // is a single slot most of the time and changes on every slot press, so
    // following it live would keep closing everything but one.
    void scheduleSlotWindowReconcile(int synth);
    void reconcileSlotWindowsWithSynth(int synth, const std::array<bool, 4>& enabled);
    // Starts true: the constructor opens a slot before restoreMdiLayout() runs,
    // and that fires onLayoutChanged, which would save the default layout over
    // the stored one before it was ever read. Cleared when restore finishes.
    bool restoringMdiLayout = true;
    bool syncingSlotWindows = false;
    // What was on screen before Zen or Performance took it away
    ViewMode viewMode = ViewMode::Normal;
    struct SavedView { bool left = true, right = true, iconBar = true; } savedView;

    void showMidiSettingsDialog();
    void showPatchSettingsDialog();
    void showSynthSettingsDialog();
    void showEditorOptionsDialog();
    void openSynthSettingsDialog();
    void showBetaWarning(bool forceShow = false);
    void showKeyboardShortcutsDialog();

    // ── Borrowing the synth's display ─────────────────────────────────────
    // The G1 shows the active slot's patch name on its own display. With the
    // option on, a dialog on screen borrows it ("ANME 0.17v") and the patch name
    // goes back when the dialog closes. The caption does not name the dialog:
    // what is worth saying on a display whose job is to tell you which patch you
    // are on is only that the editor has taken it over.
    //
    // Nothing here goes near the patch. Only the SysEx that sets the name on
    // the synth is sent, so the editor's own Patch object is untouched: nothing
    // is marked modified, nothing lands on the undo stack, and the bank-location
    // matching, which works by comparing the patch name against the bank list,
    // goes on seeing the real name. The synth's copy is its edit buffer and is
    // not written to flash (see SetPatchTitleMessage).
    void announceDialogOnSynth(juce::Component* dialog);
    void setSynthCaption();
    void clearSynthCaption();
    bool canBorrowSynthDisplay() const;
    static juce::String makeSynthCaption();

    // Which slot's name is currently borrowed, or -1 when none is. Remembered
    // rather than re-read at restore time, so switching slot while a dialog is
    // open still gives the name back to the slot it was taken from.
    int synthCaptionSlot = -1;

    // The dialogs do not share a close path, so the caption is tied to the
    // dialog component's lifetime instead: a listener that fires when it is
    // deleted, whichever way it was dismissed, including the editor quitting
    // with it still on screen.
    struct SynthCaptionWatcher : public juce::ComponentListener
    {
        explicit SynthCaptionWatcher(MainComponent& o) : owner(o) {}
        void componentBeingDeleted(juce::Component& c) override
        {
            c.removeComponentListener(this);
            if (&c != watched)
                return;
            watched = nullptr;
            owner.clearSynthCaption();
        }
        MainComponent& owner;
        juce::Component* watched = nullptr;
    };
    SynthCaptionWatcher synthCaptionWatcher { *this };
    void randomizeSlotParameters(int slot, PatchCanvasComponent& canvas, bool gaussian);  // issue #22
    void saveSlotPatch(int slot);     // Ctrl+S: save this slot, not "the" slot (issue #22)
    void saveSlotPatchAs(int slot);   // Ctrl+Shift+S, same
    juce::File suggestedSaveFileForSlot(int slot, const juce::File& folder) const;
    void initializeModule(int slot, int section, Module* module);
    void handleSnapshotClick(int index, bool isShiftClick);
    void saveSnapshot(int index);
    void recallSnapshot(int index);
    void copySnapshot(int from, int to);
    void initSnapshot(int index);
    void applySnapshot(const ParamSnapshot& snap, const juce::String& undoName);
    void refreshSnapshotUi();
    void interpolateSnapshots(int fromIndex, int toIndex, float seconds);
    // targetVariation >= 0 marks that variation active on completion; -1 = mutator audition
    void startInterpolationTo(const ParamSnapshot& snap, float seconds, int targetVariation);
    void onInterpolationTick();
    void stopInterpolation(const char* reason);

    // Morph A/B fader (editor-side software morph between two captured sounds;
    // proof-of-concept for driving an editor macro from a physical panel knob).
    void setMorphEndpoint(bool isB, int snapIndex);  // snapIndex -1 = current sound
    void assignMorphKnob(int knobIndex);   // assign a panel knob (editor->synth) to drive the fader
    void rebuildMorphPairs();
    void applyMorphPosition(float t);        // t in [0,1]; live, no undo
    void armMorphKnobLearn();
    void clearMorphKnobAssignment();
    void resetMorphAB();
    void refreshMorphUi();
    /** Redraws the Knob Floater's cells from the patch, if it is on screen. The
        floater shows knobs assigned to the morph groups as well as to module
        parameters, so anything that moves a morph value has to say so here or
        those cells sit at whatever they last read (issue #64). */
    void refreshKnobFloater();
    void handleConnectionRequest(int synth, const juce::String& inputId, const juce::String& outputId);
    void handleDisconnectionRequest(int synth);
    void onConnectionStatusChanged(int synth, const ConnectionManager::Status& status);
    void attemptAutoConnect();            // every port saved as enabled
  public:
    void scanForEmulators();              // G1-Emu instances on their direct link (#83)
  private:
    bool autoConnectEmulatorsEnabled() const;
    bool isPortFreeForEmulator(int synth) const;
    static bool isEmulatorPort(const juce::String& id, const juce::String& name);
    static constexpr int kUnknownPortTryMs = 5000;
    static constexpr int kAutoNameAttempts = 5;   // a name the synth ignored is sent again this often   // how long a port with no known synth is tried at start
    void connectFoundEmulators(const std::vector<DirectLink::Instance>& found);
    // Right-click on a synth's name in the slot bar: rename it, release its port, or put another
    // synth on it (a G1-Emu left waiting, a free MIDI port).
    void showSynthMenu(int synth);
    void releaseSynthPort(int synth);
    std::vector<DirectLink::Instance> lastFoundEmulators;   // the last look's G1-Emu instances
    juce::StringArray setAsideEmulators;   // released by hand: not connected on their own again
    std::unique_ptr<juce::Timer> emulatorScanTimer;
    bool emulatorScanRunning = false;
    void attemptAutoConnect(int synth);
    void saveMidiSettings(int synth, const juce::String& inputId, const juce::String& outputId);
    void openURL(const juce::String& url);

    juce::ApplicationProperties& appProperties;
    ModuleDescriptions moduleDescs;
    ModulePresetLibrary modulePresets;
    ThemeData themeData;
    SynthHub synthHub;
    BankTransferManager bankTransfer { synthHub.active(), moduleDescs };
    std::unique_ptr<MainLayout> mainLayout;
    std::unique_ptr<juce::MenuBarComponent> menuBar;

    // Multi-slot state (4 slots: A/B/C/D)
    static constexpr int numSlots = kTotalSlots;   // global slots: synth * 4 + slot
    std::unique_ptr<Patch> slotPatches[numSlots];
    // Bumped every time a slot's patch object is replaced, so deferred work
    // scheduled for the old one (a delayed upload, say) can tell that it is
    // stale instead of pushing the wrong sound at the synth.
    int slotPatchGeneration[numSlots] {};
    juce::File slotPatchFiles[numSlots];
    juce::String slotFileContent[numSlots];   // slotContent, when that file was last read or written
    std::unique_ptr<PatchSynchronizer> slotSynchronizers[numSlots];
    juce::UndoManager slotUndoManagers[numSlots];
    std::unique_ptr<UndoContext> slotUndoContexts[numSlots];
    // A slot is "local" when its editor patch is not known to match the synth:
    // loaded via the Local option, or loaded/built while disconnected. Cleared
    // once the patch is uploaded to, or fetched from, the synth. Drives the
    // "LOCAL" badge in the slot bar (issue #21).
    bool slotIsLocal[numSlots] = {};
    // This slot's patch was fetched from the synth (as opposed to built here or
    // opened from a file), so looking its name up in the bank list to find where
    // it lives is a fair guess rather than an invention.
    bool slotPatchFromSynth[numSlots] = {};
    // Bank positions whose name matches this slot's patch, when there is more
    // than one: not an answer, but the shortlist the store dialog opens on.
    std::vector<std::pair<int, int>> slotBankCandidates[numSlots];
    void setSlotLocal(int slot, bool local);
    // The slot's patch has just been handed to the synth (uploadPatch): its edits go there from now on.
    void linkSlotToSynth(int slot);
    // The slot holds another patch: the bank position of the one before is not its own.
    void forgetBankLocation(int slot);

    int activeSlot = 0;  // Which slot is currently displayed in the UI
    int pendingBrowserLoadSlot = -1;  // Directed browser load target, while patch data is in flight

    EditorOptions editorOptions;
    std::unique_ptr<PresetBrowserWindow> presetBrowserWindow;
    std::unique_ptr<KnobFloaterWindow> knobFloaterWindow;
    // Community themes (#91): the last list read from animatek/nme-themes (also cached on
    // disk, so the menu can mark new ones before the network answers).
    juce::Component::SafePointer<ThemesDialog> themesDialog;
    std::vector<CommunityThemes::Entry> communityThemes;
    juce::StringArray communitySeenWhenOpened;   // the "New" badges in the open window
    bool communityBusy = false;
    juce::String communityStatus;
    std::unique_ptr<KeyboardFloaterWindow> keyboardFloaterWindow;
    std::array<int, 128> keyboardNoteSynth = [] { std::array<int, 128> a{}; a.fill(-1); return a; }();   // synth each held note went to
    std::unique_ptr<PatchNotesFloaterWindow> patchNotesFloaterWindow;
    std::unique_ptr<MutatorWindow> mutatorWindow;
    std::unique_ptr<SysexMonitorWindow> sysexMonitorWindow;

    // Local control socket for the MCP bridge (source/mcp/, mcp-bridge/) -
    // built and started at the end of the constructor once slots/moduleDescs
    // exist, torn down first thing in the destructor.
#if NME_MCP_BRIDGE
    std::unique_ptr<McpBridgeServer> mcpBridgeServer;
#endif

    // What the editor knows about each synth, one entry per port. The accessors above
    // and the dialogs read the active synth's; a synth's own callbacks write theirs.
    struct SynthState
    {
        SynthSettings settings;              // its last-known global settings
        bool settingsKnown = false;          // false from a disconnect until it sends them again
        // Last voice counts, light frame and slot enable state, kept for the MCP
        // bridge. Written on the message thread.
        std::array<int, 4> voiceCounts {};
        LightMeterFrame lastLightFrame;
        std::array<bool, 4> lastEnabled {};
        bool enableStateKnown = false;
        bool windowsReconciled = false;
        bool windowsReconcileScheduled = false;
        juce::String lastInputId, lastOutputId;   // ports of its last good connection
        int autoConnectRetries = 5;
        bool autoNameTried = false;   // the editor named this emulator already, this connection
        juce::String pendingAutoName;   // the name given, until the synth's settings come back with it
        int autoNameAttempts = 0;       // how many times it was sent this connection
    };
    std::array<SynthState, kMaxSynths> synthState;
    SynthState& activeState() { return synthState[static_cast<size_t>(synthHub.activeSynth())]; }
    const SynthState& activeState() const { return synthState[static_cast<size_t>(synthHub.activeSynth())]; }
    template <typename F> void forEachSynth(F&& f)
    {
        for (int s = 0; s < kMaxSynths; ++s)
            f(s, synthHub.synth(s));
    }

    McpEventLog mcpEventLog;
    bool pendingSynthSettingsDialogOpen = false;
    juce::Component::SafePointer<SynthSettingsDialog> synthSettingsDialog;
    // Open while the MIDI settings dialog is; told of every connection change.
    juce::Component::SafePointer<MidiSettingsDialog> midiSettingsDialog;
    // The same for the other windows a button or a shortcut opens: asking again closes it, not a second one
    juce::Component::SafePointer<PatchSettingsDialog> patchSettingsDialog;
    juce::Component::SafePointer<EditorOptionsDialog> editorOptionsDialog;
    juce::Component::SafePointer<ShortcutsDialog> shortcutsDialog;

    // Convenience accessors for current slot
    std::unique_ptr<Patch>& currentPatch() { return slotPatches[activeSlot]; }
    juce::File& currentPatchFile() { return slotPatchFiles[activeSlot]; }
    std::unique_ptr<PatchSynchronizer>& currentSynchronizer() { return slotSynchronizers[activeSlot]; }
    juce::UndoManager& undoManager() { return slotUndoManagers[activeSlot]; }
    std::unique_ptr<UndoContext>& undoContext() { return slotUndoContexts[activeSlot]; }

    // bringOnScreen=false is the synth-initiated path: adopt the slot, but never
    // open a sub-window the user has closed and never yank focus mid-drag.
    void switchToSlot(int slot, bool notifySynth = true, bool bringOnScreen = true);
    // Telling the synth which slot to focus is debounced: walking focus across
    // four sub-windows must not spray SlotActivated messages down the wire.
    void notifySynthOfSlot(int slot);
    void refreshForActiveSynth();
    bool isSynthShown(int synth) const;
    // What an AG1TEK is called: its OS says "Micro", the factory name, for every one of them. A
    // name given by hand stays; two at once are "AG1TEK" and "AG1TEK 2".
    void nameAg1tek(int synth);
    int  slotsOfSynth(int synth) const;   // the Micro Modular's one, or the rack's four
    bool slotExists(int slot) const;      // false for the slots a Micro does not have
    void updateSlotBarRows();
    // A synth's name where the user sees it: its row in the slot bar and its slot windows.
    void setSynthDisplayName(int synth, const juce::String& name);
    void renameSynth(int synth);   // double-click on its name in the slot bar
    // An emulator connected by the editor itself that still has its factory name, or answers to a
    // name another connected synth has, gets a name of its own. True when it was renamed.
    bool giveDuplicateEmulatorAName(int synth);
    // Zero a canvas's LEDs and meters. The synth streams them for one slot at a
    // time, so the slot being left has to be blanked or it freezes lit.
    void clearLightMeterData(int slot);
    int  pendingSynthSlot = -1;
    int  synthSlotGeneration = 0;
    bool inSlotFocusChange = false;   // switchToSlot -> focusSlot -> onSlotFocused
    void updateDspLoadDisplay();
  float synthDspLoad(int synth) const;

    // Module presets. wirePresetCallbacks() serves both the main window's
    // inspector and a slot window's, since the two are the same class driving
    // the same library.
    void initModulePresetLibrary();
    static juce::File appConfigFolder();
    juce::File presetsFolder() const;
    void wirePresetCallbacks(InspectorPanel& inspector, int slot);
    void recallModulePreset(int slot, int section, Module* module, int presetIndex);
    // After a save or a delete, every open inspector redraws its preset list, so
    // two windows showing the same module never disagree about what exists.
    void refreshInspectorPresets();
    // Deassign on the synth whatever the incoming sweep dropped: the panel's
    // LEDs do not follow a patch, only the incremental assignment messages.
    void clearDroppedPanelAssignments(int slot);
    void rebuildUndoContext(int slot);  // call after patch change
    // Modules an undo has just put back, filled by UndoContext::onModuleRestored
    // while the undo runs and read once it finishes: undoing a delete hands the
    // selection back rather than leaving you with nothing selected over the
    // module you just recovered.
    std::vector<std::pair<int, int>> restoredModules;   // {section, containerIndex}
    void runUndoRestoringSelection(int slot, bool redo);
    void clearSnapshots(int slot);     // call when patch changes

    // Parameter variations (8 per patch slot, persisted in a .var sidecar)
    PatchVariations variations[numSlots];

    // --- The extras library ---------------------------------------------------
    // Comments, patch notes, variations and Mutator exclusions have nowhere to
    // live on the synth, so a patch read back from it used to arrive stripped of
    // all of them. They are kept here as well, one entry per patch, found again
    // by the id a .pch carries or, for a patch off the wire, by its fingerprint.
    PatchExtrasStore patchExtras;
    juce::String slotExtrasId[numSlots];
    bool extrasDirty[numSlots] = {};
    std::unique_ptr<juce::Timer> extrasFlushTimer;

    /** Looks the slot's patch up in the library and applies whatever it finds.
        Used for patches arriving from the synth, which carry nothing. */
    void attachExtrasFromLibrary(int slot);
    /** Binds the slot to an entry and writes the patch's current extras into it,
        the file being the authority. Used when a patch is opened from disk. */
    void bindExtrasFromPatch(int slot);
    /** Notes that this slot's extras have changed; the flush timer writes them.
        Deliberately not a write per edit: variations are written through on
        every knob turn. */
    void markExtrasDirty(int slot) { if (slot >= 0 && slot < numSlots) extrasDirty[slot] = true; }
    void flushExtras(int slot);
    void flushAllExtras();
    // The modules marked as left out of mutation, gathered from the patch into its variations.
    void collectMutationExclusions(int slot);

    // The variations shared with AG1TEK over the direct link (midi/VariationsLink.h): whoever
    // changes them tells the other, and on a crossing this editor's stay.
    struct SharedVariations
    {
        int generation = -1;          // of the patch they were last told for (slotPatchGeneration)
        juce::String told;            // what both ends have
        int sequence = 0;
        juce::uint32 askedAt = 0;     // 0: no answer awaited
    };
    SharedVariations sharedVariations[kMaxSynths];
    std::unique_ptr<juce::Timer> sharedVariationsTimer;
    /** A patch fetched from AG1TEK: its variations are asked for before telling it ours. */
    void askHostVariations(int slot);
    void shareVariations();
    void takeHostVariations(int synth, const VariationsLink::Message& message);
    /** A cheap summary of everything the library would store for this slot. The
        flush timer watches it, which is what catches the edits that never pass
        through a callback: an undo, a redo, or anything the MCP bridge did. */
    juce::int64 extrasRevision(int slot) const;
    juce::int64 lastExtrasRevision[numSlots] = {};

    // Interpolation state
    struct InterpolationState {
        bool active = false;
        std::vector<ParamSnapshot::Entry> from;
        std::vector<ParamSnapshot::Entry> to;
        float durationMs = 0;
        float elapsedMs = 0;
        int targetSnapshot = -1;   // -1 = not a variation (mutator audition)
        std::array<int, 4> targetMorphs { 0, 0, 0, 0 };
    };
    InterpolationState interpolation;
    std::unique_ptr<juce::Timer> interpolationTimer;

    // The A-B ends and the control driving the fader live in the slot's
    // variations, so they are saved and recalled with the patch (issue #119).
    PatchVariations& ab() { return variations[activeSlot]; }
    struct MorphPair { int section, moduleId, paramId, aVal, bVal; };
    std::vector<MorphPair> morphPairs;     // cached differing params, rebuilt on capture
    bool morphLearnArmed = false;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
