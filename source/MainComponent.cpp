#include "MainComponent.h"
#include "patch/NordLibrary.h"
#include "ui/FileDrop.h"
#include "midi/SynthLink.h"
#include "midi/ComputerKeys.h"
#include "ui/CapsLock.h"
#include "ui/KnobMenu.h"
#include "ui/CcPicker.h"
#include "AppLog.h"
#include "ui/KnobDrag.h"
#include "model/PatchParser.h"
#include "model/PchFileIO.h"
#include "model/SessionState.h"
#include "ui/BankTransferDialog.h"
#include "ui/OsUpdateDialog.h"
#include "ui/MidiSettingsDialog.h"
#include "ui/PatchLocationDialog.h"
#include "ui/AboutDialog.h"
#include "help/ModuleHelpPopup.h"
#include "help/ModsHelp.h"
#include "ui/ThemesDialog.h"
#include "ui/ThemesLook.h"
#include "ui/ShortcutsDialog.h"
#include "ui/ShortcutTable.h"
#include "ui/FlatCloseButton.h"
#include "ui/EditorOptionsDialog.h"
#include "ui/SaveSlotSetDialog.h"
#include "ui/SelfOwnedDialog.h"
#include "ui/SlotSelectDialog.h"
#include "ui/PatchSettingsDialog.h"
#include "ui/SynthSettingsDialog.h"
#include "ui/AppTheme.h"
#include "ui/ThemeRegistry.h"
#include "ui/ThemeFile.h"
#include "ui/AppLookAndFeel.h"
#include "ui/VersionCheck.h"
#include "model/Mutator.h"
#include "format/ValueFormatters.h"
#include "protocol/StorePatchMessage.h"
#include "protocol/MorphKeyboardAssignmentMessage.h"
#include "protocol/KnobAssignmentMessage.h"
#include "protocol/MidiCtrlAssignmentMessage.h"
#include "protocol/ParameterEncoder.h"
#include "model/PatchSerializer.h"
#include "BinaryData.h"
#if NME_MCP_BRIDGE
#include "mcp/BridgeScript.h"
#endif
#include <iostream>
#include <set>
#include <climits>

// Menu ids for "show/hide slot": clear of the 200+ range the theme list takes.
static constexpr int kSlotMenuIdBase = 1000;

// Port 1 keeps the settings keys it always had, so an upgrade finds its saved ports;
// the others carry their number.
static juce::String portKey(const char* base, int synth) {
  return synth == 0 ? juce::String(base) : juce::String(base) + "_" + juce::String(synth + 1);
}

// One AppLookAndFeel as the default for as long as any editor is open (the plugin can
// have several); AppTheme colours whichever is the default, so it is set first.
static int appLookAndFeelUsers = 0;
static AppLookAndFeel& appLookAndFeel() {
  static AppLookAndFeel lf;
  return lf;
}

MainComponent::MainComponent(juce::ApplicationProperties &props)
    : appProperties(props) {
  if (appLookAndFeelUsers++ == 0)
    juce::LookAndFeel::setDefaultLookAndFeel(&appLookAndFeel());
  editorOptions = EditorOptions::load(appProperties.getUserSettings());
  // The keys people chose in Keyboard Shortcuts (#110), on top of the table's
  if (auto* st = appProperties.getUserSettings())
    Shortcuts::loadCustomKeys(st->getValue(Shortcuts::settingsKey));
  AppTheme::setPalette(ThemeRegistry::get(editorOptions.uiThemeIndex).app);
  // The library is shared with AG1TEK (NordLibrary): what was last chosen in either, or the one
  // AG1TEK made in Documents when this editor has none yet.
  if (auto shared = NordLibrary::chosen(); shared != juce::File())
    editorOptions.presetLibraryRoot = shared;
  else if (editorOptions.presetLibraryRoot != juce::File())
    NordLibrary::choose(editorOptions.presetLibraryRoot);
  else if (NordLibrary::defaultRoot().isDirectory())
    editorOptions.presetLibraryRoot = NordLibrary::defaultRoot();
  editorOptions.ensureLibraryFolders();
  applyInterfaceScale(editorOptions.uiScale);
  PatchCanvas::setCableStyle   (static_cast<int>(editorOptions.cableStyle));
  KnobDrag::setMode           (static_cast<int>(editorOptions.knobControl));
  PatchCanvas::setAutoUpload   (editorOptions.autoUpload);
  PatchCanvas::setCableOpacity (editorOptions.cableOpacity);
  PatchCanvas::setCableDragMode (editorOptions.cableDragMode);
  ValueFormatters::setPreferNoteNames (editorOptions.seqNoteNames);
  {
    const auto& rates = EditorOptions::sendRates();
    const int ri = juce::jlimit(0, static_cast<int>(rates.size()) - 1, editorOptions.sendRateIndex);
    synthHub.active().setParamSendRate(rates[static_cast<size_t>(ri)].batch,
                                       rates[static_cast<size_t>(ri)].intervalMs);
  }
  setWantsKeyboardFocus(true);

  // Helper: find a data file by probing multiple locations regardless of CWD.
  // Searches CWD, next to the executable, and up to 5 parent dirs of the
  // executable.
  auto findDataFile = [](const juce::String &relativePath) -> juce::File {
    // 1. Relative to CWD (works when launched from terminal in project root)
    auto f =
        juce::File::getCurrentWorkingDirectory().getChildFile(relativePath);
    if (f.existsAsFile())
      return f;

    // 2. Relative to the executable, going up 1..5 parent directories
    auto exeDir =
        juce::File::getSpecialLocation(juce::File::currentExecutableFile)
            .getParentDirectory();
    for (int i = 0; i < 5; ++i) {
      f = exeDir.getChildFile(relativePath);
      if (f.existsAsFile())
        return f;
      exeDir = exeDir.getParentDirectory();
    }

    return {}; // not found
  };

  QuickAddPopup::setSharedSettings(appProperties.getUserSettings());
  InspectorPanel::setSharedSettings(appProperties.getUserSettings());

  // Load module descriptions — prefer embedded BinaryData, fall back to disk
  if (BinaryData::modules_xmlSize > 0)
    moduleDescs.loadFromXmlString(juce::String::createStringFromData(
        BinaryData::modules_xml, BinaryData::modules_xmlSize));
  else {
    auto xmlPath = findDataFile("nmedit/libs/nordmodular/data/module-descriptions/modules.xml");
    if (xmlPath.existsAsFile()) moduleDescs.loadFromFile(xmlPath);
    else DBG("WARNING: modules.xml not found!");
  }

  // The G1-Mods layer: the modules a modified OS adds, in files of their own so Clavia's stay
  // as they are. Always loaded, so a patch with one opens; offered only when asked for.
  if (BinaryData::modsmodules_xmlSize > 0) {
    moduleDescs.addFromXmlString(juce::String::createStringFromData(
        BinaryData::modsmodules_xml, BinaryData::modsmodules_xmlSize));
    ModsHelp::loadFromJson(juce::String::fromUTF8(
        BinaryData::modshelp_json, BinaryData::modshelp_jsonSize));
    ModsHelp::setSharedSettings(appProperties.getUserSettings());
    for (const auto& d : moduleDescs.getAllModules()) {
      if (!ModuleDescriptions::isModsCategory(d.category)) continue;
      std::vector<std::pair<int, int>> byIndex;   // (index, width) of each real parameter
      for (const auto& pd : d.parameters)
        if (pd.paramClass == "parameter")
          byIndex.push_back({pd.index, d.frame >= 0 ? 7 : PatchSerializer::bitWidth(pd.maxValue)});   // a variant's are its frame's
      std::sort(byIndex.begin(), byIndex.end());
      std::vector<int> widths;
      for (const auto& [index, width] : byIndex) widths.push_back(width);
      ParameterEncoder::setWidthsFromData(d.index, std::move(widths));
    }
  }

  DBG("Loaded " + juce::String(moduleDescs.getModuleCount()) + " module descriptions");

  // Load classic theme — prefer embedded BinaryData, fall back to disk
  if (BinaryData::classictheme_xmlSize > 0)
    themeData.loadFromXmlString(juce::String::createStringFromData(
        BinaryData::classictheme_xml, BinaryData::classictheme_xmlSize));
  else {
    auto themePath = findDataFile("nmedit/libs/nordmodular/data/classic-theme/classic-theme.xml");
    if (themePath.existsAsFile()) themeData.loadFromFile(themePath);
    else DBG("WARNING: classic-theme.xml not found!");
  }

  if (BinaryData::modstheme_xmlSize > 0)
    themeData.loadFromXmlString(juce::String::createStringFromData(
        BinaryData::modstheme_xml, BinaryData::modstheme_xmlSize));   // added to Clavia's

  DBG("Loaded " + juce::String(themeData.getModuleThemeCount()) + " module themes");

  // Menu bar
  menuBar = std::make_unique<juce::MenuBarComponent>(this);
  addAndMakeVisible(menuBar.get());

  // Main layout
  mainLayout = std::make_unique<MainLayout>(moduleDescs);
  {
    auto canvasScheme = ThemeRegistry::get(editorOptions.uiThemeIndex).makeCanvas();
    canvasScheme.wireframe = editorOptions.wireframe;
    canvasScheme.skeuomorphic = editorOptions.hardwareLook;
    canvasScheme.knobStyle = editorOptions.hardwareKnobStyle;
    canvasScheme.flatKnobs = editorOptions.flatKnobs;
    ColorScheme::shown() = canvasScheme;
    mainLayout->setTheme(canvasScheme);
  }
  addAndMakeVisible(mainLayout.get());

  // Wire connection manager status updates to UI
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setStatusCallback(
      [this, s](const ConnectionManager::Status &status) {
        juce::Component::SafePointer<MainComponent> safeThis(this);
        juce::MessageManager::callAsync(
            [safeThis, s, status]() { if (safeThis) safeThis->onConnectionStatusChanged(s, status); });
      }); });

  forEachSynth([this](int s, ConnectionManager& cm) { cm.setVoiceCountCallback([this, s](const int voiceCounts[4]) {
    int total =
        voiceCounts[0] + voiceCounts[1] + voiceCounts[2] + voiceCounts[3];
    int c0 = voiceCounts[0], c1 = voiceCounts[1], c2 = voiceCounts[2], c3 = voiceCounts[3];
    DBG("[DSP] VoiceCount: " + juce::String(c0) + " " + juce::String(c1) + " "
        + juce::String(c2) + " " + juce::String(c3) + " total=" + juce::String(total));
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync(
        [safeThis, s, total, c0, c1, c2, c3]() {
          if (!safeThis) return;
          auto& state = safeThis->synthState[static_cast<size_t>(s)];
          const std::array<int, 4> counts { c0, c1, c2, c3 };
          if (counts != state.voiceCounts) {
            state.voiceCounts = counts;
            juce::Array<juce::var> perSlot;
            for (int c : counts)
              perSlot.add(c);
            auto* info = new juce::DynamicObject();
            info->setProperty("voices", perSlot);
            info->setProperty("synth", s);
            safeThis->mcpEventLog.record("voice_count", -1, juce::var(info));
          }
          if (s != safeThis->synthHub.activeSynth()) return;   // the bar shows the synth being edited
          safeThis->mainLayout->getStatusBar().setVoiceCount(total);
          safeThis->mainLayout->getHeaderBar().setSynthDspLoad(c0, c1, c2, c3);
        });
  }); });

  mainLayout->getPatchArea().setAnimated(editorOptions.animateTiling);
  mainLayout->setModuleIconBarVisible(editorOptions.moduleIconBar);
  mainLayout->getModuleIconBar().setSelectedCategory(editorOptions.moduleIconBarCategory);
  mainLayout->getModuleIconBar().onCategoryChanged = [this](const juce::String& category) {
    editorOptions.moduleIconBarCategory = category;
    editorOptions.save(appProperties.getUserSettings());
  };

  initModulePresetLibrary();

  // Every slot's canvas is wired the same way, once, against its own slot. The
  // shared surfaces below (inspector, header bar, browsers, status bar) stay
  // bound to activeSlot and follow focus.
  for (int s = 0; s < numSlots; ++s)
    wireSlotView(s);

  // Clicking a sub-window makes its slot the active one. switchToSlot focuses
  // the window in turn, so this comes straight back round; inSlotFocusChange
  // breaks the loop.
  mainLayout->getPatchArea().onSlotFocused = [this](int slot) {
    // Restoring opens slots one by one and each one takes focus as it appears,
    // which would run a full slot switch per slot; restoreMdiLayout does one at
    // the end for the slot that should actually end up focused.
    if (inSlotFocusChange || restoringMdiLayout) return;
    switchToSlot(slot);
  };
  // Maximise button: same thing as F11, on the slot whose button was pressed.
  mainLayout->getPatchArea().onSlotMaximiseRequested = [this](int slot) {
    auto& area = mainLayout->getPatchArea();
    // Focus mode always blows up whichever slot has focus, so maximising a
    // window that does not have it has to take it first.
    if (!area.isFocusMode() && area.getFocusedSlot() != slot)
      area.focusSlot(slot);
    toggleFocusMode();
  };
  // A slot whose window the user closed keeps its patch; if it was the active
  // one, hand the shared surfaces to whatever is still on screen.
  mainLayout->getPatchArea().onSlotClosed = [this](int slot) {
    if (syncingSlotWindows) return;
    if (slot != activeSlot) return;
    const int next = mainLayout->getPatchArea().getFocusedSlot();
    if (next >= 0 && next != activeSlot)
      switchToSlot(next);
  };
  // Open/closed, tile mode and focus mode all show as tick marks in the View
  // menu, and the native macOS menu bar keeps a stale tick unless it is rebuilt.
  // Which slots are open is also persisted from here; restoreMdiLayout() below
  // is what actually opens them, so nothing opens a slot before then.
  mainLayout->getPatchArea().onLayoutChanged = [this]() {
    menuItemsChanged();
    saveMdiLayout();
    // The ABCD button greys out when the layout is already the canonical one,
    // and this is the only place that knows the layout moved.
    mainLayout->getModuleIconBar().setRetileEnabled(
        mainLayout->getPatchArea().canResetTileOrder());
  };


  // The main window's inspector follows whichever slot is active, so it binds to
  // "the active slot" rather than to a fixed one the way a slot window does.
  wirePresetCallbacks(mainLayout->getInspector(), -1);

  // Wire inspector name changes (undoable)
  mainLayout->getInspector().onNameChanged =
      [this](int section, Module* module, const juce::String& oldName, const juce::String& newName) {
    if (!module || !currentPatch() || !undoContext()) return;
    undoManager().beginNewTransaction("Rename Module");
    undoManager().perform(new RenameModuleAction(
        *undoContext(), section, module->getContainerIndex(), oldName, newName));
  };

  // Parameters edited in the inspector's own list. Same two-step shape as the
  // canvas and the knob floater: every move goes on the wire, and the gesture
  // is recorded once so it undoes in one step. The list is repainted, never
  // rebuilt, or a live drag would lose the row it is holding.
  mainLayout->getInspector().onParameterChanged =
      [this](int section, Module* module, int paramIndex, int value) {
    if (!module) return;
    synthHub.sendParameterFromUser(activeSlot, section, module->getContainerIndex(),
                                            paramIndex, value);
    canvasFor(activeSlot).repaintCanvas();
    if (knobFloaterWindow && knobFloaterWindow->isVisible())
      knobFloaterWindow->refresh();
  };
  mainLayout->getInspector().onParameterEditComplete =
      [this](int section, Module* module, int paramIndex, int oldValue, int newValue) {
    if (!module || !undoContext()) return;
    undoManager().beginNewTransaction("Parameter Change");
    undoManager().perform(new ParameterChangeAction(
        *undoContext(), section, module->getContainerIndex(), paramIndex, oldValue, newValue));
  };

  // Wire inspector morph group remove
  mainLayout->getInspector().onMorphGroupChanged = [this](int section, Module* module,
                                                           int paramIndex, int morphGroup) {
    if (!currentPatch() || !module || !undoContext()) return;
    int moduleId = module->getContainerIndex();
    int oldGroup = -1, oldRange = 0;
    for (auto& ma : currentPatch()->morphAssignments)
        if (ma.section == section && ma.module == moduleId && ma.param == paramIndex)
        { oldGroup = ma.morph; oldRange = ma.range; break; }
    undoManager().beginNewTransaction("Morph Assign");
    undoManager().perform(new MorphAssignAction(*undoContext(), section, moduleId, paramIndex, morphGroup, oldGroup, oldRange));
  };

  // Wire inspector morph range change
  mainLayout->getInspector().onMorphRangeChanged = [this](int section, Module* module,
                                                           int paramIndex, int span, int dir) {
    if (!module || !currentPatch() || !undoContext()) return;
    int moduleId = module->getContainerIndex();
    int newRange = (dir == 0) ? span : -span;
    int oldRange = 0;
    for (auto& ma : currentPatch()->morphAssignments)
        if (ma.section == section && ma.module == moduleId && ma.param == paramIndex)
        { oldRange = ma.range; break; }
    undoManager().beginNewTransaction("Morph Range");
    undoManager().perform(new MorphRangeChangeAction(*undoContext(), section, moduleId, paramIndex, oldRange, newRange));
  };

  // Wire knob/CC removal from inspector X buttons
  mainLayout->getInspector().onKnobRemoved = [this](int section, int moduleId, int paramId, int /*knobIndex*/) {
    if (!currentPatch() || !undoContext()) return;
    int prevKnob = -1;
    for (int k = 0; k < 23; ++k)
    {
        auto& ka = currentPatch()->knobAssignments[static_cast<size_t>(k)];
        if (ka.assigned && ka.section == section && ka.module == moduleId && ka.param == paramId)
        { prevKnob = k; break; }
    }
    if (prevKnob < 0) return;
    undoManager().beginNewTransaction("Knob Deassign");
    undoManager().perform(new KnobAssignAction(*undoContext(), section, moduleId, paramId, -1, prevKnob));
  };

  mainLayout->getInspector().onMidiCtrlRemoved = [this](int section, int moduleId, int paramId, int /*midiCC*/) {
    if (!currentPatch() || !undoContext()) return;
    int prevCtrl = -1;
    for (auto& ca : currentPatch()->ctrlAssignments)
        if (ca.section == section && ca.module == moduleId && ca.param == paramId)
        { prevCtrl = ca.control; break; }
    if (prevCtrl < 0) return;
    undoManager().beginNewTransaction("MIDI CC Deassign");
    undoManager().perform(new MidiCtrlAssignAction(*undoContext(), section, moduleId, paramId, -1, prevCtrl));
  };

  // Wire patch list updates to patch browser panel
  // The synth answers a bank load with the location it loaded, whether the load
  // came from here or from the front panel. Arrives on the MIDI thread.
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setBankLocationCallback([this, s](int localSlot) {
    const int slot = SynthSlot::global(s, localSlot);
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis, slot]() {
      if (!safeThis) return;
      if (slot == safeThis->activeSlot)
        safeThis->updateStoreLocationDisplay();
    });
  }); });

  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchListCallback([this, s](const std::vector<std::string>& names) {
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis, s, names]() {
      if (!safeThis) return;
      // The browser lists the bank of the synth being edited.
      if (s == safeThis->synthHub.activeSynth()) {
        safeThis->mainLayout->getPatchBrowser().setBankCount(safeThis->synthHub.active().bankCount());
        safeThis->mainLayout->getPatchBrowser().setPatchList(names);
        safeThis->mainLayout->getPatchBrowser().setLoadingState(false);
      }
      // The list is usually the last thing to arrive, so this is where slots
      // filled at connection time finally learn where their patch lives.
      for (int l = 0; l < kSlotsPerSynth; ++l)
        safeThis->inferSlotBankLocation(SynthSlot::global(s, l));
    });
  }); });

  // An upload the synth did not take leaves it holding whatever it had: the
  // editor's patch is LOCAL from then on, and its edits must not be sent to a
  // slot that has another patch, so its synchronizer goes as after a Local load.
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setUploadFailedCallback([this, s](int localSlot, const juce::String& reason) {
    const int slot = SynthSlot::global(s, localSlot);
    if (localSlot < 0 || localSlot >= kSlotsPerSynth)
      return;
    // Failed because another upload took its place: the callback is that one's by now.
    if (!synthHub.synth(s).isUploadingPatch())
      synthHub.synth(s).setUploadCompleteCallback(nullptr);
    slotSynchronizers[slot].reset();
    setSlotLocal(slot, true);
    const juce::String slotName = SynthSlot::label(slot);
    mainLayout->getStatusBar().showMessage(
        "Upload to slot " + slotName + " failed (" + reason
            + "): the synth does not have this patch, the slot is LOCAL", 0);
    auto* info = new juce::DynamicObject();
    info->setProperty("reason", reason);
    mcpEventLog.record("upload_failed", slot, juce::var(info));
  }); });

  forEachSynth([this](int s, ConnectionManager& cm) { cm.setSynthSettingsCallback([this, s](const SynthSettings& settings) {
    auto& st = synthState[static_cast<size_t>(s)];
    st.settings = settings;
    st.settingsKnown = true;
    nameAg1tek(s);
    // A name this editor gave: kept when the synth says it back; when it does not, it was ignored
    // (sent under a patch id the synth no longer had, as a project opened), and is sent again, the
    // same name, a few times. It used to stay "Modular" (Javier, 2026-11-03).
    if (st.pendingAutoName.isNotEmpty()) {
      if (juce::String(settings.name).trim() == st.pendingAutoName) {
        st.pendingAutoName.clear();
      } else if (st.autoNameAttempts < kAutoNameAttempts) {
        st.autoNameTried = false;
        std::cout << "[LINK] Port " << (s + 1) << " did not take the name \"" << st.pendingAutoName
                  << "\": trying again" << std::endl;
      } else {
        st.pendingAutoName.clear();
      }
    }
    // A new G1-Emu instance starts as a copy of the standalone, name included: two synths called
    // the same cannot be told apart, so the emulator this editor connected by itself gets a name
    // of its own. Never a real G1, nor a port set by hand.
    if (giveDuplicateEmulatorAName(s))
      return;   // the new name is shown already; the rest below would put the old one back
    setSynthDisplayName(s, st.settings.name.empty() ? juce::String("Modular")
                                                     : juce::String(st.settings.name));
    if (s != synthHub.activeSynth())
      return;
    if (!st.settings.name.empty())
      mainLayout->getHeaderBar().setSynthName(juce::String(st.settings.name));
    if (synthSettingsDialog != nullptr)
      synthSettingsDialog->setSettings(st.settings);
    if (pendingSynthSettingsDialogOpen)
    {
      pendingSynthSettingsDialogOpen = false;
      openSynthSettingsDialog();
    }
  }); });

  // Wire patch browser callbacks
  // The two "hide" switches of the browsers are kept between sessions
  if (auto* st = appProperties.getUserSettings()) {
    mainLayout->getPatchBrowser().setHideEmpty(st->getBoolValue("browserHideEmpty", false));
    mainLayout->getDiskPresetBrowser().setHidePch2(st->getBoolValue("browserHidePch2", false));
  }
  mainLayout->getPatchBrowser().onHideEmptyChanged = [this](bool hide) {
    if (auto* st = appProperties.getUserSettings()) {
      st->setValue("browserHideEmpty", hide);
      st->saveIfNeeded();
    }
  };
  mainLayout->getDiskPresetBrowser().onHidePch2Changed = [this](bool hide) {
    if (auto* st = appProperties.getUserSettings()) {
      st->setValue("browserHidePch2", hide);
      st->saveIfNeeded();
    }
  };
  mainLayout->getPatchBrowser().onPatchDoubleClicked = [this](int section, int position) {
    loadBankPatchIntoSlot(section, position, activeSlot);
  };
  // The browser lists the bank of the synth being edited, so its slot menu (A..D) is that synth's.
  mainLayout->getPatchBrowser().onPatchLoadToSlot = [this](int section, int position, int slot) {
    loadBankPatchIntoSlot(section, position, SynthSlot::global(synthHub.activeSynth(), slot));
  };

  // Dragging a patch out of the Synth browser onto a slot loads it there
  // (issue #50). Two targets, and both end in the same call the right-click
  // "Load to Slot A..D" already used: the slot's sub-window, which is the
  // obvious gesture, and the slot bar's rows, which is the one that still works
  // when that slot's window is closed.
  // The Disk browser's patches drop the same way, and land in the same places.
  // No slot chooser on this path, unlike File > Open: the drop already named the
  // slot, and asking again would be asking twice.
  mainLayout->getSlotBar().loadProvider = [this](int synth) { return synthDspLoad(synth); };
  mainLayout->getSlotBar().onPatchDroppedOnSlot =
      [this](int section, int position, int slot) {
    loadBankPatchIntoSlot(section, position, slot);
  };
  mainLayout->getSlotBar().onPatchFileDroppedOnSlot =
      [this](const juce::File& file, int slot) {
    loadPatchFromFile(file, slot, /*localOnly=*/false);
  };
  for (int slot = 0; slot < numSlots; ++slot) {
    auto& view = mainLayout->getPatchArea().getView(slot);
    view.onPatchDropped = [this](int section, int position, int targetSlot) {
      loadBankPatchIntoSlot(section, position, targetSlot);
    };
    view.onPatchFileDropped = [this](const juce::File& file, int targetSlot) {
      loadPatchFromFile(file, targetSlot, /*localOnly=*/false);
    };
  }

  mainLayout->getPatchBrowser().onRefreshRequested = [this]() {
    mainLayout->getPatchBrowser().setLoadingState(true);
    synthHub.active().requestPatchList();
  };

  mainLayout->getPatchBrowser().onPatchDelete = [this](int section, int position) {
    const auto& patchList = synthHub.active().getPatchList();
    int index = section * 99 + position;
    juce::String patchName = (index < static_cast<int>(patchList.size()) && !patchList[index].empty())
                              ? patchList[index] : "--";
    auto* dialog = new juce::AlertWindow("Delete Patch",
        "Delete \"" + patchName + "\" from location " +
        juce::String((section + 1) * 100 + position + 1) + "?",
        juce::MessageBoxIconType::WarningIcon);
    dialog->addButton("Delete", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<MainComponent> safeThis(this);
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [safeThis, section, position](int result) {
          if (safeThis != nullptr && result == 1)
              safeThis->synthHub.active().deletePatchInBank(section, position);
        }), true);
  };

  mainLayout->getPatchBrowser().onPatchCopy = [this](int section, int position) {
    juce::Component::SafePointer<MainComponent> safeThis(this);
    PatchLocationDialog::show(this, "Copy Patch", synthHub.active().getPatchList(), true,
                              SynthSlot::localOf(activeSlot),
      [safeThis, section, position](const PatchLocationDialog::Result& r) {
        if (safeThis != nullptr && r.confirmed)
          safeThis->synthHub.active().copyPatchInBank(section, position, r.section, r.position, r.slot);
      }, -1, -1, synthHub.active().bankCount());
  };

  mainLayout->getPatchBrowser().onPatchMove = [this](int section, int position) {
    juce::Component::SafePointer<MainComponent> safeThis(this);
    PatchLocationDialog::show(this, "Move Patch", synthHub.active().getPatchList(), true,
                              SynthSlot::localOf(activeSlot),
      [safeThis, section, position](const PatchLocationDialog::Result& r) {
        if (safeThis != nullptr && r.confirmed)
          safeThis->synthHub.active().movePatchInBank(section, position, r.section, r.position, r.slot);
      }, -1, -1, synthHub.active().bankCount());
  };

  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchDataCallback(
      [this, s](const std::vector<std::vector<uint8_t>> &sections, int localSlot) {
        DBG("Patch data received: " + juce::String(sections.size()) +
            " sections, parsing...");
        const int targetSlot = SynthSlot::global(s, localSlot);

        PatchParser parser(moduleDescs);
        auto patch = parser.parse(sections);

        juce::Component::SafePointer<MainComponent> safeThis(this);
        juce::MessageManager::callAsync([safeThis, s, p = std::move(patch), targetSlot]() mutable {
          if (!safeThis) return;
          if (targetSlot < 0 || targetSlot >= numSlots)
            return;

          // Store patch in the correct slot
          safeThis->slotSynchronizers[targetSlot].reset();

          // If replacing the active slot, clear UI refs BEFORE destroying old
          // patch. setPatch(nullptr), not clearModule(): clearModule keeps the
          // inspector's own Patch pointer and re-arms the assignments list with
          // it, so the list goes on holding the patch this function is about to
          // destroy. Only setPatch(nullptr) drops both. It is re-pointed at the
          // incoming patch further down.
          if (targetSlot == safeThis->activeSlot) {
            safeThis->mainLayout->getInspector().setPatch(nullptr);
            if (safeThis->knobFloaterWindow)
              safeThis->knobFloaterWindow->setPatch(nullptr);
            if (safeThis->patchNotesFloaterWindow)
              safeThis->patchNotesFloaterWindow->setPatch(nullptr);
          }
          // Whatever the outgoing patch had that was not written yet goes to the
          // library before it is destroyed.
          safeThis->flushExtras(targetSlot);

          // Comments and patch notes live in the editor and the .pch, never on
          // the wire, so a patch coming back from the synth arrives without
          // them. Carry them over when it is plainly the same patch being
          // re-read (same name): otherwise the synth loaded something else and
          // the old notes would belong to a patch that is no longer here. The
          // library below is what covers every other case, but this one is more
          // current than anything on disk, so it goes first.
          if (safeThis->slotPatches[targetSlot] != nullptr && p != nullptr
              && safeThis->slotPatches[targetSlot]->getName() == p->getName()) {
            p->extrasId = safeThis->slotPatches[targetSlot]->extrasId;
            p->adoptComments(safeThis->slotPatches[targetSlot]->getComments());
            if (p->patchNotes.isEmpty())
              p->patchNotes = safeThis->slotPatches[targetSlot]->patchNotes;
          }

          // Another patch than the one that was here: Ctrl+S must not write it into that one's
          // file. The same one read again (the synth may list its cables in another order) keeps it.
          if (safeThis->slotPatchFiles[targetSlot] != juce::File()) {
            const auto lines = [&](const Patch& patch) {
              auto l = juce::StringArray::fromLines(safeThis->patchContent(patch));
              l.sort(false);
              return l;
            };
            const auto& old = safeThis->slotPatches[targetSlot];
            if (old == nullptr || p == nullptr || lines(*old) != lines(*p)) {
              safeThis->slotPatchFiles[targetSlot] = juce::File();
              safeThis->slotFileContent[targetSlot] = {};
            }
          }

          safeThis->slotPatches[targetSlot] = std::move(p);
          ++safeThis->slotPatchGeneration[targetSlot];
          if (safeThis->slotPatches[targetSlot]) {
            if (safeThis->synthHub.synth(s).isConnected()) {
              safeThis->slotSynchronizers[targetSlot] = std::make_unique<PatchSynchronizer>(
                  *safeThis->slotPatches[targetSlot], safeThis->synthHub.synth(s), SynthSlot::localOf(targetSlot));
            }

            safeThis->slotUndoManagers[targetSlot].clearUndoHistory();
            safeThis->rebuildUndoContext(targetSlot);
            safeThis->clearSnapshots(targetSlot);

            // The slot's own canvas always adopts the new patch object, on
            // screen or not: leaving a background canvas pointing at the Patch
            // that is about to be destroyed is the dangling-Module* crash from
            // 0.12.0 waiting to happen.
            safeThis->canvasFor(targetSlot).setPatch(
                safeThis->slotPatches[targetSlot].get(), &safeThis->moduleDescs, &safeThis->themeData);
            safeThis->mainLayout->getPatchArea().getView(targetSlot).setPatchTitle(
                safeThis->slotPatches[targetSlot]->getName());

            // If this is the currently viewed slot, update the shared surfaces
            if (targetSlot == safeThis->activeSlot) {
              safeThis->mainLayout->getHeaderBar().setPatch(safeThis->currentPatch().get());
              safeThis->mainLayout->getInspector().setPatch(safeThis->currentPatch().get());
              if (safeThis->knobFloaterWindow)
                safeThis->knobFloaterWindow->setPatch(safeThis->currentPatch().get());
              if (safeThis->patchNotesFloaterWindow)
                safeThis->patchNotesFloaterWindow->setPatch(safeThis->currentPatch().get());
              safeThis->updateDspLoadDisplay();
              safeThis->mainLayout->getStatusBar().setConnectionStatus(
                  "Connected - " + safeThis->currentPatch()->getName(), true);

              int ls = safeThis->synthHub.synth(s).getLastLoadedSection();
              int lp = safeThis->synthHub.synth(s).getLastLoadedPosition();
              if (ls >= 0 && lp >= 0)
                  safeThis->mainLayout->getPatchBrowser().setLoadedPatch(ls, lp);
              safeThis->updateStoreLocationDisplay();
            }

            // Update slot bar with patch name. This patch came from the synth,
            // so the slot is in sync — clear any stale LOCAL badge (issue #21).
            safeThis->mainLayout->getSlotBar().setSlotName(targetSlot, safeThis->slotPatches[targetSlot]->getName());
            safeThis->setSlotLocal(targetSlot, false);
            {
              auto* info = new juce::DynamicObject();
              info->setProperty("patchName", safeThis->slotPatches[targetSlot]->getName());
              safeThis->mcpEventLog.record("patch_received", targetSlot, juce::var(info));
            }

            // Then work out where it lives. This has to come after the LOCAL
            // badge is cleared: a slot still marked local is not looked up.
            safeThis->slotPatchFromSynth[targetSlot] = true;

            // The first patch is what makes a rename stick (it brings the patch id the settings
            // are sent under): an emulator still waiting for its own name gets it now.
            const auto& synthSt = safeThis->synthState[static_cast<size_t>(s)];
            if (synthSt.settingsKnown && !synthSt.autoNameTried)
              safeThis->giveDuplicateEmulatorAName(s);
            safeThis->inferSlotBankLocation(targetSlot);

            // And give it back its comments, notes, variations and Mutator
            // exclusions, which could not travel over the wire.
            safeThis->attachExtrasFromLibrary(targetSlot);
            safeThis->askHostVariations(targetSlot);

            // The sweep on the way in threw away assignments naming a module
            // this patch does not have. The synth is the one holding the patch,
            // so its panel still has those LEDs lit and nothing else will ever
            // reach them: the editor has just forgotten they existed. Told here,
            // knob by knob, while the model and the synth still agree on
            // everything else.
            safeThis->clearDroppedPanelAssignments(targetSlot);

            std::cout << "[SYNC] Patch loaded into slot " << SynthSlot::label(targetSlot)
                      << ": " << safeThis->slotPatches[targetSlot]->getName().toStdString() << std::endl;
          }

          if (safeThis->pendingBrowserLoadSlot == targetSlot)
            safeThis->pendingBrowserLoadSlot = -1;
        });
      }); });

  // Patch fetch progress in the status bar — some patches take a few seconds
  // to stream from the synth and the UI should show something is happening.
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchLoadProgressCallback([this, s](int done, int total) {
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis, s, done, total]() {
      if (!safeThis || s != safeThis->synthHub.activeSynth()) return;   // one progress bar: the synth being edited
      auto& statusBar = safeThis->mainLayout->getStatusBar();
      if (done >= total)
        statusBar.clearProgress();
      else
        statusBar.setProgress(total > 0 ? static_cast<double>(done) / total : 0.0,
                              "Loading patch " + juce::String(done) + "/" + juce::String(total));
    });
  }); });

  // A fetch that still misses sections after the automatic retries delivers a
  // patch without cables/parameters — editing or saving it would silently
  // corrupt the user's work, so warn loudly (issue #15).
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchLoadIncompleteCallback([this, s](int localSlot, int received, int total) {
    const int slot = SynthSlot::global(s, localSlot);
    {
      auto* info = new juce::DynamicObject();
      info->setProperty("sectionsReceived", received);
      info->setProperty("sectionsExpected", total);
      mcpEventLog.record("patch_incomplete", slot, juce::var(info));
    }
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis, slot, received, total]() {
      if (!safeThis) return;
      safeThis->mainLayout->getStatusBar().clearProgress();
      juce::AlertWindow::showMessageBoxAsync(
          juce::MessageBoxIconType::WarningIcon, "Incomplete Patch Load",
          "Slot " + SynthSlot::label(slot) + " received only "
          + juce::String(received) + " of " + juce::String(total)
          + " patch sections from the synth (it may be too busy).\n\n"
          "Cables or parameters may be missing. Reload the patch from the synth "
          "before editing or saving it.");
    });
  }); });

  // Wire morph knob assignments from header bar (same logic as canvas params)
  mainLayout->getHeaderBar().setKnobAssignCallback(
      [this](int section, int moduleId, int paramId, int knobIndex) {
        if (!currentPatch() || !undoContext()) return;
        int prevKnob = -1;
        for (int k = 0; k < 23; ++k)
        {
            auto& ka = currentPatch()->knobAssignments[static_cast<size_t>(k)];
            if (ka.assigned && ka.section == section && ka.module == moduleId && ka.param == paramId)
            { prevKnob = k; break; }
        }
        if (knobIndex == prevKnob) return;
        undoManager().beginNewTransaction("Knob Assign");
        undoManager().perform(new KnobAssignAction(*undoContext(), section, moduleId, paramId, knobIndex, prevKnob));
      });
  mainLayout->getHeaderBar().setMidiCtrlAssignCallback(
      [this](int section, int moduleId, int paramId, int midiCC) {
        if (currentPatch() && undoContext())
          assignMidiController(undoManager(), *undoContext(), section, moduleId, paramId, midiCC);
      });

  // Wire morph keyboard assignment (velocity/note) from header bar
  mainLayout->getHeaderBar().setKeyboardAssignCallback(
      [this](int morphIndex, int keyboard) {
        if (!currentPatch()) return;
        currentPatch()->morphKeyboard[static_cast<size_t>(morphIndex)] = keyboard;
        if (synthHub.isConnectedSlot(activeSlot) && !slotIsLocal[activeSlot]) {
          // Must address activeSlot, not the hardware-focused slot — every
          // sibling callback here was already updated to do this; this one
          // was missed (found in code review).
          MorphKeyboardAssignmentMessage msg(
              synthHub.getPatchId(activeSlot), morphIndex, keyboard);
          auto sysex = msg.toSysEx(SynthHub::local(activeSlot));
          synthHub.sendAckedSysEx(activeSlot, sysex);
        }
      });

  // Wire morph knob changes from header bar to synth
  // Morphs use section=2 (morph section), module=1 (morph module),
  // parameter=0-3
  mainLayout->getHeaderBar().setMorphChangeCallback(
      [this](int morphIndex, int value) {
        synthHub.sendParameterFromUser(activeSlot, 2, 1, morphIndex, value);
        // A knob assigned to this morph group has a cell in the floater showing
        // the value it drives, so dragging the dial has to move it there too
        // (issue #64). The header bar has already written the patch.
        refreshKnobFloater();
      });

  // Wire the front-panel Voices arrows to the synth. The G1 keeps the voice
  // count in the patch header, so — exactly like the Ctrl+P Patch Settings
  // dialog — the change only reaches the synth by re-uploading the patch.
  // Without this the arrows updated the on-screen number but sent nothing
  // (issue #25). PatchHeaderBar has already applied the new value to the
  // header before invoking this callback.
  //
  // Each voice increment re-uploads the whole patch, so pressing the arrows
  // rapidly used to fire overlapping uploads: a second uploadPatch() clobbered
  // the first's in-flight section/ACK state, the SysEx sections interleaved,
  // and the synth's slot ended up corrupt (name="Error", 0 modules) with a
  // "sc=0x7e code=6" warning (issue #28). Coalesce instead: debounce the arrow
  // presses and never start an upload while one is still in flight — the same
  // generation-guard pattern rebuildUndoContext() uses for its sync upload.
  mainLayout->getHeaderBar().setVoiceChangeCallback(
      [this, voiceUploadGen = std::make_shared<int>(0)](int voices) {
        if (!currentPatch()) return;
        mainLayout->getStatusBar().showMessage("Voices: " + juce::String(voices), 2000);
        // This slot's, and not the one with focus on the synth: a slot is not always followed there.
        const int slot = activeSlot;
        if (!synthHub.isConnectedSlot(slot) || slotIsLocal[slot]) return;

        const int gen = ++(*voiceUploadGen);
        auto capturedGen = voiceUploadGen;
        juce::Component::SafePointer<MainComponent> safeThis(this);

        // Self-rescheduling: waits out both the user's rapid presses and any
        // upload still in flight, then sends exactly one upload for the final
        // voice count. `attempt` holds itself so it can re-arm the timer; the
        // cycle is released as soon as a terminal branch runs (upload sent, or
        // superseded/disconnected — no further timer scheduled).
        auto attempt = std::make_shared<std::function<void()>>();
        *attempt = [safeThis, capturedGen, gen, slot, attempt]() {
          if (!safeThis || *capturedGen != gen) return;  // superseded by a newer press
          if (!safeThis->synthHub.isConnectedSlot(slot) || !safeThis->slotPatches[slot] || safeThis->slotIsLocal[slot]) return;
          if (safeThis->synthHub.isUploadingPatch(slot)) {
            // An upload (this slot's or another's) is mid-flight — try again shortly.
            juce::Timer::callAfterDelay(80, *attempt);
            return;
          }
          safeThis->synthHub.uploadPatch(slot, *safeThis->slotPatches[slot]);
        };
        juce::Timer::callAfterDelay(200, *attempt);
      });

  // Wire patch name changes to send to synth
  mainLayout->getHeaderBar().setNameChangeCallback(
      [this](const juce::String& newName) {
        if (!currentPatch() || !undoContext()) return;
        juce::String oldName = currentPatch()->getName();
        if (oldName == newName) return;
        undoManager().beginNewTransaction("Rename Patch");
        undoManager().perform(new RenamePatchAction(*undoContext(), oldName, newName));
        mainLayout->getSlotBar().setSlotName(activeSlot, newName);
        mainLayout->getPatchArea().getView(activeSlot).setPatchTitle(newName);
      });

  // Wire the header's store button (one click, no dialog)
  mainLayout->getHeaderBar().setQuickSaveCallback([this]() { quickStoreToBank(); });

  // Wire cable visibility toggles to repaint the canvas
  mainLayout->getHeaderBar().setCableVisibilityCallback(
      [this]() { activeCanvas().repaintCanvas(); });

  // Wire real-time light/meter data from synth. Delivered straight through:
  // incoming SysEx is already bounced to the message thread before the
  // protocol ever sees it (MidiDeviceManager::handleIncomingMidiMessage), so
  // the extra callAsync only bought a copy of two 128-int arrays and a frame
  // of latency, on the one callback the synth sends many times a second.
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setLightMeterCallback(
      [this, s](const int lights[128], const int meters[128]) {
          JUCE_ASSERT_MESSAGE_THREAD
          // The synth streams lights/meters for the slot it has focused,
          // which the editor keeps in sync with activeSlot, so they belong
          // to that slot's canvas, whichever one the user is looking at.
          // A synth that is not the one being edited streams for its own focused slot.
          const int lightSlot = (s == synthHub.activeSynth()) ? activeSlot
                                                              : SynthSlot::global(s, synthHub.synth(s).getCurrentSlot());
          canvasFor(lightSlot).setLightMeterData(lights, meters);
          // Kept for the MCP bridge's read_lights. The callback only fires when
          // a value changed, so the time is of the last change, not the last frame.
          auto& frame = synthState[static_cast<size_t>(s)].lastLightFrame;
          std::copy(lights, lights + 128, frame.lights.begin());
          std::copy(meters, meters + 128, frame.meters.begin());
          frame.slot = lightSlot;
          frame.timeMs = juce::Time::currentTimeMillis();
      }); });

  // Wire shake cables button
  mainLayout->getHeaderBar().setShakeCablesCallback(
      [this]() { activeCanvas().shakeCables(); });

  // Wire snapshot buttons
  mainLayout->getHeaderBar().setSnapshotClickCallback(
      [this](int index, bool isShift) { handleSnapshotClick(index, isShift); });
  mainLayout->getHeaderBar().setSnapshotInterpolateCallback(
      [this](int fromIdx, int toIdx, float secs) { interpolateSnapshots(fromIdx, toIdx, secs); });
  mainLayout->getHeaderBar().setSnapshotCopyCallback(
      [this](int fromIdx, int toIdx) { copySnapshot(fromIdx, toIdx); });
  mainLayout->getHeaderBar().setSnapshotInitCallback(
      [this](int index) { initSnapshot(index); });
  mainLayout->getHeaderBar().setMutatorButtonCallback(
      [this]() { toggleMutatorWindow(); });
  mainLayout->getHeaderBar().setSupportCallback(
      [this](const juce::String& url) { openURL(url); });
  mainLayout->getModuleIconBar().onRetile =
      [this]() { mainLayout->getPatchArea().resetTileOrder(); };

  // Wire the Morph A/B fader
  mainLayout->getHeaderBar().setMorphFaderCallback(
      [this](float pos) { applyMorphPosition(pos); });
  mainLayout->getHeaderBar().setMorphSetEndpointCallback(
      [this](bool isB, int snapIndex) { setMorphEndpoint(isB, snapIndex); });
  mainLayout->getHeaderBar().setMorphAssignKnobCallback(
      [this](int knobIndex) { assignMorphKnob(knobIndex); });
  mainLayout->getHeaderBar().setMorphLearnCallback(
      [this]() { armMorphKnobLearn(); });
  mainLayout->getHeaderBar().setMorphClearKnobCallback(
      [this]() { clearMorphKnobAssignment(); });
  mainLayout->getInspector().onMorphFaderKnobRemove =
      [this]() { clearMorphKnobAssignment(); };

  // Wire parameter changes from synth to editor (user turns knob on hardware)
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setParameterChangeCallback([this, s](int section, int moduleId,
                                                      int parameterId,
                                                      int value) {
    // The knob is on the synth's own focused slot: the editor's active slot when this
    // is the synth being edited, as before, or that synth's focused slot otherwise.
    const int hwSlot = (s == synthHub.activeSynth()) ? activeSlot
                                                     : SynthSlot::global(s, synthHub.synth(s).getCurrentSlot());
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis, s, hwSlot, section, moduleId, parameterId,
                                     value]() {
      if (!safeThis) return;
      auto* hwPatch = safeThis->slotPatches[hwSlot].get();
      {
        // A value the synth reported on its own: a front-panel knob, a morph
        // dial or a MIDI controller. Section 2 module 1 is the morph groups.
        auto* info = new juce::DynamicObject();
        info->setProperty("section", section);
        info->setProperty("containerIndex", moduleId);
        info->setProperty("parameterId", parameterId);
        info->setProperty("value", value);
        safeThis->mcpEventLog.record("synth_parameter", hwSlot, juce::var(info));
      }
      if (hwPatch == nullptr)
        return;
      const bool onActiveSynth = (s == safeThis->synthHub.activeSynth());

      // Morph A/B fader: Learn a physical panel knob as the drive source.
      // Panel-knob turns arrive here as (section, module, parameter, value).
      if (onActiveSynth && safeThis->morphLearnArmed) {
        safeThis->ab().morphFader.section = section;
        safeThis->ab().morphFader.module = moduleId;
        safeThis->ab().morphFader.param = parameterId;
        safeThis->ab().morphFader.min = 0;
        safeThis->ab().morphFader.max = 127;
        if (auto* mod = hwPatch->getContainer(section).getModuleByIndex(moduleId))
          if (auto* p = mod->getParameter(parameterId))
            if (auto* pd = p->getDescriptor()) {
              safeThis->ab().morphFader.min = pd->minValue;
              safeThis->ab().morphFader.max = pd->maxValue;
            }
        safeThis->morphLearnArmed = false;
        safeThis->refreshMorphUi();
        safeThis->mainLayout->getStatusBar().showMessage(
            "Morph fader assigned to panel knob (sec " + juce::String(section)
            + " mod " + juce::String(moduleId) + " par " + juce::String(parameterId) + ")", 3000);
        return;
      }
      // Learned knob drives the morph position.
      if (onActiveSynth && parameterId == safeThis->ab().morphFader.param && moduleId == safeThis->ab().morphFader.module
          && section == safeThis->ab().morphFader.section) {
        int span = juce::jmax(1, safeThis->ab().morphFader.max - safeThis->ab().morphFader.min);
        float t = juce::jlimit(0.0f, 1.0f,
                               static_cast<float>(value - safeThis->ab().morphFader.min) / span);
        safeThis->mainLayout->getHeaderBar().setMorphFaderPos(t);
        safeThis->applyMorphPosition(t);
        return;
      }

      // Morph section (section=2, module=1, parameter=0-3)
      if (section == 2 && moduleId == 1 && parameterId >= 0 &&
          parameterId < 4) {
        hwPatch->morphValues[static_cast<size_t>(parameterId)] = value;
        if (hwSlot == safeThis->activeSlot)
          safeThis->mainLayout->getHeaderBar().repaint();
        if (safeThis->knobFloaterWindow && safeThis->knobFloaterWindow->isVisible())
          safeThis->knobFloaterWindow->refresh();
        return;
      }

      // Skip if the user is currently dragging this exact parameter (avoid
      // fighting the user)
      if (safeThis->canvasFor(hwSlot).isDragging(section, moduleId, parameterId))
        return;

      auto &container = hwPatch->getContainer(section);
      auto *module = container.getModuleByIndex(moduleId);
      if (module == nullptr)
        return;

      auto *param = module->getParameter(parameterId);
      if (param == nullptr)
        return;

      // Only update + repaint if value actually changed (prevents unnecessary
      // repaints)
      if (param->getValue() != value) {
        param->setValue(value);
        safeThis->canvasFor(hwSlot).repaintCanvas();
        if (safeThis->knobFloaterWindow && safeThis->knobFloaterWindow->isVisible())
          safeThis->knobFloaterWindow->refresh();
      }
    });
  }); });

  // G1-Mods: what is said when a patch with one of their modules is not sent to a synth whose OS
  // lacks them (it did not say 3.09 on connecting).
  forEachSynth([this](int s, ConnectionManager& cm) {
    cm.setRefusedCallback([this, s](int, const juce::StringArray& modules) {
      // A named SafePointer, as everywhere else in this file: MSVC reads `this` in an init-capture
      // of a lambda inside a lambda as the outer lambda, and the Windows build refused it.
      juce::Component::SafePointer<MainComponent> safeThis(this);
      juce::MessageManager::callAsync([safeThis, s, modules] {
        if (safeThis)
          safeThis->mainLayout->getStatusBar().showMessage(
              "Not sent: synth " + juce::String(s + 1) + "'s OS has no G1-Mods modules, and this patch uses "
              + modules.joinIntoString(", "), 8000);
      });
    });
  });
  refreshModsForActiveSynth();

  forEachSynth([this](int s, ConnectionManager& cm) { cm.setSynthErrorCallback([this, s](int errorCode) {
    const juce::String description(synthErrorName(errorCode));

    {
      auto* info = new juce::DynamicObject();
      info->setProperty("code", errorCode);
      info->setProperty("description", description);
      info->setProperty("synth", s);
      mcpEventLog.record("synth_error", -1, juce::var(info));
    }
    mainLayout->getStatusBar().showMessage(
        "ERROR: " + (kMaxSynths > 1 ? "Synth " + juce::String(s + 1) + ": " : juce::String()) + "Synth error code " + juce::String(errorCode)
        + " (" + description + "): details in Help > Open Log Folder", 8000);
  }); });

  // Wire toolbar buttons

  // The status bar's inspector and browser buttons go through the same path as Ctrl+I / Ctrl+Shift+I so
  // the status bar reports the change either way.
  mainLayout->onPanelToggleRequested = [this](bool left) {
    if (left) toggleLeftPanel(); else toggleRightPanel();
  };
  mainLayout->getStatusBar().onMidiClicked     = [this] { showMidiSettingsDialog(); };
  mainLayout->getStatusBar().onSettingsClicked = [this] { showEditorOptionsDialog(); };
  mainLayout->getDiskPresetBrowser().setLibraryRoot(editorOptions.presetLibraryRoot);
  mainLayout->getDiskPresetBrowser().onPatchChosen = [this](const juce::File& file) {
    openPatchFileWithChooser(file);
  };
  mainLayout->getDiskPresetBrowser().onSnippetChosen = [this](const juce::File& file) {
    importSnippetFromFile(activeSlot, file);
  };
  mainLayout->getDiskPresetBrowser().onSetChosen = [this](const juce::File& file) {
    loadSlotSet(file);
  };
  // Wire bug report button on header bar
  mainLayout->getHeaderBar().setReportBugCallback([this]() {
    openURL("https://github.com/animatek/Animatek-NME/issues");
  });

  // Wire slot tab changes (user clicks tab)
  mainLayout->onSlotChanged = [this](int slot) {
    switchToSlot(slot);
  };

  // A double-click on a synth's name renames it.
  mainLayout->onSynthRenameRequested = [this](int synth) { renameSynth(synth); };
  mainLayout->onSynthMenuRequested = [this](int synth) { showSynthMenu(synth); };

  // A click on a synth's name: edit that synth, on the slot it has focused (or A).
  mainLayout->onSynthSelected = [this](int synth) {
    if (synth == synthHub.activeSynth())
      return;
    auto& cm = synthHub.synth(synth);
    switchToSlot(SynthSlot::global(synth, cm.isConnected() ? cm.getCurrentSlot() : 0));
  };

  // Right-click a slot row: show or hide that slot's sub-window in the work area
  mainLayout->onSlotViewToggled = [this](int slot) {
    toggleSlotOpen(slot);
  };

  // Wire slot enable state (fixed LEDs on hardware; several can be on at once)
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setSlotsEnabledCallback([this, s](const std::array<bool, 4>& enabled) {
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis, s, enabled]() {
      if (!safeThis) return;
      safeThis->mainLayout->getSlotBar().setSlotsEnabled(s, enabled);
      safeThis->synthState[static_cast<size_t>(s)].lastEnabled = enabled;
      safeThis->synthState[static_cast<size_t>(s)].enableStateKnown = true;
      {
        juce::Array<juce::var> mask;
        for (bool on : enabled)
          mask.add(on);
        auto* info = new juce::DynamicObject();
        info->setProperty("enabled", mask);
        info->setProperty("synth", s);
        safeThis->mcpEventLog.record("slots_enabled", -1, juce::var(info));
      }
      // Only the first mask of a connection touches the sub-windows.
      safeThis->scheduleSlotWindowReconcile(s);
    });
  }); });

  // Clicking a slot's LED toggles its enable state on the synth (like holding
  // the slot button on the hardware). The LED updates when the synth confirms.
  mainLayout->getSlotBar().onSlotEnableToggled = [this](int slot) {
    if (synthHub.isConnectedSlot(slot))
      synthHub.setSlotEnabled(slot, !synthHub.isSlotEnabled(slot));
  };

  // Wire synth slot changes (user presses slot button on hardware)
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setSlotChangedCallback([this, s](int localSlot) {
    const int slot = SynthSlot::global(s, localSlot);
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::MessageManager::callAsync([safeThis, s, slot]() {
      if (!safeThis) return;
      if (safeThis->pendingBrowserLoadSlot >= 0 && slot != safeThis->pendingBrowserLoadSlot) {
        std::cout << "[SLOT] Ignoring stale slot change " << SynthSlot::label(slot)
                  << " during browser load to slot " << SynthSlot::label(safeThis->pendingBrowserLoadSlot) << std::endl;
        return;
      }
      safeThis->mcpEventLog.record("slot_focus", slot);
      // A slot button pressed on a synth that is not the one being edited does not
      // pull the editor over to it: the editor goes where the user clicks.
      if (s != safeThis->synthHub.activeSynth())
        return;
      safeThis->mainLayout->getSlotBar().setCurrentTab(slot);
      safeThis->switchToSlot(slot, /*notifySynth=*/false, /*bringOnScreen=*/false);
    });
  }); });

  setSize(1280, 800);

  // After setSize, so the work area has real bounds to lay sub-windows out in.
  restoreMdiLayout();

  // The extras library: comments, notes, variations and Mutator exclusions for
  // every patch this editor has seen, so a patch coming back from the synth can
  // be recognised and given them back.
  patchExtras.setFolder(appConfigFolder().getChildFile("extras"));
  struct ExtrasTimer : public juce::Timer {
    MainComponent& mc;
    explicit ExtrasTimer(MainComponent& m) : mc(m) {}
    void timerCallback() override { mc.flushAllExtras(); mc.followSharedLibrary(); }
  };
  extrasFlushTimer = std::make_unique<ExtrasTimer>(*this);
  extrasFlushTimer->startTimer(3000);

  struct SharedVariationsTimer : public juce::Timer {
    MainComponent& mc;
    explicit SharedVariationsTimer(MainComponent& m) : mc(m) {}
    void timerCallback() override { mc.shareVariations(); }
  };
  forEachSynth([this](int s, ConnectionManager& cm) {
    cm.setVariationsCallback([this, s](const VariationsLink::Message& m) { takeHostVariations(s, m); });
  });
  sharedVariationsTimer = std::make_unique<SharedVariationsTimer>(*this);
  sharedVariationsTimer->startTimer(250);

  if (juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_DIR", {}).isEmpty()) {
    startedAt = juce::Time::getMillisecondCounter();
    NordLibrary::leaveEditorPath();
    struct HandedPatchTimer : public juce::Timer {
      MainComponent& mc;
      explicit HandedPatchTimer(MainComponent& m) : mc(m) {}
      void timerCallback() override { mc.takeHandedPatch(); }
    };
    handedPatchTimer = std::make_unique<HandedPatchTimer>(*this);
    handedPatchTimer->startTimer(500);
  }

  // Up to 0.21.0, OK in MIDI Setup saved every port whose emulator had gone as switched off by
  // hand (its device was no longer in the lists, which read as a change), and the editor never
  // gave those ports to an emulator again: after a few emulators came and went, all of them
  // looked taken. Once, such a port is handed back to the editor, as switched off by it.
  if (auto* st = appProperties.getUserSettings();
      st != nullptr && !st->getBoolValue("emulatorPortsRepaired", false)) {
    for (int synth = 0; synth < kMaxSynths; ++synth)
      if (DirectLink::isDeviceId(st->getValue(portKey("midiInputDevice", synth)))
          && !st->getBoolValue(portKey("midiEnabled", synth), synth == 0)
          && !st->getBoolValue(portKey("midiAutoOff", synth), false)) {
        st->setValue(portKey("midiAutoOff", synth), true);
        std::cout << "[LINK] Port " << (synth + 1) << " handed back to the emulators" << std::endl;
      }
    st->setValue("emulatorPortsRepaired", true);
    st->saveIfNeeded();
  }

  // A port is kept for a real synth only once a real synth is known to live there (midiRealSynth),
  // whatever the interface: until 0.25 any saved MIDI device that was plugged in kept its port, so an
  // interface with nothing behind it took a place from the emulators for good (Javier, 2026-11-03).
  // Once, the MIDI devices saved by then (set by hand, or a real synth that connected) count as known.
  if (auto* st = appProperties.getUserSettings();
      st != nullptr && !st->getBoolValue("realSynthPortsLearned", false)) {
    for (int synth = 0; synth < kMaxSynths; ++synth) {
      const auto id = st->getValue(portKey("midiInputDevice", synth));
      const auto name = st->getValue(portKey("midiInputName", synth));
      if (id.isNotEmpty() && !isEmulatorPort(id, name))
        st->setValue(portKey("midiRealSynth", synth), true);
    }
    st->setValue("realSynthPortsLearned", true);
    st->saveIfNeeded();
  }

  // G1-Emu found on its own (#83): every few seconds, look for emulator instances on their direct
  // link and give each free one a free port. The first look waits for the saved ports to be tried.
  struct EmulatorScanTimer : public juce::Timer {
    MainComponent& mc;
    explicit EmulatorScanTimer(MainComponent& m) : mc(m) {}
    void timerCallback() override { mc.scanForEmulators(); }
  };
  // Ctrl+T while a menu is open (or a dialog has the focus): those take the key press, so the keyboard
  // itself is watched, and only when no window handled the press a moment ago
  struct ThemeKeyTimer : public juce::Timer {
    MainComponent& mc;
    explicit ThemeKeyTimer(MainComponent& m) : mc(m) {}
    void timerCallback() override
    {
      const bool down = juce::Process::isForegroundProcess()
                     && juce::ModifierKeys::currentModifiers.isCommandDown()
                     && juce::KeyPress::isKeyCurrentlyDown('t');
      if (down && !mc.themeKeyWasDown
          && juce::Time::getMillisecondCounter() - mc.lastThemeKeyMs > 400)
        mc.cycleUiThemeFromKey();
      mc.themeKeyWasDown = down;
    }
  };
  themeKeyTimer = std::make_unique<ThemeKeyTimer>(*this);
  themeKeyTimer->startTimer(40);

  emulatorScanTimer = std::make_unique<EmulatorScanTimer>(*this);
  emulatorScanTimer->startTimer(3000);

  // Auto-connect after UI is set up (with delay to let ALSA enumerate devices)
  {
    juce::Component::SafePointer<MainComponent> safeThis(this);
    // NME_SNAPSHOT_OFFLINE=1: the picture-taking run opens no MIDI port, so the patch it was given
    // (NME_SNAPSHOT_PATCH) is what the pictures show, not what a connected synth has in its slot
    if (juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_OFFLINE", {}).isEmpty())
      juce::Timer::callAfterDelay(500, [safeThis]() { if (safeThis) safeThis->attemptAutoConnect(); });

    // Show beta warning dialog (after UI is ready)
    juce::Timer::callAfterDelay(800, [safeThis]() { if (safeThis) safeThis->showBetaWarning(); });

    // Reopen floater windows that were open last session
    juce::Timer::callAfterDelay(600, [safeThis]() { if (safeThis) safeThis->restoreFloaterWindows(); });

    // NME_SNAPSHOT_SIZE=<w>x<h>: the picture-taking run first gives the window that size (for screenshots)
    if (const auto snapSize = juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_SIZE", {}); snapSize.isNotEmpty())
      juce::Timer::callAfterDelay(800, [safeThis, snapSize]() {
        if (safeThis == nullptr) return;
        const int w = snapSize.upToFirstOccurrenceOf("x", false, false).getIntValue();
        const int h = snapSize.fromFirstOccurrenceOf("x", false, false).getIntValue();
        if (w > 200 && h > 200)
          safeThis->getTopLevelComponent()->setSize(w, h);
      });

    // NME_SNAPSHOT_MODS=shown|missing: the pictures of a synth with the G1-Mods OS, or without it
    if (juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_MODS", {}) == "shown") {
      moduleDescs.setModsShown(true);
      mainLayout->getModuleIconBar().setModuleDescriptions(&moduleDescs);
    }
    // NME_SNAPSHOT_PATCH=<file.pch>: the picture-taking run opens that patch (editor only) first, so the
    // inspector, the knobs and the floaters have something to show
    if (const auto snapPatch = juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_PATCH", {}); snapPatch.isNotEmpty())
      juce::Timer::callAfterDelay(1500, [safeThis, snapPatch]() {
        if (safeThis) safeThis->loadPatchFromFile(juce::File(snapPatch), safeThis->activeSlot, true);
      });

    // NME_SNAPSHOT_DIR=<folder>: save pictures of the editor and its floaters, then quit
    if (const auto snapDir = juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_DIR", {}); snapDir.isNotEmpty())
      juce::Timer::callAfterDelay(3500, [safeThis, snapDir]() {
        if (safeThis) safeThis->snapshotMenus(juce::File(snapDir), 0);
      });

    // Community themes (#91): the cached list now, the repository at most once a day.
    loadCommunityIndexCache();
    const auto dayMs = juce::int64(24) * 60 * 60 * 1000;
    if (editorOptions.checkCommunityThemes
        && juce::Time::currentTimeMillis() - editorOptions.communityThemesChecked > dayMs)
      juce::Timer::callAfterDelay(4000, [safeThis]() { if (safeThis) safeThis->checkCommunityThemes(false); });
    // New version notice (#97), on the same once-a-day footing.
    if (editorOptions.checkNewVersion
        && juce::Time::currentTimeMillis() - editorOptions.newVersionChecked > dayMs)
      juce::Timer::callAfterDelay(5000, [safeThis]() { if (safeThis) safeThis->checkNewVersion(); });
  }

#if NME_MCP_BRIDGE
  // The bridge script a client registers, written where Editor Options points: always the one
  // this editor ships (#99). Done before the server, which hands its path out in refusals.
  {
    const auto dir = BridgeScript::folder();
    if (!BridgeScript::install(dir.getChildFile("server.py"), BinaryData::server_py, BinaryData::server_pySize)
        || !BridgeScript::install(dir.getChildFile("pyproject.toml"), BinaryData::pyproject_toml,
                                  BinaryData::pyproject_tomlSize))
      std::cout << "[MCP] Could not write the bridge script to " << dir.getFullPathName() << std::endl;
  }
  mcpBridgeServer = std::make_unique<McpBridgeServer>(*this, getMcpBridgeCommand());
  if (editorOptions.mcpBridgeEnabled)
    mcpBridgeServer->start();
#endif

#if JUCE_MAC
  // Only the app owns the macOS menu bar. Inside a DAW the menus stay in the
  // editor's window: setting them here replaced the host's own menu bar (#95).
  if (juce::JUCEApplicationBase::isStandaloneApp())
    juce::MenuBarModel::setMacMainMenu(this);
#endif
}

MainComponent::~MainComponent() {
#if NME_MCP_BRIDGE
  // Stop accepting/handling MCP requests before anything else they could
  // touch (Patch/UndoManager/etc.) starts being torn down.
  mcpBridgeServer.reset();
#endif

  // Last chance to write out comments and variations: the timer that normally
  // does it is about to stop, and the patches are about to be destroyed.
  handedPatchTimer.reset();
  sharedVariationsTimer.reset();
  forEachSynth([](int, ConnectionManager& cm) { cm.setVariationsCallback(nullptr); });
  if (extrasFlushTimer)
    extrasFlushTimer->stopTimer();
  flushAllExtras();
  extrasFlushTimer.reset();

  // Stop interpolation timer before anything else
  if (interpolationTimer)
    interpolationTimer->stopTimer();
  interpolationTimer.reset();

  // Quitting with a dialog on screen must not leave its caption sitting on the
  // synth's display. Before the disconnect, obviously, and before the dialogs
  // are taken down further below: by then the port is shut and the name would
  // have nowhere to go.
  clearSynthCaption();

  // Disconnect MIDI and clear all async callbacks to prevent post-destruction
  // dispatches (fixes crash-on-close in plugin builds)
  synthHub.active().disconnect();
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setStatusCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setVoiceCountCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchDataCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setParameterChangeCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setSynthErrorCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setSlotChangedCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setSlotsEnabledCallback(nullptr); });
  slotSetLoadTimer.reset();
  synthHub.active().setUploadCompleteCallback(nullptr);
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setUploadFailedCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setLightMeterCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchListCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setBankLocationCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchLoadProgressCallback(nullptr); });
  forEachSynth([this](int s, ConnectionManager& cm) { cm.setPatchLoadIncompleteCallback(nullptr); });

  // Tear down UI before members are destroyed
#if JUCE_MAC
  if (juce::JUCEApplicationBase::isStandaloneApp())
    juce::MenuBarModel::setMacMainMenu(nullptr);
#endif
  // The slot chooser and the store-location dialog live on the desktop and are
  // owned by nobody, so quitting with one still open leaked it and printed an
  // assertion for it and for every child it held.
  SelfOwnedDialog::closeAllOpen();
  menuBar.reset();
  saveFloaterState();
  // Dragging a sub-window around inside Free mode does not fire onLayoutChanged
  // (only the first drag does, when it leaves Auto), so catch the final
  // arrangement here rather than saving on every mouse move.
  saveMdiLayout();
  knobFloaterWindow.reset();
  keyboardFloaterWindow.reset();
  mainLayout.reset();
  if (themesDialog != nullptr) themesDialog->dismiss();
  if (--appLookAndFeelUsers == 0)
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

void MainComponent::paint(juce::Graphics& g) {
  // Themed backdrop, notably behind the menu-bar strip: the menu bar draws its
  // background semi-transparently, so without this the bar washes out to a fixed
  // grey that never follows the theme.
  g.fillAll(AppTheme::palette().backgroundMain);
}

void MainComponent::resized() {
  auto area = getLocalBounds();

#if !JUCE_MAC
  menuBar->setBounds(area.removeFromTop(32));
#endif

  mainLayout->setBounds(area);
}

// The chord that shows or hides a slot's sub-window, for the View menu's slot items. The
// shifted digits X11 delivers are read in ui/ShortcutTable.cpp. macOS keeps Cmd+Shift+3 and Cmd+Shift+4 for its own screen capture and never
// passes them on, so two of the four slots could not be toggled there at all
// (issue #49). Option is used by nothing in this editor, so the Mac gets
// Cmd+Alt+<digit> instead. Windows and Linux keep Ctrl+Shift+<digit>, which
// works and which people already know.

bool MainComponent::keyPressed(const juce::KeyPress& key) {
  // Modules waiting on the pointer answer Enter and Escape from here as well as
  // from the canvas itself. Quick Add is a window of its own, so the keyboard
  // focus does not always come back to the canvas when it closes, and Enter is
  // the whole point of adding a module from the keyboard.
  if (key == juce::KeyPress::escapeKey && PatchCanvas::isDropPending()) {
    PatchCanvas::cancelPendingDrop();
    return true;
  }
  if (key == juce::KeyPress::returnKey && PatchCanvas::dropPendingAtPointer())
    return true;

  if (playComputerKey(key))
    return true;
  // In a plugin those keys are the host's, which has its own Caps Lock keyboard (#127)
  if (!juce::JUCEApplicationBase::isStandaloneApp() && CapsLock::silences(key))
    return false;

  // Escape leaves Zen or Performance mode (issue #118): a fixed key, not in the table.
  if (key == juce::KeyPress::escapeKey && viewMode != ViewMode::Normal) {
    leaveViewMode();
    return true;
  }

  // The keys themselves are in ui/ShortcutTable (#110); this runs the actions the main window
  // owns. The canvas has taken its own before the key gets here.
  using Shortcuts::Action;
  const auto action = Shortcuts::match(key, Shortcuts::Scope::Editor);
  const auto is = [action](Action a) { return action == a; };
  if (is(Action::EditorOptions)) { showEditorOptionsDialog(); return true; }
  if (is(Action::MidiSetup))     { showMidiSettingsDialog();  return true; }
  if (is(Action::PresetBrowser)) { togglePresetBrowser();     return true; }
  if (is(Action::CycleTheme))    { cycleUiThemeFromKey();     return true; }
  if (is(Action::Wireframe))     { toggleWireframe();         return true; }
  if (is(Action::HardwareLook)) {
    editorOptions.hardwareLook = !editorOptions.hardwareLook;
    // Re-apply the current theme so the canvas rebuilds with the new flag; persist.
    applyUiTheme(editorOptions.uiThemeIndex, true);
    if (mainLayout)
      mainLayout->getStatusBar().showMessage(
          editorOptions.hardwareLook ? "Hardware look: on" : "Hardware look: off", 2000);
    return true;
  }
  // The left panel and the right one (issue #38)
  if (is(Action::ToggleLeftPanel))  { toggleLeftPanel();  return true; }
  if (is(Action::ToggleRightPanel)) { toggleRightPanel(); return true; }
  if (is(Action::LockSlot))         { toggleSlotLock();   return true; }
  // Every cable at once (issue #116). A plain letter, so it only gets here when nothing
  // that takes text has the keyboard, the way S shakes the cables.
  if (is(Action::ToggleAllCables)) { mainLayout->getHeaderBar().toggleAllCables(); return true; }
  // Zen mode (editing, panels out of the way) and Performance mode (only the modules and
  // the header's macros), issue #118.
  if (is(Action::ZenMode))         { toggleViewMode(ViewMode::Zen);         return true; }
  if (is(Action::PerformanceMode)) { toggleViewMode(ViewMode::Performance); return true; }
  // The focused slot blown up to fill the work area and back, the way a tiling window
  // manager's monocle does.
  if (is(Action::FocusMode)) { toggleFocusMode(); return true; }
  // Show or hide a slot's sub-window: the digits are the active synth's slots.
  for (int i = 0; i < kSlotsPerSynth; ++i)
    if (static_cast<int>(action) == static_cast<int>(Action::ToggleSlotA) + i) {
      toggleSlotOpen(SynthSlot::global(synthHub.activeSynth(), i));
      return true;
    }
  // Which slot sits in which tile, the way Hyprland's swapwindow reorders a layout without
  // changing what is in it. Rotating every slot at once is on the View menu only.
  using Dir = SlotMdiArea::Direction;
  const std::pair<Action, Dir> moves[] = { { Action::MoveSlotLeft, Dir::Left }, { Action::MoveSlotRight, Dir::Right },
                                           { Action::MoveSlotUp, Dir::Up },     { Action::MoveSlotDown, Dir::Down } };
  for (const auto& [a, dir] : moves)
    if (is(a)) {
      mainLayout->getPatchArea().moveFocusedTile(dir);
      return true;
    }
  if (handleFloaterShortcut(key))
    return true;
  // The overlay readouts (F5, F7-F10) set an editor-wide mode and repaint every
  // live canvas themselves (phase 0), so this must stay a single call — one per
  // canvas would toggle the mode four times.
  return mainLayout != nullptr
      && PatchCanvas::handleOverlayKey(key, activeCanvas());
}

juce::StringArray MainComponent::getMenuBarNames() {
  // A dot on View while there are community themes the user has not seen (#91), like
  // VCV Rack's library. Menus are picked by index, so the changed name is harmless.
  const juce::String view = communityNewCount() > 0 ? "View" + AppLookAndFeel::newMarker() : "View";
  // And on About while a newer version is out that the user has not looked at (#97).
  const juce::String about = newVersionUnseen() ? "About" + AppLookAndFeel::newMarker() : "About";
  return {"File", "Edit", view, "Device", "Help", about};
}

#if JUCE_MAC
// The Mac menu bar is a real NSMenu, and JUCE only ever fills in an item's key
// equivalent from an ApplicationCommandManager: shortcutKeyDescription is a
// LookAndFeel affair that the native menu drops on the floor. So moving the
// hints into that field for issue #56 left the Mac menus with no shortcuts at
// all (issue #74). Write them into the item's own text there instead, in the
// symbols a Mac user reads, since our "Ctrl" is Cmd on that platform anyway.
static juce::String macShortcutSymbols(const juce::String& shortcut)
{
  auto sym = [](const char* utf8) { return juce::String::fromUTF8(utf8); };

  juce::String rest = shortcut;
  bool cmd = false, shift = false, alt = false;
  for (;;)
  {
    // Note the modifier names are stripped one at a time rather than split on
    // '+', which "Ctrl++" (zoom in) would tear into empty pieces.
    if (rest.startsWith("Ctrl+") || rest.startsWith("Cmd+"))       cmd   = true;
    else if (rest.startsWith("Shift+"))                            shift = true;
    else if (rest.startsWith("Alt+") || rest.startsWith("Option+")) alt  = true;
    else break;

    rest = rest.fromFirstOccurrenceOf("+", false, false);
  }

  juce::String key = rest;
  if      (key == "Left")  key = sym("\xe2\x86\x90");
  else if (key == "Right") key = sym("\xe2\x86\x92");
  else if (key == "Up")    key = sym("\xe2\x86\x91");
  else if (key == "Down")  key = sym("\xe2\x86\x93");

  // Control, Option, Shift, Command: the order the Mac itself prints them in.
  juce::String out;
  if (alt)   out << sym("\xe2\x8c\xa5");
  if (shift) out << sym("\xe2\x87\xa7");
  if (cmd)   out << sym("\xe2\x8c\x98");
  return out + key;
}
#endif

// Shortcut hints go in the Item's own shortcut field, which the popup
// LookAndFeel right-aligns in its lighter style. They used to ride inside the
// label after a "\t", which the in-window menus rendered as one ragged line
// and the macOS native menu bar printed literally, tab and all (issue #56).
static void addShortcutItem(juce::PopupMenu& menu, int id, const juce::String& text,
                            const juce::String& shortcut,
                            bool enabled = true, bool ticked = false)
{
 #if JUCE_MAC
  juce::PopupMenu::Item item(text + "   " + macShortcutSymbols(shortcut));
 #else
  juce::PopupMenu::Item item(text);
 #endif
  item.itemID = id;
  item.shortcutKeyDescription = shortcut;
  item.isEnabled = enabled;
  item.isTicked = ticked;
  menu.addItem(std::move(item));
}

juce::PopupMenu MainComponent::getMenuForIndex(int menuIndex,
                                               const juce::String &) {
  juce::PopupMenu menu;

  if (menuIndex == 0) // File
  {
    addShortcutItem(menu, 1, "New Patch", Shortcuts::menuText(Shortcuts::Action::NewPatch));
    addShortcutItem(menu, 2, "Open...", Shortcuts::menuText(Shortcuts::Action::OpenPatch));
    menu.addSeparator();
    addShortcutItem(menu, 3, "Save", Shortcuts::menuText(Shortcuts::Action::Save));
    addShortcutItem(menu, 4, "Save As...", Shortcuts::menuText(Shortcuts::Action::SaveAs));
    menu.addSeparator();
    // The editor option that skips the slot question, at hand: lock the loads to the slot on
    // screen while browsing, unlock to be asked again (issue #117).
    addShortcutItem(menu, 14, "Lock Loading to Active Slot", Shortcuts::menuText(Shortcuts::Action::LockSlot), true, !editorOptions.askSlotOnOpen);
    menu.addItem(13, "Open Slot Set...");
    menu.addItem(12, "Save Slot Set...");
    menu.addSeparator();
    menu.addItem(5, "Import Snippet...", currentPatch() != nullptr);
    addShortcutItem(menu, 6, "Preset Browser...", Shortcuts::menuText(Shortcuts::Action::PresetBrowser));
    menu.addSeparator();
    addShortcutItem(menu, 8, "Patch Settings...", Shortcuts::menuText(Shortcuts::Action::PatchSettings), currentPatch() != nullptr);
    addShortcutItem(menu, 9, "Synth Settings...", Shortcuts::menuText(Shortcuts::Action::SynthSettings));
    addShortcutItem(menu, 11, "Editor Options...", Shortcuts::menuText(Shortcuts::Action::EditorOptions));
    menu.addSeparator();
    addShortcutItem(menu, 10, "Quit", Shortcuts::menuText(Shortcuts::Action::Quit));
  } else if (menuIndex == 1) // Edit
  {
    addShortcutItem(menu, 20, "Undo " + undoManager().getUndoDescription(), Shortcuts::menuText(Shortcuts::Action::Undo),
                    undoManager().canUndo());
    addShortcutItem(menu, 21, "Redo " + undoManager().getRedoDescription(), Shortcuts::menuText(Shortcuts::Action::Redo),
                    undoManager().canRedo());
    menu.addSeparator();
    // These have always been on the keyboard and on the module's own
    // right-click menu, but never here, which is the first place anyone looks
    // (issue #42).
    auto& canvas = activeCanvas();
    const bool anySelected = canvas.hasSelection();
    addShortcutItem(menu, 24, "Cut", Shortcuts::menuText(Shortcuts::Action::Cut), anySelected);
    addShortcutItem(menu, 25, "Copy", Shortcuts::menuText(Shortcuts::Action::Copy), anySelected);
    addShortcutItem(menu, 26, "Paste", Shortcuts::menuText(Shortcuts::Action::Paste), canvas.canPaste());
    addShortcutItem(menu, 27, "Duplicate", Shortcuts::menuText(Shortcuts::Action::Duplicate), anySelected);
    menu.addSeparator();
    bool hasPatch = (currentPatch() != nullptr);
    addShortcutItem(menu, 22, "Randomize (Simple)", Shortcuts::menuText(Shortcuts::Action::Randomize), hasPatch);
    addShortcutItem(menu, 23, "Randomize (Gaussian)", Shortcuts::menuText(Shortcuts::Action::RandomizeGaussian), hasPatch);
  } else if (menuIndex == 2) // View
  {
    float zoom = activeCanvas().getZoomLevel();
    addShortcutItem(menu, 60, "Zoom In", Shortcuts::menuText(Shortcuts::Action::ZoomIn));
    addShortcutItem(menu, 61, "Zoom Out", Shortcuts::menuText(Shortcuts::Action::ZoomOut));
    addShortcutItem(menu, 62, "Reset Zoom (100%)", Shortcuts::menuText(Shortcuts::Action::ResetZoom));
    addShortcutItem(menu, 63, "Zoom to Selection (again: back)", Shortcuts::menuText(Shortcuts::Action::ZoomToSelection), !activeCanvas().isDragging(0, 0, 0));  // always enabled
    menu.addSeparator();
    juce::String zoomLabel = "Zoom: " + juce::String(juce::roundToInt(zoom * 100)) + "%";
    menu.addItem(-1, zoomLabel, false);
    menu.addSeparator();
    addShortcutItem(menu, 64, "Shake Cables", Shortcuts::menuText(Shortcuts::Action::ShakeCables));
    menu.addSeparator();
    // Every theme choice and option lives in one window (ThemesDialog); Ctrl+T still cycles
    if (communityNewCount() > 0)
      menu.addItem(197, "Themes...", true, false, AppLookAndFeel::newDot());
    else
      menu.addItem(197, "Themes...");
    // Cmd+W is "close window" on macOS and the system wins the argument, so
    // wireframe rides with Shift there (issue #55).
    addShortcutItem(menu, 66, "Wireframe Modules", Shortcuts::menuText(Shortcuts::Action::Wireframe),
                    true, editorOptions.wireframe);
    addShortcutItem(menu, 65, "Hardware Look", Shortcuts::menuText(Shortcuts::Action::HardwareLook),
                    true, editorOptions.hardwareLook);
    menu.addSeparator();

    auto& patchArea = mainLayout->getPatchArea();
    juce::PopupMenu slotMenu;
    for (int i = 0; i < numSlots; ++i)
    {
        if (!isSynthShown(SynthSlot::synthOf(i)) || !slotExists(i))
            continue;   // a synth that is not there has no slots to show, nor has a Micro its B-D
        auto letter = SynthSlot::label(i);
        auto name = slotPatches[i] ? slotPatches[i]->getName() : juce::String("empty");
        // Ctrl+Shift+1..4 are the active synth's four slots; the others have the menu.
        addShortcutItem(slotMenu, kSlotMenuIdBase + i, "Slot " + letter + " - " + name,
                        SynthSlot::synthOf(i) == synthHub.activeSynth()
                            ? Shortcuts::menuText(static_cast<Shortcuts::Action>(
                                  static_cast<int>(Shortcuts::Action::ToggleSlotA) + SynthSlot::localOf(i)))
                            : juce::String(),
                        true, patchArea.isSlotOpen(i));
    }
    slotMenu.addSeparator();
    const bool severalOpen = patchArea.getNumOpenSlots() > 1;
    const bool grid = patchArea.getNumOpenSlots() >= 4;  // up/down only exist in a grid
    addShortcutItem(slotMenu, 96, "Move Slot Left", Shortcuts::menuText(Shortcuts::Action::MoveSlotLeft), severalOpen);
    addShortcutItem(slotMenu, 97, "Move Slot Right", Shortcuts::menuText(Shortcuts::Action::MoveSlotRight), severalOpen);
    addShortcutItem(slotMenu, 99, "Move Slot Up", Shortcuts::menuText(Shortcuts::Action::MoveSlotUp), grid);
    addShortcutItem(slotMenu, 100, "Move Slot Down", Shortcuts::menuText(Shortcuts::Action::MoveSlotDown), grid);
    slotMenu.addItem(98, "Rotate Slots", severalOpen);
    slotMenu.addSeparator();
    slotMenu.addItem(94, "Tile Slots", severalOpen,
                     patchArea.getTileMode() == SlotMdiArea::TileMode::Auto);
    // Same thing the ABCD button in the header bar does. "Tile Slots" above
    // only puts the windows back into the tiling; this also puts the slots back
    // into A, B, C, D order within it.
    slotMenu.addItem(101, "Reset Slot Order (ABCD)", patchArea.canResetTileOrder());
    addShortcutItem(slotMenu, 95, "Focus Mode", Shortcuts::menuText(Shortcuts::Action::FocusMode), patchArea.getNumOpenSlots() > 1,
                    patchArea.isFocusMode());
    menu.addSubMenu("Slots", slotMenu);

    // The readouts had lived on the function keys alone, and people asking for
    // the module cost readout without finding F10 is how issue #44 was raised.
    // One is on at a time, so they tick like radio buttons.
    using Overlay = PatchCanvas::OverlayMode;
    const auto overlay = PatchCanvas::getOverlayMode();
    juce::PopupMenu overlayMenu;
    addShortcutItem(overlayMenu, 110, "Parameter Values", Shortcuts::menuText(Shortcuts::Action::OverlayValues), true, overlay == Overlay::Values);
    addShortcutItem(overlayMenu, 111, "Morph Groups", Shortcuts::menuText(Shortcuts::Action::OverlayMorphGroups), true, overlay == Overlay::MorphGroups);
    addShortcutItem(overlayMenu, 112, "Knob Assignments", Shortcuts::menuText(Shortcuts::Action::OverlayKnobs), true, overlay == Overlay::Knobs);
    addShortcutItem(overlayMenu, 113, "MIDI CC Assignments", Shortcuts::menuText(Shortcuts::Action::OverlayMidiCtrls), true, overlay == Overlay::MidiCtrls);
    addShortcutItem(overlayMenu, 114, "Module DSP Cost", Shortcuts::menuText(Shortcuts::Action::OverlayModuleCosts), true, overlay == Overlay::ModuleCosts);
    overlayMenu.addSeparator();
    overlayMenu.addItem(115, "None", overlay != Overlay::Off);
    menu.addSubMenu("Overlays", overlayMenu);

    menu.addSeparator();
    addShortcutItem(menu, 116, "Zen Mode", Shortcuts::menuText(Shortcuts::Action::ZenMode), true, viewMode == ViewMode::Zen);
    addShortcutItem(menu, 117, "Performance Mode", Shortcuts::menuText(Shortcuts::Action::PerformanceMode), true, viewMode == ViewMode::Performance);
    menu.addSeparator();
    menu.addItem(69, "Module Icon Bar", true, mainLayout->isModuleIconBarVisible());
    addShortcutItem(menu, 67, "Inspector Panel", Shortcuts::menuText(Shortcuts::Action::ToggleLeftPanel), true, mainLayout->isLeftPanelVisible());
    addShortcutItem(menu, 68, "Patch Browser", Shortcuts::menuText(Shortcuts::Action::ToggleRightPanel), true, mainLayout->isRightPanelVisible());
    menu.addSeparator();
    addShortcutItem(menu, 80, "Knob Floater", Shortcuts::menuText(Shortcuts::Action::KnobFloater), true,
                    knobFloaterWindow != nullptr && knobFloaterWindow->isVisible());
    addShortcutItem(menu, 81, "Keyboard Floater", Shortcuts::menuText(Shortcuts::Action::KeyboardFloater), true,
                    keyboardFloaterWindow != nullptr && keyboardFloaterWindow->isVisible());
    addShortcutItem(menu, 82, "Patch Notes", Shortcuts::menuText(Shortcuts::Action::PatchNotes), true,
                    patchNotesFloaterWindow != nullptr && patchNotesFloaterWindow->isVisible());
    addShortcutItem(menu, 83, "Patch Mutator", Shortcuts::menuText(Shortcuts::Action::PatchMutator), true,
                    mutatorWindow != nullptr && mutatorWindow->isVisible());
    addShortcutItem(menu, 84, "SysEx Monitor", Shortcuts::menuText(Shortcuts::Action::SysexMonitor), true,
                    sysexMonitorWindow != nullptr && sysexMonitorWindow->isVisible());
  }
  else if (menuIndex == 3) // Device
  {
    addShortcutItem(menu, 30, "MIDI Settings...", Shortcuts::menuText(Shortcuts::Action::MidiSetup));
    menu.addItem(37, "Connect to G1-Emu Automatically", true, autoConnectEmulatorsEnabled());
    menu.addSeparator();
    bool connected = synthHub.active().isConnected();
    menu.addItem(31, "Request Patch from Synth", connected);
    menu.addItem(32, "Send Controller Snapshot", connected);
    menu.addItem(33, "Store to Bank...", connected);
    menu.addSeparator();
    menu.addItem(34, "Save Bank to Disk...", connected);
    menu.addItem(35, "Send Bank to Synth...", connected);
    menu.addItem(36, "Backup All Banks to Library...", connected);
    menu.addSeparator();
    menu.addItem(38, "Update Synth OS...", true);
  }
  else if (menuIndex == 4) // Help
  {
    menu.addItem(45, "Keyboard Shortcuts...", true);
    menu.addSeparator();
    menu.addItem(40, "Nord Modular Forum", true);
    menu.addItem(41, "Nord Modular Facebook Group", true);
    menu.addItem(42, "Nord Modular Patches Archive", true);
    menu.addSeparator();
    menu.addItem(43, "Report a Bug...", true);
    menu.addItem(44, "Show Beta Warning...", true);
    menu.addSeparator();
    menu.addItem(46, "Open Log Folder", true);
  }
  else if (menuIndex == 5) // About
  {
    if (newVersionOut()) {
      // Two ways to get it (#97): Patreon, or a one-time purchase in the Animatek store
      const juce::String text = "Version " + editorOptions.latestVersion + " is out: get it on Patreon";
      const juce::String storeText = "Version " + editorOptions.latestVersion + " is out: buy it once in the Animatek store";
      if (newVersionUnseen()) {
        menu.addItem(55, text, true, false, AppLookAndFeel::newDot());
        menu.addItem(57, storeText, true, false, AppLookAndFeel::newDot());
      } else {
        menu.addItem(55, text);
        menu.addItem(57, storeText);
      }
      menu.addSeparator();
    }
    menu.addItem(54, "About Animatek NME...", true);
    menu.addSeparator();
    menu.addItem(53, "Animatek NME Website", true);
    menu.addItem(50, "Support the Project (Patreon)", true);
    menu.addItem(58, "Buy the Builds (Animatek Store)", true);
    menu.addItem(56, "Donate (PayPal)...", true);
    menu.addItem(51, "Source Code (GitHub)", true);
    menu.addItem(52, "animatek.net", true);
  }

  return menu;
}

void MainComponent::openURL(const juce::String& url) {
  // Try JUCE's built-in method first
  if (juce::URL(url).launchInDefaultBrowser())
    return;

  // Fallback: use platform-specific commands
#if JUCE_LINUX
  juce::String command = "xdg-open \"" + url + "\" &";
#elif JUCE_MAC
  juce::String command = "open \"" + url + "\"";
#elif JUCE_WINDOWS
  juce::String command = "start \"\" \"" + url + "\"";
#else
  return;  // Unknown platform
#endif

  system(command.toRawUTF8());
}

void MainComponent::menuItemSelected(int menuItemID, int) {
  switch (menuItemID) {
  case 1:
    newPatch();
    break;
  case 2:
    openPatch();
    break;
  case 3:
    saveSlotPatch(activeSlot);
    break;
  case 4:
    saveSlotPatchAs(activeSlot);
    break;
  case 12:
    saveSlotSet();
    break;
  case 13:
    openSlotSetWithChooser();
    break;
  case 14:
    toggleSlotLock();
    break;
  case 5:
    importSnippet();
    break;
  case 6:
    togglePresetBrowser();
    break;
  case 8:
    showPatchSettingsDialog();
    break;
  case 9:
    showSynthSettingsDialog();
    break;
  case 11:
    showEditorOptionsDialog();
    break;
  case 10:
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
    break;
  case 20:
    runUndoRestoringSelection(activeSlot, /*redo=*/false);
    updateDspLoadDisplay();
    break;
  case 21:
    runUndoRestoringSelection(activeSlot, /*redo=*/true);
    updateDspLoadDisplay();
    break;
  case 24:
    activeCanvas().cutSelection();
    updateDspLoadDisplay();
    break;
  case 25:
    activeCanvas().copySelection();
    break;
  case 26:
    activeCanvas().pasteClipboard();
    updateDspLoadDisplay();
    break;
  case 27:
    activeCanvas().duplicateSelected();
    updateDspLoadDisplay();
    break;
  case 22:
    randomizeSlotParameters(activeSlot, activeCanvas(), false);
    break;
  case 23:
    randomizeSlotParameters(activeSlot, activeCanvas(), true);
    break;
  case 30:
    showMidiSettingsDialog();
    break;
  case 37:
    if (auto* st = appProperties.getUserSettings()) {
      st->setValue("autoConnectG1Emu", !autoConnectEmulatorsEnabled());
      st->saveIfNeeded();
    }
    mainLayout->getStatusBar().showMessage(autoConnectEmulatorsEnabled()
        ? "G1-Emu instances will be connected as they appear"
        : "G1-Emu is only connected from MIDI Settings", 3000);
    menuItemsChanged();
    break;
  case 31:
    synthHub.requestPatch(synthHub.getCurrentSlot());
    break;
  case 32:
    synthHub.active().sendControllerSnapshot();
    mainLayout->getStatusBar().showMessage(
        "Controller snapshot sent - the synth emits assigned CC values on its DIN MIDI OUT (not the PC port)", 5000);
    break;
  case 33:
    storePatchToBank();
    break;
  case 34:
    BankTransferDialog::show(this, BankTransferDialog::Mode::SaveToDisk,
                             bankTransfer, synthHub.active());
    break;
  case 35:
    BankTransferDialog::show(this, BankTransferDialog::Mode::SendToSynth,
                             bankTransfer, synthHub.active());
    break;
  case 38:
    OsUpdateDialog::show(this, synthHub);
    break;
  case 36:
    if (editorOptions.presetLibraryRoot == juce::File()) {
      juce::AlertWindow::showMessageBoxAsync(
          juce::MessageBoxIconType::InfoIcon, "Backup All Banks",
          "Set a preset library folder first (File > Editor Options).");
    } else {
      editorOptions.ensureLibraryFolders();
      BankTransferDialog::show(this, BankTransferDialog::Mode::BackupAllBanks,
                               bankTransfer, synthHub.active(),
                               editorOptions.getBanksFolder());
    }
    break;

  // Help menu
  case 40:  // Nord Modular Forum
    openURL("https://electro-music.com/forum/forum-43.html");
    break;
  case 41:  // Facebook Group
    openURL("https://www.facebook.com/groups/218654441592104");
    break;
  case 42:  // Patches Archive
    openURL("https://electro-music.com/nm_classic/");
    break;
  case 43:  // Report Bug
    openURL("https://github.com/animatek/Animatek-NME/issues");
    break;
  case 44:  // Show Beta Warning
    showBetaWarning(true);
    break;
  case 46:  // Open Log Folder
    AppLog::folder().createDirectory();
    AppLog::folder().revealToUser();
    break;
  case 45:  // Keyboard Shortcuts
    showKeyboardShortcutsDialog();
    break;

  // About menu
  case 54:  // About box
    announceDialogOnSynth(
        AboutDialog::show(this, [this](const juce::String& url) { openURL(url); }));
    break;
  case 53:  // Animatek NME website
    openURL("https://animatek.net/animatek-nme-eng/");
    break;
  case 50:  // Patreon
    openURL(VersionCheck::kPatreonUrl);
    break;
  case 55:  // A new version is out (#97): the dot goes, the items stay until it is installed
  case 57:
    openURL(menuItemID == 57 ? VersionCheck::kStoreUrl : VersionCheck::kPatreonUrl);
    editorOptions.newVersionSeen = editorOptions.latestVersion;
    editorOptions.save(appProperties.getUserSettings());
    menuItemsChanged();
    break;
  case 58:  // Animatek store: the builds as a one-time purchase
    openURL(VersionCheck::kStoreUrl);
    break;
  case 56:  // Donate
    openURL(VersionCheck::kDonateUrl);
    break;
  case 51:  // GitHub
    openURL("https://github.com/animatek/Animatek-NME/");
    break;
  case 52:  // animatek.net
    openURL("https://animatek.net/");
    break;

  // View menu
  case 60:  // Zoom In
    activeCanvas().setZoomLevel(activeCanvas().getZoomLevel() + 0.1f);
    break;
  case 61:  // Zoom Out
    activeCanvas().setZoomLevel(activeCanvas().getZoomLevel() - 0.1f);
    break;
  case 62:  // Reset Zoom
    activeCanvas().resetZoom();
    break;
  case 63:  // Zoom to Selection (again: back to where it was)
    activeCanvas().toggleZoomToSelection();
    break;
  case 64:  // Shake Cables
    activeCanvas().shakeCables();
    break;
  case 66:  // Wireframe Modules
    toggleWireframe();
    break;
  case 65:  // Hardware Look
    editorOptions.hardwareLook = !editorOptions.hardwareLook;
    // Re-apply the current theme so the canvas rebuilds with the new flag; persist.
    applyUiTheme(editorOptions.uiThemeIndex, true);
    if (mainLayout)
      mainLayout->getStatusBar().showMessage(
          editorOptions.hardwareLook ? "Hardware look: on" : "Hardware look: off", 2000);
    break;
  // Overlays: same toggles as F5 and F7-F10, so picking the mode that is
  // already showing turns it off again.
  case 110:
    PatchCanvas::toggleOverlayMode(PatchCanvas::OverlayMode::Values);
    break;
  case 111:
    PatchCanvas::toggleOverlayMode(PatchCanvas::OverlayMode::MorphGroups);
    break;
  case 112:
    PatchCanvas::toggleOverlayMode(PatchCanvas::OverlayMode::Knobs);
    break;
  case 113:
    PatchCanvas::toggleOverlayMode(PatchCanvas::OverlayMode::MidiCtrls);
    break;
  case 114:
    PatchCanvas::toggleOverlayMode(PatchCanvas::OverlayMode::ModuleCosts);
    break;
  case 115:
    PatchCanvas::setOverlayMode(PatchCanvas::OverlayMode::Off);
    break;
  case 116:  // Zen Mode
    toggleViewMode(ViewMode::Zen);
    break;
  case 117:  // Performance Mode
    toggleViewMode(ViewMode::Performance);
    break;
  case 67:  // Inspector Panel
    toggleLeftPanel();
    break;
  case 68:  // Patch Browser
    toggleRightPanel();
    break;
  case 69:  // Module Icon Bar
    toggleModuleIconBar();
    break;
  case 80:  // Knob Floater
    toggleKnobFloater();
    break;
  case 81:  // Keyboard Floater
    toggleKeyboardFloater();
    break;
  case 82:  // Patch Notes Floater
    togglePatchNotesFloater();
    break;
  case 83:  // Patch Mutator
    toggleMutatorWindow();
    break;
  case 84:  // SysEx Monitor
    toggleSysexMonitor();
    break;
  case 94:  // Tile Slots
    mainLayout->getPatchArea().retile();
    mainLayout->getStatusBar().showMessage("Slots tiled", 2000);
    break;
  case 95:  // Focus Mode
    toggleFocusMode();
    break;
  case 96:  // Move the focused slot one tile left
    mainLayout->getPatchArea().moveFocusedTile(SlotMdiArea::Direction::Left);
    break;
  case 97:  // ...and right
    mainLayout->getPatchArea().moveFocusedTile(SlotMdiArea::Direction::Right);
    break;
  case 98:  // Rotate every slot round one tile
    mainLayout->getPatchArea().rotateTiles(1);
    break;
  case 99:  // Move up (2x2 only)
    mainLayout->getPatchArea().moveFocusedTile(SlotMdiArea::Direction::Up);
    break;
  case 100:  // ...and down
    mainLayout->getPatchArea().moveFocusedTile(SlotMdiArea::Direction::Down);
    break;
  case 101:  // Reset slot order: A|B / C|D, same as the header bar's ABCD
    mainLayout->getPatchArea().resetTileOrder();
    mainLayout->getStatusBar().showMessage("Slots back in ABCD order", 2000);
    break;

  case 190:  // Save the current theme as a file the user can edit (#90)
  {
    const auto folder = ThemeFile::userFolder();
    folder.createDirectory();
    const auto& cur = ThemeRegistry::get(editorOptions.uiThemeIndex);
    // A copy with its own name, so it appears beside the original after a reload.
    EditorTheme copy = cur;
    copy.name = cur.name + " copy";
    auto file = folder.getChildFile(juce::File::createLegalFileName(copy.name) + ".json");
    for (int n = 2; file.existsAsFile(); ++n)
    {
      copy.name = cur.name + " copy " + juce::String(n);
      file = folder.getChildFile(juce::File::createLegalFileName(copy.name) + ".json");
    }
    // Missing keys fall back to a built-in: the theme itself, or Dark for a user theme.
    const auto json = ThemeFile::toJson(copy, ThemeRegistry::findBuiltin(cur.name) != nullptr ? cur.name : "Dark");
    if (file.replaceWithText(json))
    {
      ThemeRegistry::reloadUserThemes();
      applyUiTheme(ThemeRegistry::indexOfName(cur.name), false);
      mainLayout->getStatusBar().showMessage("Saved " + file.getFullPathName() + "  (edit it, then Reload Theme Files)", 6000);
      file.revealToUser();
    }
    else
      mainLayout->getStatusBar().showMessage("Could not write " + file.getFullPathName(), 4000);
    break;
  }
  case 191:  // Reload theme files
  {
    const auto current = ThemeRegistry::get(editorOptions.uiThemeIndex).name;
    ThemeRegistry::reloadUserThemes();
    const int idx = ThemeRegistry::indexOfName(current);
    applyUiTheme(idx >= 0 ? idx : editorOptions.uiThemeIndex, true);
    syncThemesDialog();
    mainLayout->getStatusBar().showMessage("Themes reloaded: " + juce::String(ThemeRegistry::count() - ThemeRegistry::builtinCount())
                                           + " user theme(s)", 3000);
    break;
  }
  case 197:  // View > Themes...: opens the window, or closes it if it is open
    if (themesDialog != nullptr)
      themesDialog->dismiss();
    else
      showThemesDialog(ThemesDialog::Themes);
    break;
  case 193:
    showThemeEditor();
    break;
  case 194:
    importThemeFile();
    break;
  case 196:
    showCommunityThemes();
    break;
  case 195:
    exportCurrentTheme();
    break;
  case 192:  // Open the themes folder
    ThemeFile::userFolder().createDirectory();
    ThemeFile::userFolder().startAsProcess();
    break;

  default:
    if (menuItemID >= kSlotMenuIdBase && menuItemID < kSlotMenuIdBase + numSlots)
      toggleSlotOpen(menuItemID - kSlotMenuIdBase);   // show/hide a slot
    else if (menuItemID >= 200 && menuItemID < 200 + ThemeRegistry::count())
      chooseUiTheme(menuItemID - 200);
    break;
  }
}

void MainComponent::switchToSlot(int slot, bool notifySynth, bool bringOnScreen) {
  if (!slotExists(slot))
    return;

  // Bringing the slot on screen focuses its sub-window, which reports back
  // through onSlotFocused and lands here again. Hold the guard across the whole
  // body, not just the focus call, so the re-entry is dropped outright.
  const juce::ScopedValueSetter<bool> focusGuard(inSlotFocusChange, true);

  auto& area = mainLayout->getPatchArea();

  // A slot button on the front panel is the user asking for that slot, just
  // from the other end of the cable, so the editor follows it into the slot
  // exactly as it follows its own slot bar: the window opens if it was closed.
  // It used to follow only into a window that already happened to be open,
  // which meant pressing A..D on the synth appeared to do nothing at all.
  //
  // The one thing the synth-initiated path will not do is interrupt a gesture
  // in progress: a slot press arriving mid-drag would cut a cable in half.
  const bool follow =
      bringOnScreen || juce::Desktop::getInstance().getNumDraggingMouseSources() == 0;

  if (follow) {
    if (!area.isSlotOpen(slot))
      area.openSlot(slot);
    area.focusSlot(slot);
  }

  if (slot == activeSlot) {
    mainLayout->getSlotBar().setCurrentTab(slot);
    if (notifySynth && synthHub.isConnectedSlot(slot)
        && synthHub.synth(SynthSlot::synthOf(slot)).getCurrentSlot() != SynthSlot::localOf(slot)) {
      stopInterpolation("synth slot realignment");
      notifySynthOfSlot(slot);
    }
    return;
  }

  // The synth streams lights and meters for one slot at a time. Zero the canvas
  // being left, or its LEDs stay frozen lit next to the live one.
  clearLightMeterData(activeSlot);

  // Interpolation entries reference module indices in the previously active patch.
  // Stop before activeSlot changes, otherwise the next timer tick could apply those
  // entries to the new slot and queue them for the wrong synth patch.
  stopInterpolation("slot switch");

  activeSlot = slot;
  mainLayout->getSlotBar().setCurrentTab(slot);

  // Moving to a slot of another synth makes that synth the one being edited: the
  // browser, the status bar and the header follow it.
  if (SynthSlot::synthOf(slot) != synthHub.activeSynth()) {
    synthHub.setActiveSynth(SynthSlot::synthOf(slot));
    refreshForActiveSynth();
  }

  // Tell synth to switch active slot (skip when the synth itself initiated the change)
  if (notifySynth)
    notifySynthOfSlot(slot);

  // The inspector points into the old slot's patch, so it has to let go before
  // activeSlot moves. It picks the new slot's own selection back up below.
  mainLayout->getInspector().clearModule();
  if (knobFloaterWindow)
    knobFloaterWindow->setPatch(nullptr);
  if (patchNotesFloaterWindow)
    patchNotesFloaterWindow->setPatch(nullptr);

  if (currentPatch()) {
    mainLayout->getHeaderBar().setPatch(currentPatch().get());
    mainLayout->getInspector().setPatch(currentPatch().get());
    if (knobFloaterWindow)
      knobFloaterWindow->setPatch(currentPatch().get());
    if (patchNotesFloaterWindow)
      patchNotesFloaterWindow->setPatch(currentPatch().get());
    // Adopt whatever this slot's canvas already had selected, rather than
    // leaving the inspector blank: each canvas keeps its selection while it is
    // in the background, so coming back to a slot should look like you left it.
    if (auto sel = canvasFor(slot).getPrimarySelection(); sel.module != nullptr)
      mainLayout->getInspector().setModule(sel.module, sel.section);
    updateDspLoadDisplay();
    if (mutatorWindow) {
      mutatorWindow->getPanel().clearAll();  // snapshots referenced the old slot's patch
      mutatorWindow->getPanel().setVariations(variations[activeSlot]);
    }
    resetMorphAB();  // this slot's own A/B, not the previous slot's
    refreshSnapshotUi();

    mainLayout->getStatusBar().setConnectionStatus(
        juce::String("Slot ") + SynthSlot::label(slot) + " - " + currentPatch()->getName(),
        synthHub.isConnectedSlot(slot));
  } else {
    mainLayout->getHeaderBar().setPatch(nullptr);
    mainLayout->getInspector().setPatch(nullptr);
    updateDspLoadDisplay();

    mainLayout->getStatusBar().setConnectionStatus(
        juce::String("Slot ") + SynthSlot::label(slot) + " - empty",
        synthHub.isConnectedSlot(slot));

    // If connected, the synth echoes our SlotActivated command as a
    // notification, whose handler auto-requests the patch with clean
    // sequencing (same path as a front-panel slot change). Requesting here
    // immediately raced the slot-command ACKs: the first ACK back (for
    // SlotsSelected) was mistaken for the patch-request ACK and the fetch
    // derailed. Keep only a delayed fallback in case the echo never comes.
    if (synthHub.isConnectedSlot(slot)) {
      juce::Component::SafePointer<MainComponent> safeThis(this);
      juce::Timer::callAfterDelay(500, [safeThis, slot]() {
        if (!safeThis) return;
        if (safeThis->activeSlot != slot) return;
        if (safeThis->currentPatch() != nullptr) return;
        if (!safeThis->synthHub.isConnectedSlot(slot)) return;
        if (safeThis->synthHub.isFetchingPatch(slot)) return;
        std::cout << "[SLOT] No SlotActivated echo - fallback patch request for slot "
                  << slot << std::endl;
        safeThis->synthHub.requestPatch(slot);
      });
    }
  }

  // The store button belongs to the patch on screen, so it follows the slot.
  updateStoreLocationDisplay();

  std::cout << "[SLOT] Switched to slot " << slot << std::endl;
}

// The surfaces that show one synth's state follow the synth being edited: the status
// bar, the header, the bank in the patch browser and the store button.
// The synth's own name, the one it answers to, lives in its Synth Settings: renaming it is
// sending those settings back with the new name, as the Synth Settings dialog does. Each G1-Emu
// instance keeps its own (in its flash: flash.bin, or the DAW project for the plugin), which is
// what tells them apart.
void MainComponent::renameSynth(int synth) {
  auto& cm = synthHub.synth(synth);
  const auto& state = synthState[static_cast<size_t>(synth)];
  if (!cm.isConnected())
    return;
  if (!state.settingsKnown) {
    // Everything else in the settings has to go back as it is, so it has to be known first.
    cm.requestSynthSettings();
    mainLayout->getStatusBar().showMessage("Reading the synth's settings: try again in a moment", 3000);
    return;
  }

  auto* dialog = new juce::AlertWindow("Rename Synth",
                                       "The name the synth answers to (up to 16 characters).",
                                       juce::MessageBoxIconType::NoIcon, this);
  dialog->addTextEditor("name", juce::String(state.settings.name));
  if (auto* editor = dialog->getTextEditor("name"))
    editor->setInputRestrictions(16);
  dialog->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
  dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));

  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Component::SafePointer<juce::AlertWindow> safeDialog(dialog);
  dialog->enterModalState(true, juce::ModalCallbackFunction::create([safeThis, safeDialog, synth](int result) {
    if (result != 1 || safeThis == nullptr || safeDialog == nullptr)
      return;
    // The G1 shows plain ASCII; anything else would come back as garbage on its display.
    juce::String name;
    for (auto c : safeDialog->getTextEditorContents("name").trim())
      if (c >= 32 && c < 127)
        name += juce::String::charToString(c);
    name = name.substring(0, 16).trim();
    if (name.isEmpty())
      return;
    auto& cm2 = safeThis->synthHub.synth(synth);
    auto& st = safeThis->synthState[static_cast<size_t>(synth)];
    if (!cm2.isConnected() || !st.settingsKnown)
      return;
    st.settings.name = name.toStdString();
    cm2.sendSynthSettings(st.settings);
    safeThis->setSynthDisplayName(synth, name);
    if (synth == safeThis->synthHub.activeSynth())
      safeThis->mainLayout->getHeaderBar().setSynthName(name);
    safeThis->mainLayout->getStatusBar().showMessage("Synth renamed: " + name, 2500);
  }), true);
}

void MainComponent::nameAg1tek(int synth) {
  auto& name = synthState[static_cast<size_t>(synth)].settings.name;
  const auto current = juce::String(name).trim();
  if (synthHub.synth(synth).connectedModel() != SynthModel::Ag1tek
      || (current.isNotEmpty() && !current.equalsIgnoreCase("Micro") && !current.startsWith("AG1TEK")))
    return;
  const auto taken = [&](const juce::String& candidate) {
    for (int other = 0; other < kMaxSynths; ++other)
      if (const auto& st = synthState[static_cast<size_t>(other)];
          other != synth && st.settingsKnown && candidate == juce::String(st.settings.name))
        return true;
    return false;
  };
  juce::String mine = "AG1TEK";
  for (int n = 2; taken(mine); ++n)
    mine = "AG1TEK " + juce::String(n);
  name = mine.toStdString();
}

bool MainComponent::giveDuplicateEmulatorAName(int synth) {
  auto& state = synthState[static_cast<size_t>(synth)];
  auto& cm = synthHub.synth(synth);
  if (!cm.isConnected() || !DirectLink::isDeviceId(state.lastInputId) || cm.connectedModel() == SynthModel::Ag1tek)
    return false;
  auto* st = appProperties.getUserSettings();
  if (st == nullptr || !st->getBoolValue(portKey("midiAutoPort", synth), false))
    return false;
  // Once per connection: a synth that comes back with its old name keeps it, rather than being
  // renamed again and again.
  if (state.autoNameTried)
    return false;
  // And only once the synth has a patch in its focused slot: settings sent before that carry no
  // patch id, and the synth ignores them. The next patch to arrive tries again.
  if (cm.getPatchId(cm.getCurrentSlot()) <= 0)
    return false;

  juce::StringArray taken;
  for (int other = 0; other < kMaxSynths; ++other)
    if (other != synth && synthHub.synth(other).isConnected()
        && synthState[static_cast<size_t>(other)].settingsKnown)
      taken.add(juce::String(synthState[static_cast<size_t>(other)].settings.name).trim());
  const juce::String current = juce::String(state.settings.name).trim();
  // Every emulator gets a name of its own, the first one too: one still called what it was called
  // at the factory ("Modular", the name in the G1's OS) is renamed like one that repeats another
  // synth's name. A name of its own, given here or by the user, is kept, so it does not change
  // every time the project opens.
  const bool factoryName = current.isEmpty() || current.equalsIgnoreCase("Modular")
                        || current.equalsIgnoreCase("Nord Modular");
  if (!factoryName && !taken.contains(current, true))
    return false;

  // Short, plain ASCII (the G1's display) and at most 16 characters.
  static const char* const kNames[] = {
    "G1 Basalt", "G1 Nebula", "G1 Amber", "G1 Cobalt", "G1 Quartz", "G1 Ember", "G1 Cirrus",
    "G1 Onyx", "G1 Saffron", "G1 Tundra", "G1 Mistral", "G1 Indigo", "G1 Copper", "G1 Lagoon",
    "G1 Graphite", "G1 Sierra", "G1 Ozone", "G1 Pulsar", "G1 Ferro", "G1 Vapor", "G1 Delta",
    "G1 Garnet", "G1 Harbor", "G1 Kelvin", "G1 Lumen", "G1 Magma", "G1 Orbit", "G1 Prism" };
  juce::Random random;
  // The same name again when the first try did not stick (the settings came back without it).
  juce::String name = state.pendingAutoName.isNotEmpty() && !taken.contains(state.pendingAutoName, true)
                          ? state.pendingAutoName : juce::String();
  for (int tries = 0; tries < 64 && name.isEmpty(); ++tries) {
    const juce::String candidate(kNames[random.nextInt(static_cast<int>(std::size(kNames)))]);
    if (!taken.contains(candidate, true) && candidate != current)
      name = candidate;
  }
  if (name.isEmpty())
    return false;

  state.autoNameTried = true;
  state.pendingAutoName = name;
  ++state.autoNameAttempts;
  // Whether it stuck is seen in the settings the synth sends back (setSynthSettingsCallback): asked
  // for a moment later, as a synth that ignored them would never say.
  {
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::Timer::callAfterDelay(2000, [safeThis, synth] {
      if (safeThis != nullptr && safeThis->synthHub.synth(synth).isConnected()
          && safeThis->synthState[static_cast<size_t>(synth)].pendingAutoName.isNotEmpty())
        safeThis->synthHub.synth(synth).requestSynthSettings();
    });
  }
  std::cout << "[LINK] Port " << (synth + 1) << " answers to \"" << current
            << "\" (" << (factoryName ? "its factory name" : "another synth's name") << "): renaming it \""
            << name << "\"" << std::endl;
  state.settings.name = name.toStdString();
  cm.sendSynthSettings(state.settings);
  setSynthDisplayName(synth, name);
  if (synth == synthHub.activeSynth())
    mainLayout->getHeaderBar().setSynthName(name);
  mainLayout->getStatusBar().showMessage("G1-Emu on Port " + juce::String(synth + 1) + " is \"" + name
                                             + "\" now (double-click its name to change it)", 4000);
  return true;
}

void MainComponent::setSynthDisplayName(int synth, const juce::String& name) {
  mainLayout->getSlotBar().setSynthName(synth, name);
  for (int l = 0; l < kSlotsPerSynth; ++l)
    mainLayout->getPatchArea().getView(SynthSlot::global(synth, l)).setSynthName(name);
}

// A synth gets its row in the slot bar, and its slots in the View menu, while it is connected or
// connecting, or being edited. Port 1 too: with the only synth on Port 2 its row was a "No synth"
// above the real one. The synth being edited always has its row, so the bar is never empty.
bool MainComponent::isSynthShown(int synth) const {
  if (synth == synthHub.activeSynth())
    return true;
  const auto& cm = synthHub.synth(synth);
  return cm.isConnected() || cm.getStatus().state == ConnectionManager::State::Connecting;
}

int MainComponent::slotsOfSynth(int synth) const {
  return synthHub.synth(synth).slotCount();
}

bool MainComponent::slotExists(int slot) const {
  return slot >= 0 && slot < numSlots
      && SynthSlot::localOf(slot) < slotsOfSynth(SynthSlot::synthOf(slot));
}

void MainComponent::updateSlotBarRows() {
  for (int synth = 0; synth < kMaxSynths; ++synth)
    mainLayout->getSlotBar().setRowShown(synth, isSynthShown(synth));
}

void MainComponent::refreshModsForActiveSynth() {
  const bool shown = synthHub.active().hasModsOs();
  if (moduleDescs.areModsShown() == shown) return;
  moduleDescs.setModsShown(shown);
  if (mainLayout)
    mainLayout->getModuleIconBar().setModuleDescriptions(&moduleDescs);   // its tabs again
}

void MainComponent::refreshMissingModules() {
  mainLayout->getPatchArea().forEachCanvas(
      [](int, PatchCanvasComponent& c) { c.refreshMissingModules(); });
}

bool MainComponent::slotTakesTypes(int slot, const std::vector<int>& typeIds) {
  if (!SynthSlot::valid(slot)) return true;
  const auto& cm = synthHub.forSlot(slot);
  for (int t : typeIds)
    if (const auto* d = moduleDescs.getModuleByIndex(t); d != nullptr && !cm.takesModule(*d)) {
      mainLayout->getStatusBar().showMessage(
          d->fullname + " is a G1-Mods module: synth " + juce::String(SynthSlot::synthOf(slot) + 1)
          + "'s OS has none (it is not a G1-Mods build)", 6000);
      return false;
    }
  return true;
}

void MainComponent::refreshForActiveSynth() {
  updateSlotBarRows();
  refreshModsForActiveSynth();
  const int synth = synthHub.activeSynth();
  auto& cm = synthHub.synth(synth);
  bankTransfer.retarget(cm);
  const auto& state = synthState[static_cast<size_t>(synth)];
  const bool connected = cm.isConnected();

  mainLayout->getStatusBar().setSynthLink(SynthLink::describe(connected, cm.getConnectedPortName()));
  if (!connected) {
    mainLayout->getHeaderBar().setSynthName({});
    mainLayout->getHeaderBar().setSynthDspLoad(-1, -1, -1, -1);
    mainLayout->getStatusBar().setVoiceCount(0);
  } else {
    mainLayout->getHeaderBar().setSynthName(state.settingsKnown && !state.settings.name.empty()
                                                ? juce::String(state.settings.name)
                                                : juce::String("Nord Modular"));
    const auto& v = state.voiceCounts;
    mainLayout->getHeaderBar().setSynthDspLoad(v[0], v[1], v[2], v[3]);
    mainLayout->getStatusBar().setVoiceCount(v[0] + v[1] + v[2] + v[3]);
  }
  mainLayout->getPatchBrowser().setBankCount(cm.bankCount());
  mainLayout->getPatchBrowser().setPatchList(cm.getPatchList());
  mainLayout->getPatchBrowser().setLoadingState(cm.isConnected() && !cm.isPatchListLoaded());
  menuItemsChanged();
  updateStoreLocationDisplay();
}

// Walking focus across four sub-windows must not spray SlotActivated messages
// down the wire, so the send is coalesced: only the last slot asked for within
// the window is actually told to the synth, and only if the synth is not
// already there.
void MainComponent::notifySynthOfSlot(int slot) {
  if (!synthHub.isConnectedSlot(slot))
    return;

  pendingSynthSlot = slot;
  const int generation = ++synthSlotGeneration;
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Timer::callAfterDelay(250, [safeThis, generation]() {
    if (!safeThis || safeThis->synthSlotGeneration != generation)
      return;  // superseded by a later focus change
    const int target = safeThis->pendingSynthSlot;
    if (target < 0 || !safeThis->synthHub.isConnectedSlot(target))
      return;
    if (safeThis->synthHub.synth(SynthSlot::synthOf(target)).getCurrentSlot() == SynthSlot::localOf(target))
      return;  // the synth is already there
    safeThis->synthHub.selectSlot(target);
  });
}

void MainComponent::clearLightMeterData(int slot) {
  if (slot < 0 || slot >= numSlots)
    return;
  static const int zeros[128] = {};
  canvasFor(slot).setLightMeterData(zeros, zeros);
}

void MainComponent::toggleFocusMode() {
  auto& area = mainLayout->getPatchArea();
  if (area.getNumOpenSlots() < 2) {
    mainLayout->getStatusBar().showMessage(
        "Focus mode needs a second slot open (" + Shortcuts::keyText(Shortcuts::Action::ToggleSlotA)
            + " and on)", 2500);
    return;
  }
  const bool on = !area.isFocusMode();
  area.setFocusMode(on);
  mainLayout->getStatusBar().showMessage(
      on ? "Focus mode on - F4 to go back to the tiling" : "Focus mode off", 2500);
}

void MainComponent::toggleViewMode(ViewMode mode) {
  if (!mainLayout) return;
  if (viewMode == mode) {
    leaveViewMode();
    return;
  }
  // Zen to Performance (or back) keeps what the first one saved: the way back
  // is always to the editor as it was, not to the other mode.
  if (viewMode == ViewMode::Normal) {
    savedView.left = mainLayout->isLeftPanelVisible();
    savedView.right = mainLayout->isRightPanelVisible();
    savedView.iconBar = mainLayout->isModuleIconBarVisible();
  }
  const bool performance = mode == ViewMode::Performance;
  viewMode = mode;

  mainLayout->setLeftPanelVisible(false);
  mainLayout->setRightPanelVisible(false);
  mainLayout->setModuleIconBarVisible(performance ? false : savedView.iconBar);
  mainLayout->setStatusBarVisible(!performance);
  PatchCanvas::setCablesHidden(performance);

  // The layout has to have handed the canvases their new size before they can fit
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::MessageManager::callAsync([safeThis]() {
    if (!safeThis || !safeThis->mainLayout || safeThis->viewMode == ViewMode::Normal) return;
    safeThis->mainLayout->getPatchArea().forEachCanvas(
        [](int, PatchCanvasComponent& c) { c.zoomToFitAll(); });
  });
  menuItemsChanged();
}

void MainComponent::leaveViewMode() {
  if (!mainLayout || viewMode == ViewMode::Normal) return;
  viewMode = ViewMode::Normal;

  PatchCanvas::setCablesHidden(false);
  mainLayout->setStatusBarVisible(true);
  mainLayout->setModuleIconBarVisible(savedView.iconBar);
  mainLayout->setLeftPanelVisible(savedView.left);
  mainLayout->setRightPanelVisible(savedView.right);

  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::MessageManager::callAsync([safeThis]() {
    if (!safeThis || !safeThis->mainLayout || safeThis->viewMode != ViewMode::Normal) return;
    safeThis->mainLayout->getPatchArea().forEachCanvas(
        [](int, PatchCanvasComponent& c) { c.leaveFitAll(); });
  });
  menuItemsChanged();
}

void MainComponent::toggleSlotLock() {
  editorOptions.askSlotOnOpen = !editorOptions.askSlotOnOpen;
  editorOptions.save(appProperties.getUserSettings());
  menuItemsChanged();
  mainLayout->getStatusBar().showMessage(
      editorOptions.askSlotOnOpen
          ? "Slot unlocked: opening a patch asks which slot"
          : juce::String("Slot locked: patches open straight into slot ")
                + SynthSlot::label(activeSlot) + " (" + Shortcuts::keyText(Shortcuts::Action::LockSlot) + " to unlock)",
      3000);
}

void MainComponent::toggleSlotOpen(int slot) {
  if (!slotExists(slot))
    return;

  auto& area = mainLayout->getPatchArea();
  if (area.isSlotOpen(slot)) {
    // Never close the last one: an empty work area looks like a broken editor,
    // and there would be nothing left for the shared surfaces to follow.
    if (area.getNumDocuments() > 1)
      area.closeSlot(slot);
    return;
  }

  switchToSlot(slot);
}

bool MainComponent::replacePatchInSlot(int slot, std::unique_ptr<Patch> patch,
                                       const juce::File& sourceFile, bool activate,
                                       bool loadVariations, juce::String& error) {
  if (slot < 0 || slot >= numSlots) {
    error = "slot out of range";
    return false;
  }
  if (!patch) {
    error = "The replacement patch is invalid";
    return false;
  }
  if (synthHub.isUploadingPatch(slot) || synthHub.isFetchingPatch(slot)) {
    error = "A patch transfer is already in progress; retry when it completes";
    return false;
  }
  if (!synthHub.isAckedQueueIdle(slot)) {
    error = "A structural edit is still waiting for acknowledgement; retry when it completes";
    return false;
  }

  if (slot == activeSlot)
    stopInterpolation("MCP patch replacement");

  // The patch about to be replaced may hold comments or variations that the
  // flush timer has not written yet.
  flushExtras(slot);

  // Every synchronizer and editor surface stores pointers into its Patch.
  // Detach them before replacing the owning unique_ptr.
  slotSynchronizers[slot].reset();
  if (slot == activeSlot) {
    // setPatch(nullptr), not clearModule(): see the note at the synth-fetch
    // site above. clearSnapshots() below walks the morph UI while this patch is
    // already gone, and it is the assignments list's cached pointer that it
    // reads. Re-pointed at the end of this function.
    mainLayout->getInspector().setPatch(nullptr);
    if (knobFloaterWindow)
      knobFloaterWindow->setPatch(nullptr);
    if (patchNotesFloaterWindow)
      patchNotesFloaterWindow->setPatch(nullptr);
  }
  slotPatches[slot] = std::move(patch);
  ++slotPatchGeneration[slot];
  slotPatchFiles[slot] = sourceFile;
  // Whatever bank location this slot held belongs to the patch just replaced.
  forgetBankLocation(slot);
  slotFileContent[slot] = sourceFile.existsAsFile() ? slotContent(slot) : juce::String();

  // Re-point this slot's canvas immediately, before anything else can lay it
  // out or paint it: the Patch it was showing has just been destroyed by the
  // line above, so until this runs its modules are dangling pointers. In
  // particular switchToSlot() below brings the sub-window on screen and resizes
  // it, which reads the patch.
  canvasFor(slot).setPatch(slotPatches[slot].get(), &moduleDescs, &themeData);
  mainLayout->getPatchArea().getView(slot).setPatchTitle(slotPatches[slot]->getName());

  clearSnapshots(slot);

  if (loadVariations && sourceFile.existsAsFile()) {
    if (loadVarFile(variations[slot], sourceFile.withFileExtension("var"))) {
      for (auto& [section, moduleIndex] : variations[slot].mutationExcluded)
        if (auto* module = slotPatches[slot]->getContainer(section).getModuleByIndex(moduleIndex))
          module->setExcludedFromMutation(true);
      if (slot == activeSlot)
        resetMorphAB();   // the A-B Snapshot saved with it (#119)
    }
  }

  if (sourceFile.existsAsFile()) {
    // A file opened from disk is the authority on its own extras: it carries its
    // comments and notes, and its .var sidecar its variations. Binding tells the
    // library that this is the same patch, so the extras are found again when
    // the synth hands it back with none of them. A file with nothing of its own
    // falls back to the library, which is how a patch saved before any of this
    // existed picks its extras up.
    if (slotPatches[slot]->extrasId.isEmpty() && slotPatches[slot]->getComments().empty()
        && !variations[slot].anyFilled() && !variations[slot].hasMorphAB())
      attachExtrasFromLibrary(slot);
    else
      bindExtrasFromPatch(slot);
  } else {
    // A patch created here and now gets an entry of its own and is never
    // matched against anything: every brand new patch looks exactly like every
    // other brand new patch, and inheriting a stranger's comments because of
    // that would be the one way this whole mechanism could embarrass itself.
    slotPatches[slot]->extrasId = PatchExtrasStore::newId();
    bindExtrasFromPatch(slot);
  }

  slotUndoManagers[slot].clearUndoHistory();
  if (synthHub.isConnectedSlot(slot)) {
    // Upload messages carry their destination slot in the SysEx envelope, so
    // changing hardware focus first is unnecessary and introduces competing ACKs.
    synthHub.uploadPatch(slot, *slotPatches[slot]);
    slotSynchronizers[slot] = std::make_unique<PatchSynchronizer>(*slotPatches[slot], synthHub.forSlot(slot), SynthHub::local(slot));
  }
  rebuildUndoContext(slot);

  if (activate && slot != activeSlot)
    switchToSlot(slot, false);

  if (slot == activeSlot) {
    mainLayout->getHeaderBar().setPatch(slotPatches[slot].get());
    mainLayout->getInspector().setPatch(slotPatches[slot].get());
    updateStoreLocationDisplay();
    if (knobFloaterWindow)
      knobFloaterWindow->setPatch(slotPatches[slot].get());
    if (patchNotesFloaterWindow)
      patchNotesFloaterWindow->setPatch(slotPatches[slot].get());
    refreshSnapshotUi();
    updateDspLoadDisplay();
    // The bar names the patch on screen. A patch from disk used to leave the name of the
    // last one the synth sent, and whatever error the synth had last reported (#113).
    const bool linked = synthHub.isConnectedSlot(slot);
    mainLayout->getStatusBar().setConnectionStatus(
        linked ? "Connected - " + slotPatches[slot]->getName()
               : juce::String("Slot ") + SynthSlot::label(slot) + " - " + slotPatches[slot]->getName(),
        linked);
  }

  mainLayout->getSlotBar().setSlotName(slot, slotPatches[slot]->getName());
  // Synced when we just uploaded it; otherwise it lives in the editor only.
  setSlotLocal(slot, !synthHub.isConnectedSlot(slot));
  mainLayout->getStatusBar().showMessage(
      (sourceFile.existsAsFile() ? "Loaded: " + sourceFile.getFileName()
                                 : "New patch: " + slotPatches[slot]->getName()),
      3000);
  return true;
}

bool MainComponent::createEmptyPatchInSlot(int slot, const juce::String& name,
                                           bool activate, juce::String& error) {
  auto patch = std::make_unique<Patch>();
  if (name.isNotEmpty())
    patch->setName(name);
  return replacePatchInSlot(slot, std::move(patch), {}, activate, false, error);
}

bool MainComponent::loadPatchFileIntoSlot(int slot, const juce::File& file,
                                          bool activate, juce::String& error) {
  if (!file.existsAsFile()) {
    error = "Patch file does not exist: " + file.getFullPathName();
    return false;
  }
  if (!file.hasFileExtension(".pch")) {
    error = "Patch file must have a .pch extension";
    return false;
  }

  PchFileIO io(moduleDescs);
  auto patch = io.readFile(file);
  if (!patch) {
    error = "Failed to parse patch: " + file.getFullPathName();
    return false;
  }
  return replacePatchInSlot(slot, std::move(patch), file, activate, true, error);
}

void MainComponent::prepareSlotModuleDeletion(int slot) {
  if (slot >= 0 && slot < numSlots)
    canvasFor(slot).clearModuleSelection();
  if (slot == activeSlot)
    mainLayout->getInspector().clearModule();
}

void MainComponent::newPatch() {
  stopInterpolation("new patch");

  // CRITICAL: Destroy synchronizer BEFORE replacing patch
  currentSynchronizer().reset();
  // setPatch(nullptr) and not clearModule(): clearModule leaves the assignments
  // list holding the patch replaced below.
  mainLayout->getInspector().setPatch(nullptr);
  if (knobFloaterWindow)
    knobFloaterWindow->setPatch(nullptr);
  if (patchNotesFloaterWindow)
    patchNotesFloaterWindow->setPatch(nullptr);

  // Anything the outgoing patch had goes to the library first; the new one gets
  // an entry of its own rather than being matched against other empty patches.
  flushExtras(activeSlot);

  currentPatch() = std::make_unique<Patch>();
  ++slotPatchGeneration[activeSlot];
  currentPatch()->extrasId = PatchExtrasStore::newId();
  currentPatchFile() = juce::File();
  clearSnapshots(activeSlot);
  bindExtrasFromPatch(activeSlot);
  canvasFor(activeSlot).setPatch(currentPatch().get(), &moduleDescs, &themeData);
  mainLayout->getPatchArea().getView(activeSlot).setPatchTitle(currentPatch()->getName());
  mainLayout->getHeaderBar().setPatch(currentPatch().get());
  mainLayout->getInspector().setPatch(currentPatch().get());
  if (knobFloaterWindow)
    knobFloaterWindow->setPatch(currentPatch().get());
  if (patchNotesFloaterWindow)
    patchNotesFloaterWindow->setPatch(currentPatch().get());
  slotFileContent[activeSlot] = {};
  forgetBankLocation(activeSlot);
  updateStoreLocationDisplay();
  mainLayout->getSlotBar().setSlotName(activeSlot, currentPatch()->getName());
  mainLayout->getStatusBar().setConnectionStatus("New Patch", false);
  updateDspLoadDisplay();

  if (synthHub.isConnectedSlot(activeSlot)) {
    // Upload empty patch to synth so it resets too
    synthHub.uploadPatch(activeSlot, *currentPatch());
    currentSynchronizer() = std::make_unique<PatchSynchronizer>(*currentPatch(), synthHub.forSlot(activeSlot), SynthHub::local(activeSlot));
  }
  setSlotLocal(activeSlot, !synthHub.isConnectedSlot(activeSlot));

  undoManager().clearUndoHistory();
  rebuildUndoContext(activeSlot);
}


void MainComponent::openPatch() {
  auto startFolder = editorOptions.getPatchesFolder();
  auto chooser = std::make_shared<juce::FileChooser>(
      "Open Patch", startFolder.exists() ? startFolder : juce::File(), "*.pch");

  chooser->launchAsync(
      juce::FileBrowserComponent::openMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this, chooser](const juce::FileChooser &fc) {
        auto result = fc.getResult();
        if (result.existsAsFile())
          openPatchFileWithChooser(result);
      });
}

// Ctrl+S saves the slot the keystroke came from, never "the" slot: with more
// than one canvas on screen there is no such thing (issue #22). The File menu
// passes activeSlot, which is what it means by "the current patch".
void MainComponent::saveSlotPatch(int slot) {
  if (slot < 0 || slot >= numSlots || slotPatches[slot] == nullptr) return;
  if (slotPatchFiles[slot].existsAsFile()) {
    bool ok = saveSlotPatchToFile(slot, slotPatchFiles[slot]);
    mainLayout->getStatusBar().showMessage(
        ok ? "Saved: " + slotPatchFiles[slot].getFileName()
           : "ERROR: Failed to save: " + slotPatchFiles[slot].getFileName(),
        ok ? 3000 : 5000);
  } else {
    saveSlotPatchAs(slot);
  }
}

// What the Save dialog should open with typed in. A patch that has a file of
// its own suggests that file; every other one suggests its own patch name, so
// a patch pulled off the synth arrives at the dialog already called what the
// synth calls it instead of leaving the name field blank.
juce::File MainComponent::suggestedSaveFileForSlot(int slot, const juce::File& folder) const {
  if (slotPatchFiles[slot].existsAsFile()) return slotPatchFiles[slot];

  auto dir = folder.isDirectory()
                 ? folder
                 : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);

  auto name = juce::File::createLegalFileName(slotPatches[slot]->getName().trim());
  if (name.isEmpty()) return dir;

  // Appended, not withFileExtension(): a patch name is free to hold a dot and
  // "Bass.2" must not be saved as "Bass.pch".
  if (!name.endsWithIgnoreCase(".pch")) name << ".pch";
  return dir.getChildFile(name);
}

void MainComponent::saveSlotPatchAs(int slot) {
  if (slot < 0 || slot >= numSlots || slotPatches[slot] == nullptr) return;

  auto startFolder = editorOptions.getUserPatchesFolder();
  auto chooser = std::make_shared<juce::FileChooser>(
      "Save Patch As", suggestedSaveFileForSlot(slot, startFolder), "*.pch");

  chooser->launchAsync(
      juce::FileBrowserComponent::saveMode |
          juce::FileBrowserComponent::canSelectFiles,
      [this, chooser, slot](const juce::FileChooser &fc) {
        auto result = fc.getResult();
        if (result == juce::File()) return;
        auto file = result.hasFileExtension(".pch") ? result
                                                     : result.withFileExtension("pch");
        bool ok = saveSlotPatchToFile(slot, file);
        if (ok) {
          slotPatchFiles[slot] = file;
          slotFileContent[slot] = slotContent(slot);
        }
        mainLayout->getStatusBar().showMessage(
            ok ? "Saved: " + file.getFileName()
               : "ERROR: Failed to save: " + file.getFileName(),
            ok ? 3000 : 5000);
      });
}

void MainComponent::loadPatchFromFile(const juce::File &file, int targetSlot, bool localOnly) {
  PchFileIO io(moduleDescs);
  auto patch = io.readFile(file);

  if (patch == nullptr) {
    mainLayout->getStatusBar().showMessage("ERROR: Failed to load: " + file.getFileName(), 5000);
    return;
  }

  // Route the load to the chosen destination tab (issue #21). Done only after a
  // successful read so a bad file never yanks you to another slot.
  if (targetSlot >= 0 && targetSlot < numSlots && targetSlot != activeSlot)
    switchToSlot(targetSlot);

  std::cout << "===== LOAD PATCH: slot=" << SynthSlot::label(activeSlot)
            << (localOnly ? " (LOCAL)" : "")
            << " source=file \"" << file.getFileName() << "\" =====" << std::endl;

  stopInterpolation("disk patch load");

  // A dialog's name still on the synth's display goes back to what it was while the slot is linked.
  if (synthCaptionSlot == activeSlot)
    clearSynthCaption();

  // CRITICAL: Destroy synchronizer BEFORE replacing patch
  currentSynchronizer().reset();
  // Clear inspector before replacing patch — it points into the old patch, and
  // setPatch(nullptr) is what drops the assignments list's copy of that pointer
  // as well; clearModule() re-arms the list with it instead.
  mainLayout->getInspector().setPatch(nullptr);
  if (knobFloaterWindow)
    knobFloaterWindow->setPatch(nullptr);
  if (patchNotesFloaterWindow)
    patchNotesFloaterWindow->setPatch(nullptr);

  currentPatch() = std::move(patch);
  ++slotPatchGeneration[activeSlot];
  currentPatchFile() = file;
  forgetBankLocation(activeSlot);   // or Quick Store would write this one over the last one's
  clearSnapshots(activeSlot);

  // Load variations sidecar if present (keeps the .pch itself 100% standard)
  if (loadVarFile(variations[activeSlot], file.withFileExtension("var"))) {
    refreshSnapshotUi();
    resetMorphAB();   // the A-B Snapshot saved with it (#119)
    for (auto& [sec, modIdx] : variations[activeSlot].mutationExcluded)
      if (auto* mod = currentPatch()->getContainer(sec).getModuleByIndex(modIdx))
        mod->setExcludedFromMutation(true);
    std::cout << "[VAR] Loaded variations sidecar: "
              << file.withFileExtension("var").getFileName() << std::endl;
  }
  canvasFor(activeSlot).setPatch(currentPatch().get(), &moduleDescs, &themeData);
  mainLayout->getPatchArea().getView(activeSlot).setPatchTitle(currentPatch()->getName());
  mainLayout->getHeaderBar().setPatch(currentPatch().get());
  mainLayout->getInspector().setPatch(currentPatch().get());
  if (knobFloaterWindow)
    knobFloaterWindow->setPatch(currentPatch().get());
  if (patchNotesFloaterWindow)
    patchNotesFloaterWindow->setPatch(currentPatch().get());
  mainLayout->getSlotBar().setSlotName(activeSlot, currentPatch()->getName());
  updateStoreLocationDisplay();
  mainLayout->getStatusBar().showMessage("Loaded: " + file.getFileName(), 3000);
  updateDspLoadDisplay();

  // Local load (issue #21): keep the patch in the editor only — no upload, no
  // synchronizer that would push edits onto a synth slot holding a different
  // patch. Mark the slot LOCAL so the divergence from the synth is visible.
  if (!localOnly && synthHub.isConnectedSlot(activeSlot)) {
    // Send loaded patch to synth so it plays immediately. Must be activeSlot
    // (the tab that just received this file), not getCurrentSlot() (whatever
    // slot happens to have hardware focus) — those can differ since slot
    // switching stopped forcing hardware focus to follow every tab change;
    // uploading to the wrong one silently overwrote an unrelated slot while
    // the synchronizer below stayed correctly bound to activeSlot (found in
    // code review).
    int slot = activeSlot;
    synthHub.selectSlot(slot);
    std::cout << "[FILE] Focusing synth slot " << slot << " before disk patch upload" << std::endl;
    mainLayout->getStatusBar().showMessage(
        "Uploading " + file.getFileName() + " to synth...", 0);

    juce::Component::SafePointer<MainComponent> safeThis(this);
    synthHub.setUploadCompleteCallback(slot, [safeThis, slot, fileName = file.getFileName()]() {
      if (!safeThis)
        return;

      safeThis->synthHub.setUploadCompleteCallback(slot, nullptr);

      juce::String slotName = SynthSlot::valid(slot) ? SynthSlot::label(slot) : juce::String(slot);
      safeThis->mainLayout->getStatusBar().showMessage(
          "Uploaded " + fileName + " to synth slot " + slotName, 3000);
    });

    // Address the destination slot's own patch, never currentPatch(): that
    // follows the focused tab, and 200 ms is long enough to switch tabs. Doing
    // so uploaded whatever you had just switched to into the slot this file was
    // meant for. The generation check drops the upload entirely if the slot's
    // patch was replaced again in the meantime (a second load, or New Patch).
    const int loadGeneration = slotPatchGeneration[slot];
    juce::Timer::callAfterDelay(200, [safeThis, slot, loadGeneration]() {
      if (!safeThis || !safeThis->synthHub.isConnectedSlot(slot))
        return;
      if (!safeThis->slotPatches[slot]
          || safeThis->slotPatchGeneration[slot] != loadGeneration) {
        std::cout << "[FILE] Delayed upload to slot " << slot
                  << " dropped: that slot holds a different patch now" << std::endl;
        return;
      }

      safeThis->synthHub.uploadPatch(slot, *safeThis->slotPatches[slot]);
      std::cout << "[FILE] Uploading loaded patch to synth slot " << slot << std::endl;
    });

    currentSynchronizer() = std::make_unique<PatchSynchronizer>(*currentPatch(), synthHub.forSlot(activeSlot), SynthHub::local(activeSlot));
    std::cout << "[SYNC] Patch synchronizer enabled after file load" << std::endl;
  }

  setSlotLocal(activeSlot, localOnly || !synthHub.isConnectedSlot(activeSlot));
  slotFileContent[activeSlot] = slotContent(activeSlot);

  undoManager().clearUndoHistory();
  rebuildUndoContext(activeSlot);
}

// Show the slot chooser (issue #21), then load into the chosen destination.
// Used by every user-initiated open (File > Open and both preset browsers).
void MainComponent::openPatchFileWithChooser(const juce::File &file, std::function<void()> onDone) {
  // Turned off in the editor options: every open goes to the slot on screen,
  // uploaded like any other, with no question asked (issue #59).
  // A Micro Modular has the one slot, so there is nothing to choose either (issue #117).
  if (!editorOptions.askSlotOnOpen || synthHub.active().slotCount() == 1) {
    loadPatchFromFile(file, activeSlot, /*localOnly=*/false);
    if (onDone) onDone();
    return;
  }

  // The four slots of the synth on screen. The dialog speaks 0-3 and the
  // editor's slots are global (synth * 4 + slot): filling it with all of them
  // wrote past the array and closed the editor on every open.
  const int synth = SynthSlot::synthOf(activeSlot);
  std::array<juce::String, 4> names;
  for (int i = 0; i < kSlotsPerSynth; ++i) {
    const int slot = SynthSlot::global(synth, i);
    names[static_cast<size_t>(i)] =
        slotPatches[slot] ? slotPatches[slot]->getName() : juce::String();
  }

  juce::Component::SafePointer<MainComponent> safeThis(this);
  SlotSelectDialog::show(
      this, "Open \"" + file.getFileNameWithoutExtension() + "\" into...",
      names, synth, SynthSlot::localOf(activeSlot),
      [safeThis, file, synth, onDone](const SlotSelectDialog::Result &r) {
        if (!safeThis)
          return;
        if (r.confirmed)
          safeThis->loadPatchFromFile(file, SynthSlot::global(synth, r.slot), r.local);
        if (onDone) onDone();
      });
}

// --- Files dropped on the window, or opened from the Dock / Finder ---------
//
// Every patch goes through openPatchFileWithChooser, File > Open's own path:
// the slot chooser when it is on, the slot on screen when it is off. Several
// patches are opened one after the other, each chooser coming up only once the
// one before it is answered. Without a chooser they would all land in the same
// slot, each overwriting (and re-uploading over) the one before, so only the
// first is opened and the status bar says so. A slot set goes to loadSlotSet,
// File > Open Slot Set's path.

bool MainComponent::isInterestedInFileDrag(const juce::StringArray& files) {
  return !FileDrop::plan(files).isEmpty();
}

void MainComponent::fileDragEnter(const juce::StringArray&, int, int) {
  fileDragHover = true;
  repaint();
}

void MainComponent::fileDragExit(const juce::StringArray&) {
  fileDragHover = false;
  repaint();
}

void MainComponent::filesDropped(const juce::StringArray& files, int, int) {
  fileDragHover = false;
  repaint();
  openFiles(files);
}

void MainComponent::paintOverChildren(juce::Graphics& g) {
  if (!fileDragHover) return;
  // A quiet frame round the whole editor in the theme's accent: the drop goes
  // wherever File > Open would put it, not to the pane under the pointer.
  const auto accent = AppTheme::palette().accentActive;
  const auto area = getLocalBounds().toFloat().reduced(2.0f);
  g.setColour(accent.withAlpha(0.06f));
  g.fillRoundedRectangle(area, 6.0f);
  g.setColour(accent.withAlpha(0.8f));
  g.drawRoundedRectangle(area, 6.0f, 2.0f);
}

void MainComponent::openFiles(const juce::StringArray& paths) {
  juce::StringArray existing;
  for (const auto& p : paths)
    if (juce::File::isAbsolutePath(p) && juce::File(p).existsAsFile())
      existing.add(p);

  const auto plan = FileDrop::plan(existing);
  if (plan.isEmpty()) {
    if (!paths.isEmpty())
      mainLayout->getStatusBar().showMessage("Nothing to open: NME opens .pch patches and .nmset slot sets", 4000);
    return;
  }

  if (plan.slotSet.isNotEmpty()) {
    loadSlotSet(juce::File(plan.slotSet));
    if (plan.ignored > 0)
      mainLayout->getStatusBar().showMessage(
          "Opened the slot set; " + juce::String(plan.ignored) + " other file(s) left out", 4000);
    return;
  }

  const bool chooser = editorOptions.askSlotOnOpen && synthHub.active().slotCount() > 1;
  if (!chooser && plan.patches.size() > 1) {
    openPatchFileWithChooser(juce::File(plan.patches[0]));
    mainLayout->getStatusBar().showMessage(
        "Opened " + juce::File(plan.patches[0]).getFileName() + ": with no slot chooser the other "
            + juce::String(plan.patches.size() - 1) + " would all go to the same slot",
        5000);
    return;
  }

  droppedPatchQueue.addArray(plan.patches);
  if (!droppedPatchOpening)
    openNextDroppedPatch();
}

void MainComponent::openNextDroppedPatch() {
  if (droppedPatchQueue.isEmpty()) {
    droppedPatchOpening = false;
    return;
  }
  droppedPatchOpening = true;
  const juce::File file(droppedPatchQueue[0]);
  droppedPatchQueue.remove(0);
  juce::Component::SafePointer<MainComponent> safeThis(this);
  // The next one after the message queue: the chooser that answered is still
  // closing when this runs, and the next one must come up over it, focused.
  openPatchFileWithChooser(file, [safeThis] {
    juce::MessageManager::callAsync([safeThis] {
      if (safeThis) safeThis->openNextDroppedPatch();
    });
  });
}

// A slot's editor patch has diverged from (local) or rejoined (synced) the synth.
void MainComponent::setSlotLocal(int slot, bool local) {
  if (slot < 0 || slot >= numSlots)
    return;
  slotIsLocal[slot] = local;
  synthHub.forSlot(slot).setSlotDetached(SynthHub::local(slot), local);
  mainLayout->getSlotBar().setSlotLocal(slot, local);
  mainLayout->getPatchArea().getView(slot).setLocal(local);
}

void MainComponent::linkSlotToSynth(int slot) {
  if (slot < 0 || slot >= numSlots || slotPatches[slot] == nullptr || !slotIsLocal[slot])
    return;
  slotSynchronizers[slot] = std::make_unique<PatchSynchronizer>(
      *slotPatches[slot], synthHub.forSlot(slot), SynthHub::local(slot));
  setSlotLocal(slot, false);   // a failed upload makes it LOCAL again (setUploadFailedCallback)
}

void MainComponent::forgetBankLocation(int slot) {
  synthHub.clearSlotBankLocation(slot);
  slotBankCandidates[slot].clear();
  slotPatchFromSynth[slot] = false;
}

// Fetch a patch out of the synth's banks into one slot. Double-clicking in the
// browser aims at the active slot; the right-click menu names one, which is what
// makes four sub-windows worth having.
void MainComponent::loadBankPatchIntoSlot(int section, int position, int slot) {
  if (slot < 0 || slot >= numSlots)
    return;

  // The bank positions on screen are the active synth's. Loading them into a slot
  // of another synth would fetch whatever that synth keeps at the same position.
  if (SynthSlot::synthOf(slot) != synthHub.activeSynth()) {
    mainLayout->getStatusBar().showMessage(
        "The browser lists the bank of synth " + juce::String(synthHub.activeSynth() + 1)
            + ": switch to synth " + juce::String(SynthSlot::synthOf(slot) + 1) + " to load from its bank", 4000);
    return;
  }

  pendingBrowserLoadSlot = slot;

  // Show the destination, so the patch does not arrive somewhere off screen.
  // notifySynth is false deliberately: loadPatchFromBank carries the slot in its
  // SysEx envelope, so moving hardware focus first is unnecessary and only adds
  // competing ACKs to a fetch that is already in flight.
  switchToSlot(slot, /*notifySynth=*/false);

  std::cout << "[MAIN] Loading patch from browser: section=" << section
            << " pos=" << position
            << " targetSlot=" << SynthSlot::label(slot)
            << std::endl;

  synthHub.loadPatchFromBank(section, position, slot);
  updateStoreLocationDisplay();
  mainLayout->getPatchBrowser().setLoadedPatch(section, position);
}

void MainComponent::storePatchToBank() {
  if (!synthHub.active().isConnected()) {
    juce::AlertWindow::showMessageBoxAsync(
        juce::MessageBoxIconType::WarningIcon,
        "Not Connected",
        "Please connect to the Nord Modular first.");
    return;
  }
  if (currentPatch() == nullptr) {
    juce::AlertWindow::showMessageBoxAsync(
        juce::MessageBoxIconType::WarningIcon,
        "No Patch",
        "Please load a patch first.");
    return;
  }
  if (!synthHub.active().isPatchListLoaded()) {
    juce::AlertWindow::showMessageBoxAsync(
        juce::MessageBoxIconType::WarningIcon,
        "Patch List Not Loaded",
        "Please wait for the patch list to finish loading.");
    return;
  }

  int slot = activeSlot;
  juce::Component::SafePointer<MainComponent> safeThis(this);

  // Open on the patch's own location, so storing it back where it came from is
  // just OK instead of hunting through nine banks of 99 every time.
  int initialSection = synthHub.getSlotBankSection(slot);
  int initialPosition = synthHub.getSlotBankPosition(slot);
  // No certain location, but positions with this patch's name: open on the
  // first of them, which beats bank 1 position 1 by a mile.
  if (initialSection < 0 && !slotBankCandidates[slot].empty()) {
    initialSection = slotBankCandidates[slot].front().first;
    initialPosition = slotBankCandidates[slot].front().second;
  }

  // The dialog speaks of the synth's own four slots (A-D); the slot it hands back is one
  // of those, and belongs to the synth the store was opened on. Taken as a global slot it
  // reached the first synth, whichever one the user was working on.
  const int synth = SynthSlot::synthOf(slot);
  PatchLocationDialog::show(this, "Store Patch to Bank",
    synthHub.active().getPatchList(), true, SynthSlot::localOf(slot),
    [safeThis, synth](const PatchLocationDialog::Result& result) {
      if (safeThis == nullptr || !result.confirmed) return;
      safeThis->storeAndReport(SynthSlot::global(synth, result.slot), result.section,
                               result.position);
    },
    initialSection, initialPosition, synthHub.active().bankCount());
}

void MainComponent::quickStoreToBank() {
  if (!synthHub.active().isConnected() || currentPatch() == nullptr)
    return;

  const int section = synthHub.getSlotBankSection(activeSlot);
  const int position = synthHub.getSlotBankPosition(activeSlot);

  // Nothing certain to overwrite: a new patch, one opened from a file, or one
  // the synth loaded from its front panel without saying from where. Ask.
  if (section < 0 || position < 0) {
    const auto& candidates = slotBankCandidates[activeSlot];
    if (!candidates.empty()) {
      juce::StringArray places;
      for (const auto& c : candidates)
        places.add(juce::String((c.first + 1) * 100 + c.second + 1));
      mainLayout->getStatusBar().showMessage(
          "\"" + currentPatch()->getName() + "\" is in " + juce::String(places.size())
          + " bank positions (" + places.joinIntoString(", ") + ") - pick one", 6000);
    }
    storePatchToBank();
    return;
  }

  storeAndReport(activeSlot, section, position);
}

// The editor's slot is not always what the synth's working slot holds (a new patch, one
// opened from a file), and a Store writes the working slot. So the patch goes up first,
// as the MCP store does, and the Store follows once the synth has taken it.
void MainComponent::storeAndReport(int slot, int section, int position) {
  juce::String error;
  if (!storeSlotPatchToBank(slot, section, position, error))
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                                           "Store failed", error);
}

void MainComponent::sendStoreToBank(int slot, int section, int position) {
  if (slot < 0 || slot >= numSlots || section < 0 || position < 0)
    return;

  const int location = (section + 1) * 100 + position + 1;
  juce::Component::SafePointer<MainComponent> safeThis(this);
  const auto name = slotPatches[slot] != nullptr ? slotPatches[slot]->getName().toStdString()
                                                  : std::string();

  // The synth answers a Store with the position and name it now holds there; only that
  // answer says the patch is in flash (the original editor waits for it too). It is asked
  // for before the Store goes out, so a quick answer is not missed.
  synthHub.forSlot(slot).expectStoreConfirmation(section, position,
      [safeThis, slot, section, position, location, name, generation = slotPatchGeneration[slot]](bool confirmed) {
        if (safeThis == nullptr) return;
        auto* self = safeThis.getComponent();
        if (confirmed) {
          // The patch lives here now, which is what the next store offers by default,
          // and the shortlist of same-named positions stops mattering.
          // Unless the slot has been given another patch since.
          if (self->slotPatchGeneration[slot] == generation) {
            self->synthHub.setSlotBankLocation(slot, section, position);
            self->slotBankCandidates[slot].clear();
          }
          self->synthHub.forSlot(slot).setPatchListName(section, position, name);
          if (slot == self->activeSlot)
            self->updateStoreLocationDisplay();
          if (SynthSlot::synthOf(slot) == self->synthHub.activeSynth()) {
            self->mainLayout->getPatchBrowser().setPatchList(self->synthHub.active().getPatchList());
            self->mainLayout->getPatchBrowser().setLoadedPatch(section, position);
          }
          self->mainLayout->getStatusBar().showMessage(
              "Stored slot " + SynthSlot::label(slot) + " to bank location "
              + juce::String(location) + " (the synth confirmed it)", 3000);
        } else {
          self->mainLayout->getStatusBar().showMessage(
              "Bank location " + juce::String(location)
              + " was NOT confirmed by the synth - reading the bank again", 8000);
        }
        std::cout << "[STORE] Slot " << SynthSlot::label(slot).toStdString()
                  << " -> bank location " << location
                  << (confirmed ? " confirmed" : " NOT confirmed") << std::endl;

        // Whatever the answer, the list is read again from the synth: what it says is
        // the truth, and the name written above is only what we expect to find.
        juce::Timer::callAfterDelay(300, [safeThis, slot]() {
          if (safeThis != nullptr && safeThis->synthHub.forSlot(slot).isConnected())
            safeThis->synthHub.forSlot(slot).requestPatchList();
        });
      });

  StorePatchMessage msg(SynthHub::local(slot), section, position);
  // Through the ACK queue, like ConnectionManager::storeLoadedSlotToBank. Sent
  // raw, a store fired straight off an upload's last ACK could reach a synth
  // still busy with that upload and be dropped without a word: of four stores
  // in a row on 2026-09-13, one never reached the bank.
  synthHub.sendAckedSysEx(slot, msg.toSysEx(SynthHub::local(slot)));
}

void MainComponent::inferSlotBankLocation(int slot) {
  if (slot < 0 || slot >= numSlots || slotPatches[slot] == nullptr)
    return;
  if (!slotPatchFromSynth[slot] || slotIsLocal[slot])
    return;
  if (synthHub.getSlotBankSection(slot) >= 0)
    return;  // the synth already told us, and it is the better answer

  const auto name = slotPatches[slot]->getName();
  auto matches = synthHub.forSlot(slot).findPatchLocations(name);
  slotBankCandidates[slot] = matches;

  if (matches.size() != 1) {
    std::cout << "[STORE] Slot " << SynthSlot::label(slot).toStdString() << " patch \""
              << name.toStdString() << "\": "
              << (synthHub.forSlot(slot).isPatchListLoaded()
                      ? (matches.empty()
                             ? std::string("no bank position carries that name")
                             : "the name is in " + std::to_string(matches.size())
                                   + " bank positions, asking rather than guessing")
                      : std::string("bank list not loaded yet"))
              << std::endl;
    if (slot == activeSlot)
      updateStoreLocationDisplay();
    return;
  }

  synthHub.setSlotBankLocation(slot, matches[0].first, matches[0].second);
  slotBankCandidates[slot].clear();
  std::cout << "[STORE] Slot " << SynthSlot::label(slot).toStdString() << " patch \""
            << name.toStdString() << "\" matched bank location "
            << ((matches[0].first + 1) * 100 + matches[0].second + 1) << std::endl;
  if (slot == activeSlot)
    updateStoreLocationDisplay();
}

void MainComponent::updateStoreLocationDisplay() {
  auto& headerBar = mainLayout->getHeaderBar();
  headerBar.setStoreEnabled(synthHub.active().isConnected());
  headerBar.setCurrentLocation(synthHub.getSlotBankSection(activeSlot),
                               synthHub.getSlotBankPosition(activeSlot));
  headerBar.setStoreUncertain(!slotBankCandidates[activeSlot].empty());
  // Same moments (connecting, changing slot or synth): the inspector's miniature of the knob
  // panel follows the model of the synth being edited (issue #111).
  const auto model = synthHub.active().connectedModel();
  KnobMenu::panelKnobs = IAmMessage::knobsOf(model);
  mainLayout->getInspector().setSynthModel(model);
}

bool MainComponent::storeSlotPatchToBank(int slot, int bankSection, int position,
                                         juce::String &error) {
  if (slot < 0 || slot >= numSlots || slotPatches[slot] == nullptr) {
    error = "No patch loaded in slot " + juce::String(slot);
    return false;
  }
  if (!synthHub.isConnectedSlot(slot)) {
    error = "Not connected to a Nord Modular";
    return false;
  }
  if (!synthHub.forSlot(slot).isPatchListLoaded()) {
    error = "Patch list not loaded yet";
    return false;
  }
  const int banks = synthHub.forSlot(slot).bankCount();
  if (bankSection < 0 || bankSection >= banks || position < 0 || position > 98) {
    error = banks == 1 ? "the Micro Modular has bank 1 only; position must be 1-99"
                       : "bank must be 1-9 and position 1-99";
    return false;
  }

  // A patch this synth's OS cannot take (G1-Mods modules without the G1-Mods OS) is refused
  // before anything is armed: the store waits on the upload's ACK, and a refused upload left
  // it waiting for the next one, whatever patch that turned out to be.
  if (const auto refused = synthHub.forSlot(slot).modulesRefused(*slotPatches[slot]);
      !refused.isEmpty()) {
    error = "This synth cannot take " + refused.joinIntoString(", ") + ": it needs an OS with G1-Mods";
    return false;
  }

  // Upload the editor patch to the synth slot first so the bank stores exactly
  // this patch, then send the store once the synth ACKs the upload.
  juce::Component::SafePointer<MainComponent> safeThis(this);
  synthHub.setUploadCompleteCallback(slot,
      [safeThis, slot, bankSection, position]() {
        if (!safeThis) return;
        safeThis->synthHub.setUploadCompleteCallback(slot, nullptr);
        safeThis->sendStoreToBank(slot, bankSection, position);
      });
  synthHub.uploadPatch(slot, *slotPatches[slot]);
  linkSlotToSynth(slot);   // the synth's slot holds this patch now
  return true;
}

bool MainComponent::saveSlotPatchToFile(int slot, const juce::File &file) {
  if (slot < 0 || slot >= numSlots || slotPatches[slot] == nullptr)
    return false;

  PchFileIO io(moduleDescs);
  if (!io.writeFile(*slotPatches[slot], file))
    return false;
  if (file == slotPatchFiles[slot])   // a copy elsewhere (a project's, the MCP's) leaves the file as it was
    slotFileContent[slot] = slotContent(slot);

  auto& vars = variations[slot];
  vars.mutationExcluded.clear();
  for (int sec : {0, 1})
    for (auto& mod : slotPatches[slot]->getContainer(sec).getModules())
      if (mod && mod->isExcludedFromMutation())
        vars.mutationExcluded.emplace_back(sec, mod->getContainerIndex());
  const auto varFile = file.withFileExtension("var");
  if (vars.anyFilled() || !vars.mutationExcluded.empty() || vars.hasMorphAB())
    saveVarFile(vars, varFile);
  else if (varFile.existsAsFile())
    // Overwriting a patch that had snapshots with one that has none: the old sidecar would
    // come back with the file and drive modules that are not the ones it captured.
    varFile.deleteFile();

  return true;
}

void MainComponent::showPatchSettingsDialog() {
  if (patchSettingsDialog != nullptr) { patchSettingsDialog->dismiss(); return; }
  if (currentPatch() == nullptr)
    return;

  // Bind the dialog to the patch it was opened on. Reading currentPatch() when
  // it closes would apply the settings to whatever tab has focus by then, and
  // uploading to getCurrentSlot() would send them to whichever slot the synth
  // is looking at, which is not necessarily this one (same mismatch as the
  // delayed upload in loadPatchFromFile).
  const int slot = activeSlot;
  const int settingsGeneration = slotPatchGeneration[slot];

  auto* patchSettings =
      PatchSettingsDialog::show(this, currentPatch()->getHeader(),
      [this, slot, settingsGeneration](const PatchSettingsDialog::Result& r)
      {
        if (slotPatches[slot] == nullptr
            || slotPatchGeneration[slot] != settingsGeneration)
          return;  // that patch is gone; the settings no longer belong anywhere

        auto& h = slotPatches[slot]->getHeader();
        h.voices = r.voices;
        h.velRangeMin = r.velRangeMin;
        h.velRangeMax = r.velRangeMax;
        h.keyRangeMin = r.keyRangeMin;
        h.keyRangeMax = r.keyRangeMax;
        h.pedalMode = r.pedalMode;
        h.bendRange = r.bendRange;
        h.portamento = r.portamento;
        h.portamentoTime = r.portamentoTime;
        h.octaveShift = r.octaveShift;
        h.voiceRetriggerPoly = r.voiceRetriggerPoly ? 1 : 0;
        h.voiceRetriggerCommon = r.voiceRetriggerCommon ? 1 : 0;

        mainLayout->getHeaderBar().repaint();
        mainLayout->getStatusBar().showMessage("Patch settings updated", 2000);

        // Upload full patch to synth if connected
        if (synthHub.isConnectedSlot(slot) && !slotIsLocal[slot])
          synthHub.uploadPatch(slot, *slotPatches[slot]);
      });
  patchSettingsDialog = dynamic_cast<PatchSettingsDialog*>(patchSettings);
  announceDialogOnSynth(patchSettings);
}

void MainComponent::showSynthSettingsDialog() {
  if (synthSettingsDialog != nullptr) { synthSettingsDialog->dismiss(); return; }
  if (synthHub.active().isConnected())
  {
    pendingSynthSettingsDialogOpen = true;
    synthHub.active().requestSynthSettings();
    mainLayout->getStatusBar().showMessage("Requesting synth settings...", 1200);

    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::Timer::callAfterDelay(2500, [safeThis]() {
      if (safeThis != nullptr && safeThis->pendingSynthSettingsDialogOpen)
      {
        safeThis->pendingSynthSettingsDialogOpen = false;
        safeThis->openSynthSettingsDialog();
      }
    });
    return;
  }

  openSynthSettingsDialog();
}

void MainComponent::openSynthSettingsDialog() {
  // Bound to the synth it was opened on, whichever one is being edited when it closes.
  const int synth = synthHub.activeSynth();
  synthSettingsDialog = SynthSettingsDialog::show(this, activeState().settings,
      [this, synth](const SynthSettings& s)
      {
        synthState[static_cast<size_t>(synth)].settings = s;
        if (synth == synthHub.activeSynth())
          mainLayout->getHeaderBar().setSynthName(juce::String(s.name));
        setSynthDisplayName(synth, juce::String(s.name));
        mainLayout->getStatusBar().showMessage("Synth settings updated", 2000);
        if (synthHub.synth(synth).isConnected())
          synthHub.synth(synth).sendSynthSettings(s);
      });
  announceDialogOnSynth(synthSettingsDialog);
}

void MainComponent::showMidiSettingsDialog() {
  // Open already: the button (or Ctrl+M) closes it instead of opening a second one
  if (midiSettingsDialog != nullptr) { midiSettingsDialog->dismiss(); return; }
  MidiSettingsDialog::Ports ports;
  auto* settings = appProperties.getUserSettings();
  for (int i = 0; i < kMaxSynths; ++i) {
    const auto& st = synthState[static_cast<size_t>(i)];
    auto& p = ports[static_cast<size_t>(i)];
    p.inputId = st.lastInputId;
    p.outputId = st.lastOutputId;
    // Enabled is what the user last asked for; a connected port is certainly enabled.
    p.enabled = synthHub.synth(i).isConnected()
             || (settings != nullptr && settings->getBoolValue(portKey("midiEnabled", i), i == 0));
  }
  midiSettingsDialog = MidiSettingsDialog::show(
      this, ports,
      [this](int port, const MidiSettingsDialog::Port& wanted) {
        if (auto* st = appProperties.getUserSettings()) {
          const auto& had = synthState[static_cast<size_t>(port)];
          const bool wasEnabled = synthHub.synth(port).isConnected()
                               || st->getBoolValue(portKey("midiEnabled", port), port == 0);
          const bool userChange = wanted.enabled != wasEnabled
                               || wanted.inputId != had.lastInputId || wanted.outputId != had.lastOutputId;
          st->setValue(portKey("midiEnabled", port), wanted.enabled);
          // What is changed here by hand is the user's: not switched on or off by the editor
          // again. Apply on a port nobody touched (it only retries an enabled port) leaves a
          // port the editor runs for an emulator as it is.
          if (userChange) {
            st->setValue(portKey("midiAutoOff", port), false);
            st->setValue(portKey("midiAutoPort", port), false);
          }
          st->saveIfNeeded();
        }
        if (!wanted.enabled) {
          if (synthHub.synth(port).isConnected())
            handleDisconnectionRequest(port);
        } else if (wanted.inputId.isNotEmpty() && wanted.outputId.isNotEmpty()) {
          handleConnectionRequest(port, wanted.inputId, wanted.outputId);
        }
      });
  // Each port shows what its connection says right now.
  for (int i = 0; i < kMaxSynths; ++i)
    midiSettingsDialog->setPortStatus(i, synthHub.synth(i).getStatus());
  announceDialogOnSynth(midiSettingsDialog.getComponent());
}

void MainComponent::showEditorOptionsDialog() {
  if (editorOptionsDialog != nullptr) { editorOptionsDialog->dismiss(); return; }
#if NME_MCP_BRIDGE
  McpBridgeStatusKind mcpStatus = McpBridgeStatusKind::Disabled;
  juce::String mcpStatusText = "Disabled";
  if (editorOptions.mcpBridgeEnabled && mcpBridgeServer) {
    if (mcpBridgeServer->isListening()) {
      mcpStatus = McpBridgeStatusKind::Listening;
      mcpStatusText = "Listening on 127.0.0.1:" + juce::String(mcpBridgeServer->getPort());
    } else {
      mcpStatus = McpBridgeStatusKind::Failed;
      mcpStatusText = "Failed to bind port " + juce::String(mcpBridgeServer->getPort());
    }
  }
  juce::String mcpCommand = getMcpBridgeCommand();
#else
  McpBridgeStatusKind mcpStatus = McpBridgeStatusKind::Disabled;
  juce::String mcpStatusText = "Not built with MCP bridge support";
  juce::String mcpCommand;
#endif
  auto* dialog =
      EditorOptionsDialog::show(this, editorOptions, mcpStatus, mcpStatusText, mcpCommand,
                                [this](const EditorOptions& opts) {
        applyEditorOptions(opts);
        // Apply leaves the window open: show it what a theme's render style changed.
        if (editorOptionsDialog != nullptr)
          editorOptionsDialog->syncRender(editorOptions);
      });
  // Cable opacity is a look, not a number: the canvas follows the slider live
  // and the dialog itself puts the old value back unless OK is what closed it.
  dialog->onCableOpacityPreview = [](float v) {
    PatchCanvas::setCableOpacity(v);
    if (auto* topComp = juce::Desktop::getInstance().getComponent(0))
      topComp->repaint();
  };
  editorOptionsDialog = dialog;
  announceDialogOnSynth(dialog);
}

void MainComponent::applyEditorOptions(const EditorOptions& opts) {
  const auto before = editorOptions;
  editorOptions = opts;
  // What the background checks write is not the dialog's: its copy is from when it opened.
  editorOptions.communityThemesChecked = before.communityThemesChecked;
  editorOptions.communityThemesSeen    = before.communityThemesSeen;
  editorOptions.newVersionChecked      = before.newVersionChecked;
  editorOptions.latestVersion          = before.latestVersion;
  editorOptions.newVersionSeen         = before.newVersionSeen;
  // A theme picked in the dialog brings its render style, unless the dialog's own
  // render options were changed too: then those are what the user asked for.
  if (opts.uiThemeIndex != before.uiThemeIndex && opts.renderStyle() == before.renderStyle())
    editorOptions.setRenderStyle(ThemeRegistry::switchRender(
        before.renderStyle(), editorOptions.renderBeforeTheme, ThemeRegistry::get(opts.uiThemeIndex).render));
  auto libraryOk = editorOptions.ensureLibraryFolders();
  if (opts.presetLibraryRoot != before.presetLibraryRoot && opts.presetLibraryRoot != juce::File())
    NordLibrary::choose(opts.presetLibraryRoot);
  editorOptions.save(appProperties.getUserSettings());
  // Pointing the library somewhere else moves where presets are read and written.
  modulePresets.setFolder(presetsFolder());
  refreshInspectorPresets();
  applyInterfaceScale(opts.uiScale);
  PatchCanvas::setCableStyle   (static_cast<int>(opts.cableStyle));
  KnobDrag::setMode           (static_cast<int>(opts.knobControl));
  PatchCanvas::setAutoUpload   (opts.autoUpload);
  PatchCanvas::setCableOpacity (opts.cableOpacity);
  PatchCanvas::setCableDragMode (opts.cableDragMode);
  // Every surface that draws a value reads this, so switching it has to redraw
  // the canvases and the inspector; applyUiTheme below does both.
  ValueFormatters::setPreferNoteNames (opts.seqNoteNames);
  mainLayout->getPatchArea().setAnimated(opts.animateTiling);
  applyUiTheme(editorOptions.uiThemeIndex, false);

  // Synth parameter send speed (Mutator/Random throughput)
  const auto& rates = EditorOptions::sendRates();
  const int ri = juce::jlimit(0, static_cast<int>(rates.size()) - 1, opts.sendRateIndex);
  synthHub.active().setParamSendRate(rates[static_cast<size_t>(ri)].batch,
                                     rates[static_cast<size_t>(ri)].intervalMs);

  if (editorOptions.presetLibraryRoot != juce::File()) {
    if (mainLayout)
      mainLayout->getDiskPresetBrowser().setLibraryRoot(editorOptions.presetLibraryRoot);

    if (libraryOk)
      mainLayout->getStatusBar().showMessage(
          "Preset library: " + editorOptions.presetLibraryRoot.getFullPathName(), 4000);
    else
      mainLayout->getStatusBar().showMessage(
          "ERROR: Could not create Patches/Snippets folders", 5000);
  }

#if NME_MCP_BRIDGE
  setMcpBridgeEnabled(editorOptions.mcpBridgeEnabled);
#endif
}

#if NME_MCP_BRIDGE
void MainComponent::setMcpBridgeEnabled(bool enabled) {
  if (!mcpBridgeServer) return;
  if (enabled && !mcpBridgeServer->isRunning())
    mcpBridgeServer->start();
  else if (!enabled && mcpBridgeServer->isRunning())
    mcpBridgeServer->stop();
}

// The command that registers the bridge with a client. A source checkout's own mcp-bridge/ near
// the executable wins (a developer's build, with its venv); otherwise the copy the editor keeps
// in its data folder, which every package has (#99).
juce::String MainComponent::getMcpBridgeCommand() const {
  const bool windows = (juce::SystemStats::getOperatingSystemType() & juce::SystemStats::Windows) != 0;
  auto dir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
  for (int i = 0; i < 6; ++i) {
    auto serverPy = dir.getChildFile("mcp-bridge").getChildFile("server.py");
    if (serverPy.existsAsFile())
      return BridgeScript::command(serverPy, windows);
    dir = dir.getParentDirectory();
  }
  const auto installed = BridgeScript::folder().getChildFile("server.py");
  return installed.existsAsFile() ? BridgeScript::command(installed, windows) : juce::String();
}
#endif

void MainComponent::applyUiTheme(int index, bool persist) {
  const int n = ThemeRegistry::count();
  index = ((index % n) + n) % n;
  editorOptions.uiThemeIndex = index;
  applyThemeLive(ThemeRegistry::get(index));
  if (persist)
    editorOptions.save(appProperties.getUserSettings());
}

void MainComponent::snapshotMenus(const juce::File& dir, int index)
{
  const auto names = getMenuBarNames();
  dir.createDirectory();
  auto shootWindow = [dir](juce::Component& c, const juce::String& name) {
    const auto img = c.createComponentSnapshot(c.getLocalBounds(), true, juce::jmax(1.0f, juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_SCALE", "1").getFloatValue()));
    juce::FileOutputStream out(dir.getChildFile(name + ".png"));
    if (out.openedOk())
    {
      out.setPosition(0);
      out.truncate();
      juce::PNGImageFormat().writeImageToStream(img, out);
    }
  };

  if (index == 0)
  {
    // A clean start shows the Beta warning: picture it, then take it away so it is not in the menus' way
    auto& desktop = juce::Desktop::getInstance();
    for (int i = desktop.getNumComponents(); --i >= 0;)
      if (auto* c = desktop.getComponent(i); c != nullptr && c->getName() == "beta-warning")
      {
        shootWindow(*c, "dialog-beta");
        c->removeFromDesktop();
        delete c;
      }
  }

  if (index == names.size())
  {
    // The Keyboard Shortcuts window, then on to the rest
    showKeyboardShortcutsDialog();
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::Timer::callAfterDelay(1000, [safeThis, dir, shootWindow, index]() mutable {
      if (!safeThis) return;
      auto& desktop = juce::Desktop::getInstance();
      for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* sd = dynamic_cast<ShortcutsDialog*>(desktop.getComponent(i)))
        {
          shootWindow(*sd, "dialog-shortcuts");
          sd->showGroupForSnapshot(2);
          shootWindow(*sd, "dialog-shortcuts-canvas");
          sd->setFilterForSnapshot("zoom");
          shootWindow(*sd, "dialog-shortcuts-filter");
          // Changing keys (#110): one changed, one listening, then a key someone else has.
          // In memory only: nothing calls onKeysChanged, so the user settings stay as they were.
          sd->setFilterForSnapshot({});
          sd->showGroupForSnapshot(0);
          Shortcuts::setKey(Shortcuts::Action::SaveAs, 0, { 'K', juce::ModifierKeys::commandModifier, false });
          sd->learnForSnapshot(Shortcuts::Action::Save, 0);
          shootWindow(*sd, "dialog-shortcuts-learn");
          sd->keyPressed(juce::KeyPress('o', juce::ModifierKeys::commandModifier, 0));
          shootWindow(*sd, "dialog-shortcuts-swap");
          Shortcuts::resetAllKeys();
          sd->dismiss();
          break;
        }
      juce::Timer::callAfterDelay(250, [safeThis, dir, index]() { if (safeThis) safeThis->snapshotMenus(dir, index + 1); });
    });
    return;
  }
  if (index > names.size() + 1) { saveSnapshotsAndQuit(dir); return; }
  if (index == names.size() + 1)
  {
    // A parameter's right-click menu, built the same way (PatchCanvas::showParameterContextMenu)
    juce::PopupMenu sub;
    sub.addItem(1, "Knob 1", true, true);
    sub.addItem(2, "Knob 2");
    juce::PopupMenu menu;
    menu.addSectionHeader(juce::String("rate") + "\t" + "LFO Filter/Pan");
    menu.addSeparator();
    menu.addItem(10, "Default Value");
    menu.addItem(11, "Lock Parameter");
    menu.addItem(12, "Zero Morph", false);
    menu.addSubMenu("Knob", sub);
    menu.addSubMenu("Morph", sub);
    CcPicker::addTo(menu, 74);
    menu.showMenuAsync(juce::PopupMenu::Options());
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::Timer::callAfterDelay(500, [safeThis, dir, index]() {
      if (!safeThis) return;
      auto* mine = safeThis->getTopLevelComponent();
      auto& desktop = juce::Desktop::getInstance();
      for (int i = desktop.getNumComponents(); --i >= 0;)   // the newest first: the menu, not a floater
        if (auto* c = desktop.getComponent(i); c != nullptr && c != mine && c->isVisible() && c->getWidth() > 40
                                               && c->getName() != "beta-warning")
        {
          const auto img = c->createComponentSnapshot(c->getLocalBounds(), true, 1.0f);
          juce::FileOutputStream out(dir.getChildFile("menu-parameter.png"));
          if (out.openedOk()) { out.setPosition(0); out.truncate(); juce::PNGImageFormat().writeImageToStream(img, out); }
          break;
        }
      juce::PopupMenu::dismissAllActiveMenus();
      juce::Timer::callAfterDelay(250, [safeThis, dir]() { if (safeThis) safeThis->saveSnapshotsAndQuit(dir); });
    });
    return;
  }

  // Open the menu as the bar would, give it a moment to appear, picture the window it opens (the only
  // top-level one besides the editor's own), close it and go on to the next
  getMenuForIndex(index, names[index]).showMenuAsync(juce::PopupMenu::Options());
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Timer::callAfterDelay(500, [safeThis, dir, index, names]() {
    if (!safeThis) return;
    auto* mine = safeThis->getTopLevelComponent();
    auto& desktop = juce::Desktop::getInstance();
    for (int i = desktop.getNumComponents(); --i >= 0;)   // the newest first: the menu, not a floater
      if (auto* c = desktop.getComponent(i); c != nullptr && c != mine && c->isVisible() && c->getWidth() > 40
                                             && c->getName() != "beta-warning")
      {
        const auto img = c->createComponentSnapshot(c->getLocalBounds(), true, juce::jmax(1.0f, juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_SCALE", "1").getFloatValue()));
        juce::FileOutputStream out(dir.getChildFile("menu-" + juce::String(index) + "-" + names[index].retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") + ".png"));
        if (out.openedOk())
        {
          out.setPosition(0);
          out.truncate();
          juce::PNGImageFormat().writeImageToStream(img, out);
        }
        break;
      }
    juce::PopupMenu::dismissAllActiveMenus();
    juce::Timer::callAfterDelay(250, [safeThis, dir, index]() { if (safeThis) safeThis->snapshotMenus(dir, index + 1); });
  });
}

void MainComponent::saveSnapshotsAndQuit(const juce::File& dir)
{
  dir.createDirectory();
  auto save = [dir](juce::Component& c, juce::Rectangle<int> area, const juce::String& name, float scale) {
    if (area.isEmpty()) return;
    // NME_SNAPSHOT_SCALE=2 makes every picture twice as sharp (for screenshots)
    const float extra = juce::jmax(1.0f, juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_SCALE", "1").getFloatValue());
    const auto img = c.createComponentSnapshot(area, true, scale * extra);
    juce::FileOutputStream out(dir.getChildFile(name + ".png"));
    if (out.openedOk())
    {
      out.setPosition(0);
      out.truncate();
      juce::PNGImageFormat().writeImageToStream(img, out);
    }
  };

  mainLayout->getStatusBar().clearMessage();   // no "Loaded: ..." line in the picture
  save(*this, getLocalBounds(), "main", 1.0f);
  auto& header = mainLayout->getHeaderBar();
  save(header, header.getLocalBounds(), "header", 3.0f);

  // The floaters: open each, give it a moment to lay out, picture it, close it
  toggleKnobFloater();
  toggleKeyboardFloater();
  togglePatchNotesFloater();
  toggleMutatorWindow();
  toggleSysexMonitor();
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Timer::callAfterDelay(800, [safeThis, dir, save]() mutable {
    if (!safeThis) return;
    if (safeThis->knobFloaterWindow)     save(*safeThis->knobFloaterWindow,     safeThis->knobFloaterWindow->getLocalBounds(),     "knob-floater", 1.0f);
    if (safeThis->keyboardFloaterWindow) save(*safeThis->keyboardFloaterWindow, safeThis->keyboardFloaterWindow->getLocalBounds(), "keyboard-floater", 1.0f);
    if (safeThis->patchNotesFloaterWindow) save(*safeThis->patchNotesFloaterWindow, safeThis->patchNotesFloaterWindow->getLocalBounds(), "notes-floater", 1.0f);
    if (safeThis->mutatorWindow)         safeThis->mutatorWindow->getPanel().mutateForSnapshot();   // so the children are drawn
    if (safeThis->mutatorWindow)         save(*safeThis->mutatorWindow,         safeThis->mutatorWindow->getLocalBounds(),         "mutator", 1.0f);
    if (safeThis->knobFloaterWindow) {   // the smallest a floater goes, dragged by its corner
      safeThis->knobFloaterWindow->scaleTo(0.6f);
      save(*safeThis->knobFloaterWindow, safeThis->knobFloaterWindow->getLocalBounds(), "knob-floater-small", 1.0f);
      safeThis->knobFloaterWindow->scaleTo(1.0f);
    }
    if (safeThis->sysexMonitorWindow)    save(*safeThis->sysexMonitorWindow,    safeThis->sysexMonitorWindow->getLocalBounds(),    "sysex-monitor", 1.0f);

    // The Themes window as it opens in the editor, the Themes page and the Colours page
    safeThis->showThemesDialog(ThemesDialog::Themes);
    if (safeThis->themesDialog != nullptr)
    {
      save(*safeThis->themesDialog, safeThis->themesDialog->getLocalBounds(), "themes-real", 1.0f);
      safeThis->themesDialog->showPage(ThemesDialog::Colours);
      save(*safeThis->themesDialog, safeThis->themesDialog->getLocalBounds(), "themes-colours-real", 1.0f);
      safeThis->themesDialog->dismiss();
    }

    // The dialogs: built off the desktop, pictured at their own size, dropped. (Bank Transfer needs a
    // live synth link and is left out.)
    auto shoot = [&save](juce::Component& c, const juce::String& name) { save(c, c.getLocalBounds(), name, 1.0f); };
    {
      AboutDialog d([](const juce::String&) {});
      shoot(d, "dialog-about");
    }
    {
      EditorOptionsDialog d(EditorOptions{}, McpBridgeStatusKind::Disabled, "MCP bridge is off", "");
      for (int pg = 0; pg < EditorOptionsDialog::pageCount; ++pg)
      {
        d.showPageForSnapshot(pg);
        shoot(d, "dialog-options-" + juce::String(pg));
      }
    }
    {
      MidiSettingsDialog d;
      d.setPorts({});
      shoot(d, "dialog-midi");
    }
    {
      PatchSettingsDialog d(PatchHeader{}, [](const PatchSettingsDialog::Result&) {});
      shoot(d, "dialog-patch-settings");
    }
    {
      SynthSettingsDialog d(SynthSettings{}, [](const SynthSettings&) {});
      shoot(d, "dialog-synth-settings");
    }
    {
      std::vector<std::string> names(99 * 9);
      names[0] = "Fractura";
      PatchLocationDialog d("Store patch to...", names, true, 0, [](const PatchLocationDialog::Result&) {}, 0, 0);
      shoot(d, "dialog-patch-location");
    }
    {
      std::array<SaveSlotSetDialog::SlotInfo, 4> slots;
      slots[0].patchName = "Fractura"; slots[0].hasPatch = true;
      slots[3].patchName = "A Nucleo Duro"; slots[3].hasPatch = true;
      SaveSlotSetDialog d("Directo", slots, [](const SaveSlotSetDialog::Result&) {});
      shoot(d, "dialog-save-slot-set");
    }
    {
      SlotSelectDialog d("Open \"Fractura\" into...", { "Fractura", "", "", "A Nucleo Duro" }, 0, 0,
                         [](const SlotSelectDialog::Result&) {});
      shoot(d, "dialog-slot-select");
    }
    {
      // The module help window (F1): shown for a module that has help, taken away after the picture
      if (auto* help = ModuleHelpPopup::show("2 Outputs|2 Outputs", safeThis.getComponent()))
      {
        shoot(*help, "popup-module-help");
        help->removeFromDesktop();
        delete help;
      }
      // Every module of the G1-Mods layer, in both languages
      for (const auto& d : safeThis->moduleDescs.getAllModules())
        if (auto* help = ModuleHelpPopup::showMods(d.index, safeThis.getComponent()))
        {
          for (auto l : { ModsHelp::Language::english, ModsHelp::Language::spanish })
          {
            help->setLanguage(l);
            shoot(*help, "help-mods-" + d.name + (l == ModsHelp::Language::spanish ? "-es" : "-en"));
          }
          help->removeFromDesktop();
          delete help;
        }
    }
    {
      // Quick Add, with a search typed, and a tooltip drawn the way the editor draws them
      auto* q = new QuickAddPopup(safeThis->moduleDescs, { 100, 100 }, 0, 0,
                                  [](const ModuleDescriptor*, int, int) {}, [] {});
      q->setSelectedForSnapshot(1);
      shoot(*q, "popup-quick-add");
      delete q;
      auto* cc = CcPicker::open(safeThis->currentPatch().get(), 74, { 100, 100 }, [](int) {});
      shoot(*cc, "popup-midi-controller");
      delete cc;
      juce::Image tip(juce::Image::ARGB, 260, 60, true);
      juce::Graphics tg(tip);
      safeThis->getLookAndFeel().drawTooltip(tg, "MIDI Setup (" + Shortcuts::keyText(Shortcuts::Action::MidiSetup) + ")", 260, 60);
      juce::PNGImageFormat png;
      juce::FileOutputStream out(dir.getChildFile("tooltip.png"));
      if (out.openedOk()) { out.setPosition(0); out.truncate(); png.writeImageToStream(tip, out); }
    }
    {
      // The Themes window, a page at a time (the community page with a made-up list)
      ThemesDialog d;
      auto info = [](const char* n, juce::uint32 g, juce::uint32 p, juce::uint32 a, juce::uint32 t) {
        return ThemesDialog::ThemeInfo { n, juce::Colour(g), juce::Colour(p), juce::Colour(a), juce::Colour(t) };
      };
      d.setThemes({ info("Nord", 0xff1b1f26, 0xff222730, 0xffe2b765, 0xffe4e8ee), info("Animatek", 0xff16181c, 0xff1f2228, 0xffe5a53b, 0xffe8e8e8),
                    info("Dracula", 0xff282a36, 0xff303341, 0xffbd93f9, 0xfff8f8f2), info("Nord Classic", 0xff2e3440, 0xff3b4252, 0xff88c0d0, 0xffeceff4) }, 1);
      shoot(d, "window-themes-themes");
      d.colours().setTheme(ThemeRegistry::get(0), "Nord");
      d.showPage(ThemesDialog::Colours);
      shoot(d, "window-themes-colours");
      auto row = [](const char* name, const char* author, const char* desc, CommunityThemes::State st, bool isNew, bool inUse) {
        CommunityThemesPanel::Row r;
        r.entry.name = name; r.entry.author = author; r.entry.description = desc;
        r.state = st; r.isNew = isNew; r.inUse = inUse;
        return r;
      };
      d.community().setRows({ row("Animatek", "animatek", "Flat knobs, dark", CommunityThemes::State::BuiltIn, false, true),
                              row("Midnight", "someone", "Deep blues", CommunityThemes::State::NotInstalled, true, false),
                              row("Paper", "someone else", "A light one", CommunityThemes::State::Changed, false, false) });
      d.community().setStatus("Checked 2 minutes ago.");
      d.setCommunityNewCount(1);
      d.showPage(ThemesDialog::Community);
      shoot(d, "window-themes-community");
      d.showPage(ThemesDialog::Files);
      shoot(d, "window-themes-files");
    }
    {
      juce::AlertWindow d("Delete Patch", "Delete \"Fractura\" from location 101?", juce::MessageBoxIconType::WarningIcon);
      d.addButton("Delete", 1, juce::KeyPress(juce::KeyPress::returnKey));
      d.addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
      shoot(d, "dialog-alert");
    }

    juce::JUCEApplication::getInstance()->quit();
  });
}

void MainComponent::cycleUiThemeFromKey()
{
  lastThemeKeyMs = juce::Time::getMillisecondCounter();
  chooseUiTheme(editorOptions.uiThemeIndex + 1);
  mainLayout->getStatusBar().showMessage(
      "Theme: " + ThemeRegistry::get(editorOptions.uiThemeIndex).name, 2500);
}

void MainComponent::chooseUiTheme(int index) {
  const int n = ThemeRegistry::count();
  index = ((index % n) + n) % n;
  editorOptions.setRenderStyle(ThemeRegistry::switchRender(
      editorOptions.renderStyle(), editorOptions.renderBeforeTheme, ThemeRegistry::get(index).render));
  applyUiTheme(index, true);
  syncThemesDialog();
  // The Themes window wears the theme it opened with (ThemesLook): reopen it, on the same page and in
  // the same place, so it wears the new one. Later, not here: the click that chose the theme is still
  // running inside the window.
  if (themesDialog != nullptr) {
    const auto page = themesDialog->getPage();
    const auto pos = themesDialog->getPosition();
    juce::Component::SafePointer<MainComponent> safe(this);
    juce::MessageManager::callAsync([safe, page, pos] {
      if (safe == nullptr || safe->themesDialog == nullptr) return;
      safe->themesDialog->dismiss();
      safe->showThemesDialog(page);
      if (safe->themesDialog != nullptr)
        safe->themesDialog->setTopLeftPosition(pos);
    });
  }
}

void MainComponent::importThemeFile() {
  auto chooser = std::make_shared<juce::FileChooser>(
      "Import Theme File", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.json");
  juce::Component::SafePointer<MainComponent> safeThis(this);
  chooser->launchAsync(
      juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
      [safeThis, chooser](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;
        const auto src = fc.getResult();
        if (!src.existsAsFile()) return;

        // Only data: a file far bigger than any theme is not one, and is not read.
        juce::String error;
        EditorTheme theme;
        juce::var json;
        if (src.getSize() > ThemeFile::kMaxFileBytes)
          error = "too big for a theme file";
        else if (const auto text = src.loadFileAsString();
                 ThemeFile::fromJson(text, ThemeRegistry::get(1), theme, error))
          json = juce::JSON::parse(text);
        if (json.getDynamicObject() == nullptr) {
          juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Import Theme File",
              src.getFileName() + " is not a theme file: " + error + ".");
          return;
        }

        // A built-in's name would come back as "<name> (user)"; say where it came from instead.
        auto name = theme.name;
        if (ThemeRegistry::findBuiltin(name) != nullptr) {
          name += " (imported)";
          json.getDynamicObject()->setProperty("name", name);
        }
        const auto folder = ThemeFile::userFolder();
        folder.createDirectory();
        const auto dst = folder.getChildFile(juce::File::createLegalFileName(name) + ".json");

        auto install = [safeThis, dst, name, json] {
          if (safeThis == nullptr) return;
          auto& bar = safeThis->mainLayout->getStatusBar();
          if (!dst.replaceWithText(juce::JSON::toString(json, false))) {
            bar.showMessage("Could not write " + dst.getFullPathName(), 4000);
            return;
          }
          ThemeRegistry::reloadUserThemes();
          const int idx = ThemeRegistry::indexOfName(name);
          if (idx >= 0)
            safeThis->chooseUiTheme(idx);
          bar.showMessage("Theme imported: " + name, 3000);
        };

        // The user's own theme of the same name is replaced only when they say so.
        if (dst.existsAsFile()) {
          juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "Import Theme File",
              "There is already a theme called \"" + name + "\" in your themes folder. Replace it?",
              "Replace", "Cancel", nullptr,
              juce::ModalCallbackFunction::create([install](int ok) { if (ok != 0) install(); }));
          return;
        }
        install();
      });
}

void MainComponent::exportCurrentTheme() {
  const auto& cur = ThemeRegistry::get(editorOptions.uiThemeIndex);
  // Missing keys fall back to a built-in: the theme itself, or Dark for a user theme.
  const auto json = ThemeFile::toJson(cur, ThemeRegistry::findBuiltin(cur.name) != nullptr ? cur.name : "Dark");
  auto chooser = std::make_shared<juce::FileChooser>(
      "Export Current Theme",
      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
          .getChildFile(juce::File::createLegalFileName(cur.name) + ".json"),
      "*.json");
  juce::Component::SafePointer<MainComponent> safeThis(this);
  chooser->launchAsync(
      juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
          | juce::FileBrowserComponent::warnAboutOverwriting,
      [safeThis, chooser, json](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;
        auto file = fc.getResult();
        if (file == juce::File()) return;
        if (!file.hasFileExtension("json"))
          file = file.withFileExtension("json");
        safeThis->mainLayout->getStatusBar().showMessage(
            file.replaceWithText(json) ? "Theme exported to " + file.getFullPathName()
                                       : "Could not write " + file.getFullPathName(), 4000);
      });
}

static juce::File communityIndexCacheFile() {
  return ThemeFile::userFolder().getParentDirectory().getChildFile("community-themes.json");
}

void MainComponent::loadCommunityIndexCache() {
  std::vector<CommunityThemes::Entry> list;
  juce::String error;
  if (CommunityThemes::parseIndex(communityIndexCacheFile().loadFileAsString(), list, error))
    communityThemes = std::move(list);
}

// What the user has of a community theme; official ones are compared with the built-in.
static CommunityThemes::State communityStateOf(const CommunityThemes::Entry& e) {
  juce::String builtinSha;
  // A built-in's old name ("Animatek Rack") in a list from before the rename: the
  // built-in already is that theme, so there is nothing to install or update.
  if (e.official && ThemeRegistry::currentName(e.name) != e.name)
    return CommunityThemes::State::BuiltIn;
  if (e.official)
    if (const auto* b = ThemeRegistry::findBuiltin(e.name)) {
      const auto text = ThemeFile::officialJson(*b);
      builtinSha = CommunityThemes::sha256Of(juce::MemoryBlock(text.toRawUTF8(), text.getNumBytesAsUTF8()));
    }
  return CommunityThemes::stateOf(e, ThemeFile::userFolder(), builtinSha);
}

int MainComponent::communityNewCount() const {
  const auto seen = juce::StringArray::fromLines(editorOptions.communityThemesSeen);
  int n = 0;
  for (const auto& e : communityThemes)
    if (CommunityThemes::isNew(e, communityStateOf(e), seen))
      ++n;
  return n;
}

void MainComponent::checkCommunityThemes(bool userAsked) {
  if (communityBusy)
    return;
  communityBusy = true;
  communityStatus = "Looking at github.com/animatek/nme-themes...";
  refreshCommunityThemesWindow();
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Thread::launch([safeThis, userAsked] {
    const auto data = CommunityThemes::fetch(juce::String(CommunityThemes::kRawBase) + "index.json",
                                             CommunityThemes::kMaxIndexBytes);
    juce::MessageManager::callAsync([safeThis, userAsked, data] {
      if (safeThis == nullptr)
        return;
      auto& self = *safeThis;
      self.communityBusy = false;
      std::vector<CommunityThemes::Entry> list;
      juce::String error = "no answer (offline?)";
      if (data && CommunityThemes::parseIndex(data->toString(), list, error)) {
        communityIndexCacheFile().replaceWithData(data->getData(), data->getSize());
        self.communityThemes = std::move(list);
        self.editorOptions.communityThemesChecked = juce::Time::currentTimeMillis();
        self.editorOptions.save(self.appProperties.getUserSettings());
        self.communityStatus = juce::String(static_cast<int>(self.communityThemes.size()))
                               + " theme(s) in the repository, checked "
                               + juce::Time::getCurrentTime().toString(false, true, false) + ".";
        // On its own it only speaks up when there is something new.
        if (const int fresh = self.communityNewCount(); fresh > 0 && !userAsked && self.themesDialog == nullptr)
          self.mainLayout->getStatusBar().showMessage(
              juce::String(fresh) + (fresh == 1 ? " new community theme" : " new community themes")
                  + ": View > Themes... > Community", 8000);
        self.menuItemsChanged();
      } else {
        self.communityStatus = "Could not read the list: " + error + ".";
        if (!userAsked)
          std::cout << "[THEMES] community check failed: " << error << std::endl;
      }
      self.refreshCommunityThemesWindow();
    });
  });
}

bool MainComponent::newVersionOut() const {
  // Switched off in Editor Options, the last answer is not shown either.
  return editorOptions.checkNewVersion
      && VersionCheck::isNewer(editorOptions.latestVersion, JUCE_APPLICATION_VERSION_STRING);
}

bool MainComponent::newVersionUnseen() const {
  return newVersionOut() && editorOptions.newVersionSeen != editorOptions.latestVersion;
}

void MainComponent::checkNewVersion() {
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Thread::launch([safeThis] {
    const auto data = CommunityThemes::fetch(VersionCheck::kTagsUrl, VersionCheck::kMaxTagsBytes);
    juce::MessageManager::callAsync([safeThis, data] {
      if (safeThis == nullptr)
        return;
      auto& self = *safeThis;
      // Offline, or GitHub said no (rate limit): quietly try again tomorrow's start.
      const auto latest = data ? VersionCheck::latestRelease(data->toString()) : juce::String();
      if (latest.isEmpty()) {
        std::cout << "[VERSION] no answer from GitHub's tag list" << std::endl;
        return;
      }
      const bool wasUnseen = self.newVersionUnseen();
      self.editorOptions.latestVersion = latest;
      self.editorOptions.newVersionChecked = juce::Time::currentTimeMillis();
      self.editorOptions.save(self.appProperties.getUserSettings());
      if (self.newVersionUnseen() && !wasUnseen && self.mainLayout != nullptr)
        self.mainLayout->getStatusBar().showMessage(
            "Animatek NME " + latest + " is out: About > Version " + latest + " to get it", 8000);
      self.menuItemsChanged();
    });
  });
}

void MainComponent::showCommunityThemes() {
  showThemesDialog(ThemesDialog::Community);
}

void MainComponent::syncThemesDialog() {
  if (themesDialog == nullptr)
    return;
  std::vector<ThemesDialog::ThemeInfo> infos;
  for (int i = 0; i < ThemeRegistry::count(); ++i) {
    const auto& t = ThemeRegistry::get(i);
    infos.push_back({ t.name, t.app.backgroundMain, t.app.backgroundPanel, t.app.accentActive, t.app.textPrimary });
  }
  themesDialog->setThemes(std::move(infos), editorOptions.uiThemeIndex);
  themesDialog->setCommunityNewCount(communityNewCount());
}

void MainComponent::refreshCommunityThemesWindow() {
  if (themesDialog == nullptr)
    return;
  // Everything listed counts as seen once the Community page shows it.
  if (themesDialog->getPage() == ThemesDialog::Community) {
    auto seen = juce::StringArray::fromLines(editorOptions.communityThemesSeen);
    for (const auto& e : communityThemes)
      seen.addIfNotAlreadyThere(CommunityThemes::seenKey(e));
    seen.removeEmptyStrings();
    if (seen.joinIntoString("\n") != editorOptions.communityThemesSeen) {
      editorOptions.communityThemesSeen = seen.joinIntoString("\n");
      editorOptions.save(appProperties.getUserSettings());
      menuItemsChanged();
    }
  }
  const auto current = ThemeRegistry::get(editorOptions.uiThemeIndex).name;
  std::vector<CommunityThemesPanel::Row> rows;
  for (const auto& e : communityThemes) {
    CommunityThemesPanel::Row r;
    r.entry = e;
    r.state = communityStateOf(e);
    r.isNew = CommunityThemes::isNew(e, r.state, communitySeenWhenOpened);
    r.inUse = (r.state == CommunityThemes::State::Installed || r.state == CommunityThemes::State::BuiltIn)
              && (current == e.name || current == e.name + " (user)");
    rows.push_back(r);
  }
  auto& panel = themesDialog->community();
  panel.setRows(std::move(rows));
  panel.setStatus(communityStatus);
  panel.setBusy(communityBusy);
  syncThemesDialog();
}

void MainComponent::installCommunityTheme(const CommunityThemes::Entry& entry) {
  auto pick = [this](const juce::String& name) {
    int idx = ThemeRegistry::indexOfName(name);
    if (idx < 0)
      idx = ThemeRegistry::indexOfName(name + " (user)");
    if (idx >= 0)
      chooseUiTheme(idx);
    return idx >= 0;
  };
  // Already the repository's version, installed or built in: just use it.
  if (const auto st = communityStateOf(entry);
      st == CommunityThemes::State::Installed || st == CommunityThemes::State::BuiltIn) {
    pick(entry.name);
    refreshCommunityThemesWindow();
    return;
  }
  if (communityBusy)
    return;
  communityBusy = true;
  communityStatus = "Downloading " + entry.name + "...";
  refreshCommunityThemesWindow();
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Thread::launch([safeThis, entry, pick] {
    const auto data = CommunityThemes::fetch(juce::String(CommunityThemes::kRawBase) + "themes/" + entry.file,
                                             ThemeFile::kMaxFileBytes);
    juce::MessageManager::callAsync([safeThis, entry, data, pick] {
      if (safeThis == nullptr)
        return;
      auto& self = *safeThis;
      self.communityBusy = false;
      EditorTheme theme;
      juce::String error;
      if (!data)
        error = "the download failed (offline?)";
      else if (CommunityThemes::sha256Of(*data) != entry.sha256)
        error = "the file changed since the list was read; choose Check Now";
      else if (!ThemeFile::fromJson(data->toString(), ThemeRegistry::get(1), theme, error))
        error = "not a theme file: " + error;

      if (error.isEmpty()) {
        const auto themes = ThemeFile::userFolder();
        themes.createDirectory();
        if (!themes.getChildFile(entry.file).replaceWithData(data->getData(), data->getSize()))
          error = "could not write it in " + themes.getFullPathName();
      }
      if (error.isEmpty()) {
        ThemeRegistry::reloadUserThemes();
        pick(theme.name);
        self.communityStatus = entry.name + " installed and in use.";
      } else {
        self.communityStatus = "Could not install " + entry.name + ": " + error + ".";
      }
      self.refreshCommunityThemesWindow();
    });
  });
}

void MainComponent::showThemeEditor() {
  showThemesDialog(ThemesDialog::Colours);
}

void MainComponent::showThemesDialog(ThemesDialog::Page page) {
  if (themesDialog != nullptr) {
    themesDialog->showPage(page);
    themesDialog->toFront(true);
    return;
  }
  ThemesLook::follow(AppTheme::palette());   // the window wears the theme in use as it opens
  auto* dlg = ThemesDialog::show(this);
  themesDialog = dlg;
  dlg->onChooseTheme = [this](int index) { chooseUiTheme(index); };
  dlg->onFileAction = [this](int id) { menuItemSelected(id, 0); };   // the same actions the old submenu had
  dlg->colours().onChange = [this](const EditorTheme& t) { applyThemeLive(t); };
  dlg->colours().currentRender = [this] { return editorOptions.renderStyle(); };
  dlg->colours().onSaved = [this](const EditorTheme& t, const juce::File&) {
    ThemeRegistry::reloadUserThemes();
    const int idx = ThemeRegistry::indexOfName(t.name);
    if (idx >= 0)
      chooseUiTheme(idx);
    syncThemesDialog();
  };
  dlg->community().onInstall = [this](const CommunityThemes::Entry& e) { installCommunityTheme(e); };
  dlg->community().onCheckNow = [this] { checkCommunityThemes(true); };
  dlg->onPageShown = [this](ThemesDialog::Page p) {
    if (p == ThemesDialog::Colours) {
      const auto& cur = ThemeRegistry::get(editorOptions.uiThemeIndex);
      const bool builtin = ThemeRegistry::findBuiltin(cur.name) != nullptr;
      themesDialog->colours().setTheme(cur, builtin ? cur.name : "Dark");
    } else if (p == ThemesDialog::Community) {
      // The badges show what was new when the page opened; from then on it all counts as seen.
      communitySeenWhenOpened = juce::StringArray::fromLines(editorOptions.communityThemesSeen);
      if (communityStatus.isEmpty())
        communityStatus = communityThemes.empty() ? "No list yet."
                                                  : "The list from the last check. Check Now looks again.";
      refreshCommunityThemesWindow();
      // Nothing in the repository yet, or the cached list is old: look now.
      if (communityThemes.empty())
        checkCommunityThemes(true);
    } else {
      syncThemesDialog();
    }
  };
  dlg->onClosed = [this] {
    // Closing puts the chosen theme back, whatever the Colours page was showing live. The pointer is
    // made out here: MSVC reads `this` inside an init-capture as the lambda itself.
    juce::Component::SafePointer<MainComponent> safe(this);
    juce::MessageManager::callAsync([safe] {
      if (safe == nullptr) return;
      safe->applyUiTheme(safe->editorOptions.uiThemeIndex, false);
      safe->menuItemsChanged();
    });
  };
  syncThemesDialog();
  dlg->showPage(page);
}

void MainComponent::applyThemeLive(const EditorTheme& theme) {
  AppTheme::setPalette(theme.app);
  auto canvasScheme = theme.makeCanvas();
  canvasScheme.wireframe = editorOptions.wireframe;
  canvasScheme.skeuomorphic = editorOptions.hardwareLook;
  canvasScheme.knobStyle = editorOptions.hardwareKnobStyle;
  canvasScheme.flatKnobs = editorOptions.flatKnobs;
  ColorScheme::shown() = canvasScheme;
  mainLayout->setTheme(canvasScheme);
  mainLayout->applyTheme();
  if (presetBrowserWindow)
    presetBrowserWindow->applyTheme();
  if (knobFloaterWindow)
  {
    knobFloaterWindow->applyTheme();
    knobFloaterWindow->setKnobScheme(activeCanvas().getTheme());
  }
  if (keyboardFloaterWindow)
    keyboardFloaterWindow->applyTheme();
  if (patchNotesFloaterWindow)
    patchNotesFloaterWindow->applyTheme();
  mainLayout->repaint();

  // The menu bar lives outside mainLayout, so it isn't repainted above and would
  // otherwise keep the first theme's colours. Repaint our themed backdrop behind
  // it and re-query the bar's LookAndFeel so both the strip and its text update.
  repaint();
  if (menuBar)
    menuBar->sendLookAndFeelChange();

  // Refresh the menu bar so the Theme submenu's checkmark follows the change
  // (the native macOS menu keeps the stale tick otherwise). Covers every path:
  // View menu, Ctrl+T cycle, and the Editor Options dialog.
  menuItemsChanged();
}

void MainComponent::toggleWireframe() {
  editorOptions.wireframe = !editorOptions.wireframe;
  // Re-apply the current theme so the canvas rebuilds with the new flag; persist.
  applyUiTheme(editorOptions.uiThemeIndex, true);
  if (mainLayout)
    mainLayout->getStatusBar().showMessage(
        editorOptions.wireframe ? "Wireframe: on" : "Wireframe: off", 2000);
}

void MainComponent::toggleLeftPanel() {
  if (!mainLayout) return;
  const bool show = !mainLayout->isLeftPanelVisible();
  mainLayout->setLeftPanelVisible(show);
  // Name the way back: with the panel gone so is the slot bar, and the message
  // is the only place the shortcut is visible without opening a menu.
  mainLayout->getStatusBar().showMessage(
      show ? juce::String("Inspector panel shown")
           : "Inspector panel hidden (" + Shortcuts::keyText(Shortcuts::Action::ToggleLeftPanel) + " to show)",
      2500);
}

// The icon bar is how long-time users of the original reach for a module, but
// it is screen furniture to anyone working from Quick Add, so it comes off the
// View menu and the choice is remembered (issue #17).
void MainComponent::toggleModuleIconBar() {
  if (!mainLayout) return;
  const bool show = !mainLayout->isModuleIconBarVisible();
  mainLayout->setModuleIconBarVisible(show);
  editorOptions.moduleIconBar = show;
  editorOptions.save(appProperties.getUserSettings());
  menuItemsChanged();
  mainLayout->getStatusBar().showMessage(
      show ? "Module icon bar shown" : "Module icon bar hidden (View menu to show)",
      2500);
}

void MainComponent::toggleRightPanel() {
  if (!mainLayout) return;
  const bool show = !mainLayout->isRightPanelVisible();
  mainLayout->setRightPanelVisible(show);
  mainLayout->getStatusBar().showMessage(
      show ? juce::String("Patch browser shown")
           : "Patch browser hidden (" + Shortcuts::keyText(Shortcuts::Action::ToggleRightPanel) + " to show)",
      2500);
}

void MainComponent::choosePresetLibraryFolder() {
  auto start = editorOptions.presetLibraryRoot == juce::File()
      ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
      : editorOptions.presetLibraryRoot;

  auto chooser = std::make_shared<juce::FileChooser>(
      "Choose Preset Library Folder", start);

  juce::Component::SafePointer<MainComponent> safeThis(this);
  chooser->launchAsync(
      juce::FileBrowserComponent::openMode |
          juce::FileBrowserComponent::canSelectDirectories,
      [safeThis, chooser](const juce::FileChooser& fc) {
        if (safeThis == nullptr) return;

        auto folder = fc.getResult();
        if (folder == juce::File()) return;
        folder = NordLibrary::rootFor(folder);

        auto opts = safeThis->editorOptions;
        opts.presetLibraryRoot = folder;
        safeThis->applyEditorOptions(opts);
        safeThis->mainLayout->getDiskPresetBrowser().setLibraryRoot(folder);
        if (safeThis->presetBrowserWindow)
          safeThis->presetBrowserWindow->setLibraryRoot(folder);
      });
}

juce::String MainComponent::slotContent(int slot) {
  if (slot < 0 || slot >= numSlots || slotPatches[slot] == nullptr)
    return {};
  return patchContent(*slotPatches[slot]);
}

juce::String MainComponent::patchContent(const Patch& patch) const {
  const auto text = PchFileIO(moduleDescs).writeText(patch);
  // The extras library gives a patch its id some seconds after it is opened: not a change.
  const int from = text.indexOf("[NME]\n"), to = text.indexOf("[/NME]\n");
  return from >= 0 && to > from ? text.substring(0, from) + text.substring(to + 7) : text;
}

// Just started with a synth on, its patches are still coming and would take the slot the handed
// one had gone to.
bool MainComponent::synthsSettling() {
  const auto age = juce::Time::getMillisecondCounter() - startedAt;
  if (age < 2500)
    return true;
  bool settling = false;
  if (age < 12000)
    forEachSynth([&](int s, ConnectionManager& cm) {
      const auto state = cm.getStatus().state;
      settling |= state == ConnectionManager::State::Connecting;
      if (state == ConnectionManager::State::Connected)
        for (int l = 0; l < cm.slotCount(); ++l)
          settling |= cm.isSlotEnabled(l) && slotPatches[SynthSlot::global(s, l)] == nullptr;
    });
  return settling;
}

void MainComponent::takeHandedPatch() {
  if (const auto file = NordLibrary::takeRequest(); file.existsAsFile())
    handedPatch = file;
  if (handedPatch == juce::File() || synthsSettling())
    return;
  const auto file = std::exchange(handedPatch, juce::File());
  openHandedPatch(file);
}

void MainComponent::openHandedPatch(const juce::File& file) {
  if (auto* window = dynamic_cast<juce::DocumentWindow*>(getTopLevelComponent())) {
    window->setMinimised(false);
    window->toFront(true);
  }

  juce::Component::SafePointer<MainComponent> safeThis(this);
  const auto open = [safeThis, file](int slot) {
    if (!safeThis)
      return;
    safeThis->loadPatchFromFile(file, slot, /*localOnly=*/true);
    if (safeThis->slotPatchFiles[slot] == file)
      safeThis->mainLayout->getStatusBar().showMessage(
          file.getFileName() + ", from AG1TEK: save it and AG1TEK picks it up", 6000);
  };

  // Open already: what is in the file, unless there is something here that would be lost.
  for (int slot = 0; slot < numSlots; ++slot) {
    if (slotPatches[slot] == nullptr || slotPatchFiles[slot] != file)
      continue;
    PchFileIO io(moduleDescs);
    const auto now = slotContent(slot);
    if (const auto inFile = io.readFile(file); inFile != nullptr) {
      const auto text = io.writeText(*inFile);
      const int from = text.indexOf("[NME]\n"), to = text.indexOf("[/NME]\n");
      if ((from >= 0 && to > from ? text.substring(0, from) + text.substring(to + 7) : text) == now)
        return switchToSlot(slot);
    }
    if (now == slotFileContent[slot])
      return open(slot);
    switchToSlot(slot);
    auto* dialog = new juce::AlertWindow("Patch from AG1TEK",
        file.getFileName() + " is open here with changes that are not saved.\nLoad it from AG1TEK and lose them?",
        juce::MessageBoxIconType::WarningIcon);
    dialog->addButton("Load It", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Keep Mine", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create([open, slot](int result) {
      if (result == 1)
        open(slot);
    }), true);
    return;
  }

  // A slot with nothing in it, the one on screen first; with none, the person says which.
  const int synth = SynthSlot::synthOf(activeSlot);
  const auto isFree = [this](int slot) {
    return slotPatches[slot] == nullptr
        || (slotPatches[slot]->getContainer(0).getModules().empty() && slotPatches[slot]->getContainer(1).getModules().empty());
  };
  if (isFree(activeSlot))
    return open(activeSlot);
  for (int l = 0; l < synthHub.active().slotCount(); ++l)
    if (const int slot = SynthSlot::global(synth, l); isFree(slot))
      return open(slot);

  std::array<juce::String, 4> names;
  for (int l = 0; l < kSlotsPerSynth; ++l)
    if (const auto& patch = slotPatches[SynthSlot::global(synth, l)])
      names[static_cast<size_t>(l)] = patch->getName();
  SlotSelectDialog::show(this, "Edit \"" + file.getFileNameWithoutExtension() + "\" from AG1TEK in place of...",
      names, synth, SynthSlot::localOf(activeSlot),
      [open, synth](const SlotSelectDialog::Result& r) {
        if (r.confirmed)
          open(SynthSlot::global(synth, r.slot));
      });
}

void MainComponent::followSharedLibrary() {
  const auto shared = NordLibrary::chosen();
  if (shared == juce::File() || shared == editorOptions.presetLibraryRoot || editorOptionsDialog != nullptr)
    return;
  auto opts = editorOptions;
  opts.presetLibraryRoot = shared;
  applyEditorOptions(opts);
  if (presetBrowserWindow)
    presetBrowserWindow->setLibraryRoot(shared);
}

juce::MemoryBlock MainComponent::captureSessionState() {
  SessionState state;
  state.activeSlot = activeSlot;

  // The same files "Save patch" writes, so what comes back is what would have been
  // saved: the .pch, and the .var when there are variations.
  const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getNonexistentChildFile("nme-session", {}, false);
  if (!dir.createDirectory().wasOk())
    return state.toBlock();

  for (int slot = 0; slot < numSlots; ++slot) {
    if (slotPatches[slot] == nullptr || isBlankSessionSlot(slot))
      continue;
    flushExtras(slot);   // comments typed a moment ago are not in the patch yet
    const auto file = dir.getChildFile("slot" + juce::String(slot) + ".pch");
    if (!saveSlotPatchToFile(slot, file))
      continue;
    SessionSlot s;
    s.slot = slot;
    s.name = slotPatches[slot]->getName();
    file.loadFileAsData(s.pch);
    const auto var = file.withFileExtension("var");
    if (var.existsAsFile())
      var.loadFileAsData(s.var);
    state.slots.push_back(std::move(s));
  }

  dir.deleteRecursively();
  return state.toBlock();
}

void MainComponent::restoreSessionState(const juce::MemoryBlock& block) {
  SessionState state;
  if (!SessionState::fromBlock(block.getData(), block.getSize(), state))
    return;

  const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory)
                       .getNonexistentChildFile("nme-session", {}, false);
  if (!dir.createDirectory().wasOk())
    return;

  // The project is the whole editor: a slot it does not name was empty when it was saved, so
  // whatever this instance holds there now goes. Left alone, the next save would put it in a
  // project it never belonged to. An empty session (an instance saved before anything was
  // opened) empties every slot.
  bool inSession[numSlots] = {};
  for (const auto& s : state.slots)
    if (s.slot >= 0 && s.slot < numSlots)
      inSession[s.slot] = true;
  // Named as a new patch is, since a .pch takes its name from the file.
  const auto blank = dir.getChildFile("blank").getChildFile(Patch().getName() + ".pch");
  for (int slot = 0; slot < numSlots; ++slot) {
    if (inSession[slot] || slotPatches[slot] == nullptr || isBlankSessionSlot(slot))
      continue;
    if (!blank.existsAsFile()
        && (!blank.getParentDirectory().createDirectory().wasOk()
            || !PchFileIO(moduleDescs).writeFile(Patch(), blank)))
      break;
    loadPatchFromFile(blank, slot, /*localOnly=*/true);
    slotPatchFiles[slot] = juce::File();
  }

  int restored = 0;
  for (const auto& s : state.slots) {
    if (s.slot < 0 || s.slot >= numSlots)
      continue;
    // A folder per slot, so two patches with the same name do not meet; the file is named
    // after the patch because a .pch carries no name of its own.
    const auto folder = dir.getChildFile("slot" + juce::String(s.slot));
    const auto name = juce::File::createLegalFileName(s.name.isEmpty() ? juce::String("Patch") : s.name);
    const auto file = folder.getChildFile(name + ".pch");
    if (!folder.createDirectory().wasOk() || !file.replaceWithData(s.pch.getData(), s.pch.getSize()))
      continue;
    if (s.var.getSize() > 0)
      file.withFileExtension("var").replaceWithData(s.var.getData(), s.var.getSize());
    loadPatchFromFile(file, s.slot, /*localOnly=*/true);
    slotPatchFiles[s.slot] = juce::File();   // the temp file is going; Save must ask where
    ++restored;
  }
  dir.deleteRecursively();

  if (state.activeSlot >= 0 && state.activeSlot < numSlots && state.activeSlot != activeSlot)
    switchToSlot(state.activeSlot);
  if (restored > 0)
    mainLayout->getStatusBar().showMessage(
        "Restored " + juce::String(restored) + (restored == 1 ? " patch" : " patches")
            + " from the project (editor only: nothing was sent to the synth)", 6000);
}

// A slot holding nothing but a fresh "Init Patch" (or one a restore emptied) is not part of a
// project: saving it would only bring back an empty window.
bool MainComponent::isBlankSessionSlot(int slot) const {
  const auto* patch = slotPatches[slot].get();
  if (patch == nullptr)
    return true;
  return patch->getContainer(0).getModules().empty() && patch->getContainer(1).getModules().empty()
         && patch->getName() == Patch().getName() && patch->getComments().empty()
         && patch->patchNotes.isEmpty();
}

// Zoom of the whole interface (#105). Only the standalone app owns the desktop:
// as a plugin this would rescale the host's windows too.
void MainComponent::applyInterfaceScale(float scale) {
  if (!juce::JUCEApplicationBase::isStandaloneApp())
    return;
  auto& desktop = juce::Desktop::getInstance();
  // Never bigger than the screen can show Editor Options at: past that, the window that
  // changes the size is cut off and there is no way back. The display's area is in
  // scaled units, so it is turned back into real pixels with the scale in force now.
  if (const auto* display = desktop.getDisplays().getPrimaryDisplay()) {
    const auto area = display->userArea.toFloat() * desktop.getGlobalScaleFactor();
    const float fits = juce::jmin(area.getWidth() / 900.0f, area.getHeight() / 700.0f);
    if (scale > fits && fits >= 1.0f)
      scale = fits;
  }
  desktop.setGlobalScaleFactor(juce::jmax(1.0f, scale));
  std::cout << "[UI] Interface scale " << desktop.getGlobalScaleFactor() << std::endl;
}

void MainComponent::togglePresetBrowser() {
  // The browser is the right panel's Disk tab: with the panel folded away
  // (Ctrl+Shift+I) choosing the tab showed nothing at all (#107).
  mainLayout->setRightPanelVisible(true);
  mainLayout->getDiskPresetBrowser().setLibraryRoot(editorOptions.presetLibraryRoot);
  mainLayout->showDiskPresetBrowser();
}

void MainComponent::showPresetBrowser() {
  if (!presetBrowserWindow)
  {
    presetBrowserWindow = std::make_unique<PresetBrowserWindow>();

    presetBrowserWindow->onPatchChosen = [this](const juce::File& file) {
      openPatchFileWithChooser(file);
    };
    presetBrowserWindow->onSnippetChosen = [this](const juce::File& file) {
      importSnippetFromFile(activeSlot, file);
    };
    presetBrowserWindow->onSetChosen = [this](const juce::File& file) {
      loadSlotSet(file);
    };
    presetBrowserWindow->onChooseLibraryFolder = [this]() {
      choosePresetLibraryFolder();
    };
  }

  presetBrowserWindow->setLibraryRoot(editorOptions.presetLibraryRoot);

  auto* top = getTopLevelComponent();
  auto screen = top != nullptr ? top->localAreaToGlobal(top->getLocalBounds())
                               : juce::Rectangle<int>(100, 100, 1280, 800);
  presetBrowserWindow->setTopLeftPosition(
      screen.getX() + (screen.getWidth() - presetBrowserWindow->getWidth()) / 2,
      screen.getY() + (screen.getHeight() - presetBrowserWindow->getHeight()) / 2);
  presetBrowserWindow->addToDesktop(juce::ComponentPeer::windowHasDropShadow |
                                    juce::ComponentPeer::windowHasTitleBar);
  presetBrowserWindow->setVisible(true);
  presetBrowserWindow->toFront(true);
}

void MainComponent::showFloaterWindow(juce::DocumentWindow& window,
                                      const juce::String& settingsPrefix) {
  auto* settings = appProperties.getUserSettings();
  const int savedX = settings ? settings->getIntValue(settingsPrefix + "X", INT_MIN) : INT_MIN;
  const int savedY = settings ? settings->getIntValue(settingsPrefix + "Y", INT_MIN) : INT_MIN;

  if (settings && window.isResizable()) {
    const int savedW = settings->getIntValue(settingsPrefix + "W", 0);
    const int savedH = settings->getIntValue(settingsPrefix + "H", 0);
    if (savedW > 0 && savedH > 0)
      window.setSize(savedW, savedH);
  }

  if (savedX != INT_MIN && savedY != INT_MIN) {
    // Clamp to the display the floater was last on (falls back to the nearest
    // display if the monitor layout changed)
    auto userArea = juce::Desktop::getInstance().getDisplays()
                        .getDisplayForPoint({ savedX, savedY })->userArea;
    window.setTopLeftPosition(
        juce::jlimit(userArea.getX(), userArea.getRight() - window.getWidth(), savedX),
        juce::jlimit(userArea.getY(), userArea.getBottom() - window.getHeight(), savedY));
  } else {
    auto* top = getTopLevelComponent();
    auto screen = top != nullptr ? top->localAreaToGlobal(top->getLocalBounds())
                                 : juce::Rectangle<int>(100, 100, 1280, 800);
    window.setTopLeftPosition(
        screen.getX() + (screen.getWidth() - window.getWidth()) / 2,
        screen.getY() + (screen.getHeight() - window.getHeight()) / 2);
  }

  // DocumentWindow adds itself to the desktop with its own style flags;
  // passing manual flags to addToDesktop trips a TopLevelWindow assertion.
  window.setVisible(true);
  window.toFront(true);
  saveFloaterState();
}

// Free-mode geometry is stored as fractions of the work area rather than in
// pixels, so a layout still means the same thing after a panel is collapsed, the
// window is resized or the editor moves to a different monitor. In Auto mode the
// tiling recomputes everything from the open-slot mask, so only the mask matters.
void MainComponent::saveMdiLayout() {
  if (restoringMdiLayout || syncingSlotWindows)
    return;
  auto* settings = appProperties.getUserSettings();
  if (settings == nullptr || mainLayout == nullptr)
    return;

  auto& area = mainLayout->getPatchArea();
  const bool freeMode = area.getTileMode() == SlotMdiArea::TileMode::Free;

  uint32_t openMask = 0;
  for (int i = 0; i < numSlots; ++i)
    if (area.isSlotOpen(i))
      openMask |= (1u << i);

  settings->setValue("mdiOpenSlots", static_cast<int>(openMask));
  settings->setValue("mdiFocusedSlot", activeSlot);
  settings->setValue("mdiFreeLayout", freeMode);
  settings->setValue("mdiFocusMode", area.isFocusMode());
  settings->setValue("mdiTileOrder", area.getTileOrderString());

  // Only in Free mode, and only for slots that are actually on screen: writing
  // zeroes for a closed slot would restore as an empty rectangle.
  if (freeMode)
    for (int i = 0; i < numSlots; ++i) {
      const auto key = "mdiSlot" + SynthSlot::key(i);
      const auto bounds = area.getNormalisedSlotBounds(i);
      settings->setValue(key + "X", bounds.getX());
      settings->setValue(key + "Y", bounds.getY());
      settings->setValue(key + "W", bounds.getWidth());
      settings->setValue(key + "H", bounds.getHeight());
    }

  settings->saveIfNeeded();
}

void MainComponent::restoreMdiLayout() {
  // Whatever happens, stop suppressing saves on the way out — the flag starts
  // true so the constructor's own openSlot cannot overwrite the stored layout.
  struct Unsuppress {
    bool& flag;
    ~Unsuppress() { flag = false; }
  } unsuppress { restoringMdiLayout };

  auto* settings = appProperties.getUserSettings();
  if (settings == nullptr)
    return;

  auto& area = mainLayout->getPatchArea();

  // Which windows are open is the editor's own state and comes back as it was
  // left. Connecting reconciles it once against the synth's enabled slots
  // (reconcileSlotWindowsWithSynth), so a session started offline still opens
  // where the user left it rather than on an empty work area.
  {
    juce::String identity;
    for (int i = 0; i < numSlots; ++i)
      identity += SynthSlot::orderChar(i);
    area.setTileOrderString(settings->getValue("mdiTileOrder", identity));
  }

  // Default to the slot that is already open, so a first run and a corrupt or
  // empty mask both land somewhere sensible rather than on an empty work area.
  uint32_t openMask = static_cast<uint32_t>(settings->getIntValue("mdiOpenSlots", static_cast<int>(1u << activeSlot)));
  // Only Port 1's windows come back on their own: the other synths' open with the synths, when
  // they connect (reconcileSlotWindowsWithSynth), or the work area starts full of empty windows
  // for synths that are not there.
  // Editor Options can ask for the last session's windows instead, all of them.
  if (!editorOptions.restoreAllWindows)
    openMask &= (1u << kSlotsPerSynth) - 1;
  if (openMask == 0)
    openMask = 1u << SynthSlot::localOf(activeSlot);

  for (int i = 0; i < numSlots; ++i)
    if (openMask & (1u << i))
      area.openSlot(i);

  if (settings->getBoolValue("mdiFreeLayout", false)) {
    area.setTileMode(SlotMdiArea::TileMode::Free);
    for (int i = 0; i < numSlots; ++i) {
      const auto key = "mdiSlot" + SynthSlot::key(i);
      area.setNormalisedSlotBounds(i,
          { (float) settings->getDoubleValue(key + "X"),
            (float) settings->getDoubleValue(key + "Y"),
            (float) settings->getDoubleValue(key + "W"),
            (float) settings->getDoubleValue(key + "H") });
    }
  }

  std::cout << "[MDI] Restored layout: openMask=" << openMask
            << " free=" << settings->getBoolValue("mdiFreeLayout", false)
            << " open=" << mainLayout->getPatchArea().getNumOpenSlots()
            << " tileOrder=" << mainLayout->getPatchArea().getTileOrderString() << std::endl;

  const int focused = settings->getIntValue("mdiFocusedSlot", activeSlot);
  if (focused >= 0 && focused < numSlots && (openMask & (1u << focused)))
    switchToSlot(focused, /*notifySynth=*/false);

  // Last, so it maximises the slot that ended up focused.
  if (settings->getBoolValue("mdiFocusMode", false))
    area.setFocusMode(true);
}

// The synth's enable mask is "pinned + selected", and with nothing pinned that
// is a single slot which changes on every slot press. Following it live would
// close every window but one the moment the synth echoed a slot change, so it
// is consulted exactly once per connection: the work area adopts the slots the
// Nord currently has enabled, and from then on opening and closing sub-windows
// is the user's business alone.
void MainComponent::scheduleSlotWindowReconcile(int synth) {
  auto& state = synthState[static_cast<size_t>(synth)];
  if (state.windowsReconciled || state.windowsReconcileScheduled)
    return;

  state.windowsReconcileScheduled = true;

  // SlotsSelected (the mask) and SlotActivated (the focused slot) are separate
  // messages arriving in either order during the connect handshake. Let both
  // land before reconciling, or a mask processed first pairs with a stale
  // focused slot and leaves a spurious window open for the rest of the session.
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Timer::callAfterDelay(400, [safeThis, synth]() {
    if (safeThis == nullptr)
      return;
    auto& st = safeThis->synthState[static_cast<size_t>(synth)];
    if (!st.windowsReconcileScheduled)
      return;
    st.windowsReconcileScheduled = false;
    if (st.enableStateKnown)
      safeThis->reconcileSlotWindowsWithSynth(synth, st.lastEnabled);
  });
}

// Only the windows of this synth's slots: the others belong to the other synths.
void MainComponent::reconcileSlotWindowsWithSynth(int synth, const std::array<bool, 4>& enabled) {
  if (mainLayout == nullptr)
    return;

  synthState[static_cast<size_t>(synth)].windowsReconciled = true;

  auto& area = mainLayout->getPatchArea();
  const int first = SynthSlot::global(synth, 0);
  const int focused = SynthSlot::global(synth, juce::jlimit(0, kSlotsPerSynth - 1,
                                                            synthHub.synth(synth).getCurrentSlot()));

  uint32_t desiredMask = 1u << focused;  // focused slot must always remain reachable
  for (int l = 0; l < slotsOfSynth(synth); ++l)
    if (enabled[static_cast<size_t>(l)])
      desiredMask |= 1u << (first + l);

  uint32_t currentMask = 0;
  for (int l = 0; l < kSlotsPerSynth; ++l)
    if (area.isSlotOpen(first + l))
      currentMask |= 1u << (first + l);

  if (currentMask == desiredMask) {
    std::cout << "[MDI] Slot windows already match the synth: mask=" << desiredMask
              << std::endl;
    return;
  }

  {
    const juce::ScopedValueSetter<bool> syncGuard(syncingSlotWindows, true);
    // Reconciliation can close a window immediately after opening another one.
    // Animating that transient state leaves JUCE proxy snapshots alive while
    // their document windows are being removed.
    area.setAnimated(false);

    // Open first, so the work area is never momentarily empty while the stored
    // layout is being replaced by the synth's.
    {
      const juce::ScopedValueSetter<bool> focusGuard(inSlotFocusChange, true);
      for (int slot = first; slot < first + kSlotsPerSynth; ++slot)
        if ((desiredMask & (1u << slot)) != 0 && !area.isSlotOpen(slot))
          area.openSlot(slot);
    }

    // Adopt hardware focus before closing anything; onSlotClosed is suppressed
    // by syncGuard, so this reconciliation never sends a slot command back.
    if (synth == synthHub.activeSynth())
      switchToSlot(focused, /*notifySynth=*/false, /*bringOnScreen=*/false);

    for (int slot = first; slot < first + kSlotsPerSynth; ++slot)
      if ((desiredMask & (1u << slot)) == 0 && area.isSlotOpen(slot))
        area.closeSlot(slot);

    // A restored F11 state would leave the newly opened windows underneath the
    // maximised one, where they look lost. Reconciling changed the layout, so
    // show it.
    if (area.isFocusMode() && area.getNumOpenSlots() > 1)
      area.setFocusMode(false);

    // Slots opened here still need their saved Free geometry; Auto mode has
    // already tiled itself from desiredMask.
    if (area.getTileMode() == SlotMdiArea::TileMode::Free)
      if (auto* settings = appProperties.getUserSettings())
        for (int slot = 0; slot < numSlots; ++slot) {
          if (!area.isSlotOpen(slot)) continue;
          const auto key = "mdiSlot" + SynthSlot::key(slot);
          area.setNormalisedSlotBounds(slot,
              { (float) settings->getDoubleValue(key + "X"),
                (float) settings->getDoubleValue(key + "Y"),
                (float) settings->getDoubleValue(key + "W"),
                (float) settings->getDoubleValue(key + "H") });
        }

    area.setAnimated(editorOptions.animateTiling);
  }

  saveMdiLayout();
  std::cout << "[MDI] Reconciled slot windows with the synth: mask=" << desiredMask
            << " focused=" << SynthSlot::label(focused)
            << " open=" << area.getNumOpenSlots() << std::endl;
}

void MainComponent::saveFloaterState() {
  auto* settings = appProperties.getUserSettings();
  if (settings == nullptr)
    return;

  auto save = [settings](juce::DocumentWindow* window, const juce::String& prefix) {
    if (window == nullptr) return;
    settings->setValue(prefix + "X", window->getX());
    settings->setValue(prefix + "Y", window->getY());
    settings->setValue(prefix + "Open", window->isVisible());
    if (window->isResizable()) {
      settings->setValue(prefix + "W", window->getWidth());
      settings->setValue(prefix + "H", window->getHeight());
    }
  };
  save(knobFloaterWindow.get(), "knobFloater");
  save(keyboardFloaterWindow.get(), "keyboardFloater");
  save(patchNotesFloaterWindow.get(), "patchNotesFloater");
  save(mutatorWindow.get(), "mutatorFloater");
  save(sysexMonitorWindow.get(), "sysexMonitor");
  // The slotWindowA..D keys are deliberately not written any more: the slots
  // are sub-windows now, and their layout is persisted by phase 4 of the MDI
  // plan against the work area rather than against screen coordinates.
  settings->saveIfNeeded();
}

void MainComponent::restoreFloaterWindows() {
  auto* settings = appProperties.getUserSettings();
  if (settings == nullptr)
    return;

  if (settings->getBoolValue("knobFloaterOpen", false))
    toggleKnobFloater();
  if (settings->getBoolValue("keyboardFloaterOpen", false))
    toggleKeyboardFloater();
  if (settings->getBoolValue("patchNotesFloaterOpen", false))
    togglePatchNotesFloater();
  if (settings->getBoolValue("mutatorFloaterOpen", false))
    toggleMutatorWindow();
  if (settings->getBoolValue("sysexMonitorOpen", false))
    toggleSysexMonitor();
}

void MainComponent::toggleKnobFloater() {
  if (knobFloaterWindow && knobFloaterWindow->isVisible()) {
    knobFloaterWindow->setVisible(false);
    saveFloaterState();
    return;
  }

  if (!knobFloaterWindow) {
    knobFloaterWindow = std::make_unique<KnobFloaterWindow>();
    knobFloaterWindow->onClosed = [this]() { saveFloaterState(); };
    knobFloaterWindow->onGlobalKey =
        [this](const juce::KeyPress& k) { return handleFloaterShortcut(k); };

    // Same path as the canvas parameter callbacks (live change + undo on drag end)
    knobFloaterWindow->onParameterChanged =
        [this](int section, int moduleId, int parameterId, int value) {
          synthHub.sendParameterFromUser(activeSlot, section, moduleId, parameterId, value);
          canvasFor(activeSlot).repaintCanvas();
        };
    knobFloaterWindow->onParameterDragComplete =
        [this](int section, int moduleId, int parameterId, int oldValue, int newValue) {
          if (!undoContext()) return;
          undoManager().beginNewTransaction("Parameter Change");
          undoManager().perform(new ParameterChangeAction(
              *undoContext(), section, moduleId, parameterId, oldValue, newValue));
        };
    knobFloaterWindow->onMorphChanged = [this](int morphIndex, int value) {
      synthHub.sendParameterFromUser(activeSlot, 2, 1, morphIndex, value);
      mainLayout->getHeaderBar().repaint();
    };
    knobFloaterWindow->onReassignRequested = [this](int fromKnob, int toKnob) {
      if (!currentPatch() || !undoContext()) return;
      const auto& ka = currentPatch()->knobAssignments[static_cast<size_t>(fromKnob)];
      if (!ka.assigned) return;
      undoManager().beginNewTransaction("Knob Reassign");
      undoManager().perform(new KnobAssignAction(
          *undoContext(), ka.section, ka.module, ka.param, toKnob, fromKnob));
    };
  }

  knobFloaterWindow->applyTheme();
  knobFloaterWindow->setKnobScheme(activeCanvas().getTheme());
  knobFloaterWindow->setPatch(currentPatch().get());
  showFloaterWindow(*knobFloaterWindow, "knobFloater");
}

void MainComponent::toggleKeyboardFloater() {
  if (keyboardFloaterWindow && keyboardFloaterWindow->isVisible()) {
    keyboardFloaterWindow->allNotesOff();
    keyboardFloaterWindow->setVisible(false);
    saveFloaterState();
    return;
  }

  ensureKeyboardFloater();
  showFloaterWindow(*keyboardFloaterWindow, "keyboardFloater");
}

void MainComponent::ensureKeyboardFloater() {
  if (!keyboardFloaterWindow) {
    keyboardFloaterWindow = std::make_unique<KeyboardFloaterWindow>();
    keyboardFloaterWindow->onClosed = [this]() { saveFloaterState(); };
    keyboardFloaterWindow->onGlobalKey =
        [this](const juce::KeyPress& k) { return handleFloaterShortcut(k); };

    // The release goes to the synth that took the note, not to the one on screen when the
    // key comes up: switching synths with a key held left the first one sounding.
    keyboardFloaterWindow->onNoteOn = [this](int note, int velocity) {
      if (note < 0 || note > 127) return;
      const int synth = synthHub.activeSynth();
      keyboardNoteSynth[static_cast<size_t>(note)] = synth;
      synthHub.synth(synth).sendNoteOn(note, velocity);
    };
    keyboardFloaterWindow->onNoteOff = [this](int note) {
      if (note < 0 || note > 127) return;
      auto& owner = keyboardNoteSynth[static_cast<size_t>(note)];
      const int synth = owner >= 0 ? owner : synthHub.activeSynth();
      owner = -1;
      synthHub.synth(synth).sendNoteOff(note);
    };
    keyboardFloaterWindow->onOctaveChanged = [this](const juce::String& c) {
      if (mainLayout)
        mainLayout->getStatusBar().showMessage("Keyboard octave: A plays " + c, 2000);
    };
  }

  keyboardFloaterWindow->applyTheme();
}

// Caps Lock turns the computer keyboard into a keyboard for the synth (issue #124). The
// floater plays the notes whether it is open or not, so DRONE, REPEAT and its octave
// apply; open, it lights the keys as they sound. Text fields take their keys first, so
// typing a name with Caps Lock on still types.
bool MainComponent::playComputerKey(const juce::KeyPress& key) {
  if (!juce::JUCEApplicationBase::isStandaloneApp())
    return false;
  if (!CapsLock::silences(key)) {
    if (ComputerKeys::offsetForKey(key.getKeyCode()) != -1 && !CapsLock::isOn())
      computerKeysAnnounced = false;  // Caps Lock off: say it again next time
    return false;
  }
  // The other letters and the digits do nothing: a slip while playing is not a shortcut (#127)
  if (ComputerKeys::offsetForKey(key.getKeyCode()) == -1)
    return true;
  ensureKeyboardFloater();
  keyboardFloaterWindow->playComputerKey(key);
  if (!computerKeysAnnounced && mainLayout) {
    mainLayout->getStatusBar().showMessage(
        "Caps Lock: the computer keyboard plays the synth (A-W-S... notes, Z/X octave)", 4000);
    computerKeysAnnounced = true;
  }
  return true;
}

void MainComponent::togglePatchNotesFloater() {
  if (patchNotesFloaterWindow && patchNotesFloaterWindow->isVisible()) {
    patchNotesFloaterWindow->setVisible(false);
    saveFloaterState();
    return;
  }

  if (!patchNotesFloaterWindow) {
    patchNotesFloaterWindow = std::make_unique<PatchNotesFloaterWindow>();
    patchNotesFloaterWindow->onClosed = [this]() { saveFloaterState(); };
    patchNotesFloaterWindow->onGlobalKey =
        [this](const juce::KeyPress& k) { return handleFloaterShortcut(k); };
  }

  patchNotesFloaterWindow->applyTheme();
  patchNotesFloaterWindow->setPatch(currentPatch().get());
  showFloaterWindow(*patchNotesFloaterWindow, "patchNotesFloater");
}

bool MainComponent::handleFloaterShortcut(const juce::KeyPress& key) {
  if (playComputerKey(key))
    return true;
  // What a floater or a slot window forwards: the slots, the floaters and the theme, so they
  // work while one of those has the keyboard focus instead of only the main window.
  using Shortcuts::Action;
  const auto action = Shortcuts::match(key, Shortcuts::Scope::Editor);
  for (int i = 0; i < kSlotsPerSynth; ++i)
    if (static_cast<int>(action) == static_cast<int>(Action::SlotA) + i) {
      switchToSlot(SynthSlot::global(synthHub.activeSynth(), i));
      return true;
    }
  if (action == Action::KnobFloater)     { toggleKnobFloater();       return true; }
  if (action == Action::KeyboardFloater) { toggleKeyboardFloater();   return true; }
  if (action == Action::PatchNotes)      { togglePatchNotesFloater(); return true; }
  if (action == Action::PatchMutator)    { toggleMutatorWindow();     return true; }
  if (action == Action::SysexMonitor)    { toggleSysexMonitor();      return true; }
  if (action == Action::CycleTheme)      { cycleUiThemeFromKey();     return true; }
  return false;
}

void MainComponent::toggleMutatorWindow() {
  std::cout << "[MUT] toggleMutatorWindow, visible="
            << (mutatorWindow && mutatorWindow->isVisible()) << std::endl;
  if (mutatorWindow && mutatorWindow->isVisible()) {
    mutatorWindow->setVisible(false);
    PatchCanvas::setMutatorMode(false);
    mainLayout->getHeaderBar().setMutatorOpen(false);
    repaintAllCanvases();
    saveFloaterState();
    return;
  }

  if (!mutatorWindow) {
    mutatorWindow = std::make_unique<MutatorWindow>();
    mutatorWindow->onGlobalKey =
        [this](const juce::KeyPress& k) { return handleFloaterShortcut(k); };
    mutatorWindow->getPanel().onComputerKey =
        [this](const juce::KeyPress& k) { return playComputerKey(k); };
    mutatorWindow->onClosed = [this]() {
      PatchCanvas::setMutatorMode(false);
      mainLayout->getHeaderBar().setMutatorOpen(false);
      repaintAllCanvases();
      saveFloaterState();
    };

    auto& panel = mutatorWindow->getPanel();

    panel.onCaptureCurrent = [this]() -> ParamSnapshot {
      if (!currentPatch()) return {};
      return Mutator::captureCurrent(*currentPatch());
    };

    panel.onGenerate = [this](MutatorPanel::GenOp op,
                              const ParamSnapshot& mother,
                              const ParamSnapshot& father,
                              const MutatorPanel::GenParams& gp) -> ParamSnapshot {
      if (!currentPatch()) return {};
      return MutatorPanel::generateFor(*currentPatch(), op, mother, father, gp);
    };

    panel.onAudition = [this](const ParamSnapshot& snap, float seconds) {
      // Debounce: rapid clicks would needlessly churn the coalescing param queue
      static juce::uint32 lastAuditionMs = 0;
      const auto now = juce::Time::getMillisecondCounter();
      if (now - lastAuditionMs < 150) return;
      lastAuditionMs = now;
      if (seconds > 0.01f)
        startInterpolationTo(snap, seconds, -1);
      else
        applySnapshot(snap, "Mutator Audition");
    };

    panel.onModuleTypes = [this]() -> Mutator::ModuleTypes {
      if (!currentPatch()) return {};
      return Mutator::moduleTypes(*currentPatch());
    };

    // The G2 keeps its variations in line with the patch too
    panel.onLayoutChanged = [this](const Mutator::ModuleTypes& before,
                                   const Mutator::ModuleTypes& now) {
      if (!currentPatch()) return;
      const auto current = Mutator::captureCurrent(*currentPatch());
      for (auto& slot : variations[activeSlot].slots)
        slot = Mutator::conform(slot, current, before, now);
      mutatorWindow->getPanel().setVariations(variations[activeSlot]);
    };

    panel.onStoreToVariation = [this](int index, const ParamSnapshot& snap) {
      if (!currentPatch() || index < 0 || index >= PatchVariations::kNumSlots || !snap.filled)
        return;
      variations[activeSlot].slots[index] = snap;
      refreshSnapshotUi();
      mainLayout->getStatusBar().showMessage(
          "Mutator sound stored to Variation " + juce::String(index + 1), 2000);
    };
  }

  mutatorWindow->applyTheme();
  mutatorWindow->getPanel().setVariations(variations[activeSlot]);
  PatchCanvas::setMutatorMode(true);
  mainLayout->getHeaderBar().setMutatorOpen(true);
  repaintAllCanvases();
  showFloaterWindow(*mutatorWindow, "mutatorFloater");
}

void MainComponent::toggleSysexMonitor() {
  if (sysexMonitorWindow && sysexMonitorWindow->isVisible()) {
    sysexMonitorWindow->setVisible(false);  // stops capture+polling (zero overhead)
    saveFloaterState();
    return;
  }

  if (!sysexMonitorWindow) {
    sysexMonitorWindow = std::make_unique<SysexMonitorWindow>();
    sysexMonitorWindow->onClosed = [this]() { saveFloaterState(); };
    sysexMonitorWindow->onGlobalKey =
        [this](const juce::KeyPress& k) { return handleFloaterShortcut(k); };
  }

  sysexMonitorWindow->applyTheme();
  showFloaterWindow(*sysexMonitorWindow, "sysexMonitor");
}

PatchCanvasComponent& MainComponent::canvasFor(int slot) {
  jassert(slot >= 0 && slot < numSlots);
  return mainLayout->getPatchArea().getCanvas(juce::jlimit(0, numSlots - 1, slot));
}

PatchCanvasComponent& MainComponent::activeCanvas() {
  return canvasFor(activeSlot);
}

void MainComponent::repaintAllCanvases() {
  mainLayout->getPatchArea().forEachCanvas(
      [](int, PatchCanvasComponent& c) { c.repaintCanvas(); });
}

// Editing wiring for one slot's canvas, called once per slot at startup for all
// four, on screen or not. Every action reads slotPatches[slot] /
// slotUndoManagers[slot] / slotUndoContexts[slot] directly rather than the
// currentPatch() / undoManager() / undoContext() accessors, which resolve
// through activeSlot.
//
// That is the point of the MDI change (docs/MDI_PLAN.md): once several canvases
// are visible there is no 1:1 relation between the canvas that fired a callback
// and the slot the user is looking at, so resolving through activeSlot stops
// being correct by construction. With the slot captured here instead, a
// sendParameter or an undo lands on the right slot wherever focus happens to be,
// which is also why the focus timing does not have to be won narrowly.
//
// The shared surfaces (inspector, header bar, browsers, status bar) stay wired
// once in the constructor against activeSlot; this function reaches them only
// through the `slot == activeSlot` guards below.
void MainComponent::wireSlotView(int slot) {
  auto& canvas = canvasFor(slot);
  canvas.setComputerKeyCallback(
      [this](const juce::KeyPress& key) { return playComputerKey(key); });

  auto patch   = [this, slot]() -> Patch* { return slotPatches[slot].get(); };
  auto ctx     = [this, slot]() -> UndoContext* { return slotUndoContexts[slot].get(); };
  auto undoMgr = [this, slot]() -> juce::UndoManager& { return slotUndoManagers[slot]; };

  // The cost meter lives on the shared header bar, so it only moves when this
  // slot is the one the header bar is showing.
  auto updateLoad = [this, slot]() {
    if (slot == activeSlot) updateDspLoadDisplay();
  };

  // Selection -> the shared inspector. Clicking a sub-window both focuses it and
  // selects in it, so the inspector follows; a programmatic selection change in
  // a slot the inspector is not bound to must leave it alone.
  canvas.setModuleSelectedCallback([this, slot](Module* module, int section) {
    if (slot != activeSlot) return;
    if (module) mainLayout->getInspector().setModule(module, section);
    else        mainLayout->getInspector().clearModule();
  });

  canvas.setPresetLibrary(&modulePresets);

  // Greyed out, with a notice over the patch: the modules this slot's synth has not got. Only
  // while one is connected; with none, nothing is known to be missing.
  canvas.setModuleMissing([this, slot](const ModuleDescriptor& d) {
    static const bool pretend = juce::SystemStats::getEnvironmentVariable("NME_SNAPSHOT_MODS", {}) == "missing";
    return d.layer && (pretend || (synthHub.isConnectedSlot(slot) && !slotTakesModule(slot, d)));
  });

  // Canvas -> synth (live parameter changes)
  canvas.setParameterChangeCallback([this, slot](int section, int moduleId, int parameterId, int value) {
    synthHub.sendParameterFromUser(slot, section, moduleId, parameterId, value);
    if (slot == activeSlot) {
      // The inspector lists the selected module's values, so a knob turned on
      // the canvas has to read true there as it moves.
      mainLayout->getInspector().repaintValues();
      if (knobFloaterWindow && knobFloaterWindow->isVisible())
        knobFloaterWindow->refresh();
    }
  });

  // Canvas -> undo (structural edits). Parameter drags fire once on mouseUp
  // with old+new, so the whole drag is one undo step.
  canvas.setParameterDragCompleteCallback([ctx, undoMgr]
      (int section, int moduleId, int parameterId, int oldValue, int newValue) {
    if (!ctx()) return;
    undoMgr().beginNewTransaction("Parameter Change");
    undoMgr().perform(new ParameterChangeAction(*ctx(), section, moduleId, parameterId, oldValue, newValue));
  });
  // Display-only parameters (frequency units, sequencer zoom): stored in the
  // patch, never put on the wire.
  canvas.setCustomParameterChangeCallback([ctx, undoMgr]
      (int section, int moduleId, int parameterId, int oldValue, int newValue) {
    if (!ctx()) return;
    undoMgr().beginNewTransaction("Display Change");
    undoMgr().perform(new CustomParameterChangeAction(*ctx(), section, moduleId, parameterId, oldValue, newValue));
  });
  canvas.setModuleDropCallback([this, slot, patch, ctx, undoMgr, updateLoad]
      (int typeId, int section, int gridX, int gridY, const juce::String& name) {
    if (!patch() || !ctx()) return;
    if (!slotTakesTypes(slot, {typeId})) return;
    // A transient message, NOT setConnectionStatus: this label is the
    // persistent status line, so an error posted there outlived its moment
    // by whole sessions (issue #65).
    if (!undoMgr().perform(new AddModuleAction(*ctx(), section, typeId, gridX, gridY, name)))
      mainLayout->getStatusBar().showMessage(
          "ERROR: Failed to add module - check synth memory/limits", 6000);
    updateLoad();
  });
  canvas.setDeleteModuleCallback([patch, ctx, undoMgr, updateLoad](int section, Module* module) {
    if (!patch() || !ctx() || !module) return;
    undoMgr().perform(new DeleteModuleAction(*ctx(), section, module));
    updateLoad();
  });
  // The canvas has already opened the transaction and dropped its selection.
  canvas.setReplaceModuleCallback([this, slot, patch, ctx, undoMgr, updateLoad]
      (int section, Module* module, int newTypeId) {
    if (!patch() || !ctx() || !module) return;
    const auto* newDesc = moduleDescs.getModuleByIndex(newTypeId);
    if (newDesc == nullptr) return;
    const juce::String oldName = module->getDescriptor()->name;
    prepareSlotModuleDeletion(slot);

    auto* action = new ReplaceModuleAction(*ctx(), section, module, newTypeId);
    const int droppedCables = action->getDroppedCables();
    const int droppedAssignments = action->getDroppedAssignments();
    if (!undoMgr().perform(action)) {
      mainLayout->getStatusBar().showMessage(
          "Cannot replace " + oldName + " with " + newDesc->name
          + ": no room below it in the column, or the module limit is reached", 6000);
      updateLoad();
      return;
    }

    juce::String message = "Replaced " + oldName + " with " + newDesc->name;
    if (droppedCables > 0)
      message << " - " << droppedCables << (droppedCables == 1 ? " cable" : " cables") << " dropped";
    if (droppedAssignments > 0)
      message << " - " << droppedAssignments
              << (droppedAssignments == 1 ? " assignment" : " assignments") << " dropped";
    mainLayout->getStatusBar().showMessage(message, 6000);
    updateLoad();
  });
  canvas.setModuleMoveCallback([patch, ctx, undoMgr]
      (int section, int moduleIndex, juce::Point<int> oldPos, juce::Point<int> newPos) {
    if (!patch() || !ctx()) return;
    undoMgr().perform(new MoveModuleAction(*ctx(), section, moduleIndex, oldPos, newPos));
  });
  canvas.setRenameModuleCallback([patch, ctx, undoMgr](int section, Module* module,
                                     const juce::String& oldName, const juce::String& newName) {
    if (!patch() || !ctx() || !module) return;
    undoMgr().beginNewTransaction("Rename Module");
    undoMgr().perform(new RenameModuleAction(
        *ctx(), section, module->getContainerIndex(), oldName, newName));
  });
  // Editor text notes. They exist only here, so none of these talk to the synth;
  // what they do instead is mark the slot's extras for writing to the library,
  // which is what lets the notes come back when the patch is read off the wire.
  canvas.setCommentAddCallback([this, slot, patch, ctx, undoMgr](int section, int gridX, int gridY) {
    if (!patch() || !ctx()) return;
    undoMgr().beginNewTransaction("Add Comment");
    undoMgr().perform(new AddCommentAction(*ctx(), section, gridX, gridY,
                                           PatchCanvas::commentDefaultHeight, juce::String(),
                                           PatchCanvas::commentDefaultWidth));
    markExtrasDirty(slot);
  });
  // Moving and deleting open no transaction of their own: a note can be moved
  // or deleted as part of a selection that also holds modules, and the canvas
  // opens one transaction for the whole gesture before calling either.
  canvas.setCommentMoveCallback([this, slot, patch, ctx, undoMgr]
      (int commentId, juce::Point<int> oldPos, juce::Point<int> newPos) {
    if (!patch() || !ctx()) return;
    undoMgr().perform(new MoveCommentAction(*ctx(), commentId, oldPos, newPos));
    markExtrasDirty(slot);
  });
  canvas.setCommentTextCallback([this, slot, patch, ctx, undoMgr]
      (int commentId, const juce::String& oldText, const juce::String& newText) {
    if (!patch() || !ctx()) return;
    undoMgr().beginNewTransaction("Edit Comment");
    undoMgr().perform(new EditCommentTextAction(*ctx(), commentId, oldText, newText));
    markExtrasDirty(slot);
  });
  // Pasting and duplicating create notes inside the transaction the paste has
  // already opened, so the whole block is one Ctrl+Z. That is the only thing
  // that sets this apart from the Add callback above.
  canvas.setCommentCreateCallback([this, slot, patch, ctx, undoMgr]
      (int section, int gridX, int gridY, int width, int height, const juce::String& text) {
    if (!patch() || !ctx()) return;
    undoMgr().perform(new AddCommentAction(*ctx(), section, gridX, gridY,
                                           height, text, width));
    markExtrasDirty(slot);
  });
  canvas.setCommentDeleteCallback([this, slot, patch, ctx, undoMgr](int commentId) {
    if (!patch() || !ctx()) return;
    undoMgr().perform(new DeleteCommentAction(*ctx(), commentId));
    markExtrasDirty(slot);
  });
  canvas.setCommentResizeCallback([this, slot, patch, ctx, undoMgr]
      (int commentId, juce::Rectangle<int> oldRect, juce::Rectangle<int> newRect) {
    if (!patch() || !ctx()) return;
    undoMgr().beginNewTransaction("Resize Comment");
    undoMgr().perform(new ResizeCommentAction(*ctx(), commentId, oldRect, newRect));
    markExtrasDirty(slot);
  });

  canvas.setMorphAssignCallback([patch, ctx, undoMgr]
      (int section, int moduleId, int paramId, int morphGroup) {
    if (!patch() || !ctx()) return;
    int oldGroup = -1, oldRange = 0;
    for (auto& ma : patch()->morphAssignments)
      if (ma.section == section && ma.module == moduleId && ma.param == paramId)
      { oldGroup = ma.morph; oldRange = ma.range; break; }
    undoMgr().beginNewTransaction("Morph Assign");
    undoMgr().perform(new MorphAssignAction(*ctx(), section, moduleId, paramId, morphGroup, oldGroup, oldRange));
  });
  canvas.setMorphRangeChangeCallback([patch, ctx, undoMgr]
      (int section, int moduleId, int paramId, int span, int direction) {
    if (!patch() || !ctx()) return;
    int newSignedRange = (direction == 0) ? span : -span;
    int oldSignedRange = 0;
    for (auto& ma : patch()->morphAssignments)
      if (ma.section == section && ma.module == moduleId && ma.param == paramId)
      { oldSignedRange = ma.range; break; }
    undoMgr().beginNewTransaction("Morph Range");
    undoMgr().perform(new MorphRangeChangeAction(*ctx(), section, moduleId, paramId, oldSignedRange, newSignedRange));
  });
  canvas.setKnobAssignCallback([patch, ctx, undoMgr]
      (int section, int moduleId, int paramId, int knobIndex) {
    if (!patch() || !ctx()) return;
    int prevKnob = -1;
    for (int k = 0; k < 23; ++k) {
      auto& ka = patch()->knobAssignments[static_cast<size_t>(k)];
      if (ka.assigned && ka.section == section && ka.module == moduleId && ka.param == paramId)
      { prevKnob = k; break; }
    }
    if (knobIndex == prevKnob) return;  // no-op
    undoMgr().beginNewTransaction("Knob Assign");
    undoMgr().perform(new KnobAssignAction(*ctx(), section, moduleId, paramId, knobIndex, prevKnob));
  });
  canvas.setMidiCtrlAssignCallback([patch, ctx, undoMgr]
      (int section, int moduleId, int paramId, int midiCC) {
    if (patch() && ctx())
      assignMidiController(undoMgr(), *ctx(), section, moduleId, paramId, midiCC);
  });
  canvas.setCableCreatedCallback([patch, ctx, undoMgr]
      (int section, int outModIdx, int outConnIdx, bool outIsOut,
       int inModIdx, int inConnIdx, bool inIsOut) {
    if (!patch() || !ctx()) return;
    undoMgr().perform(new AddCableAction(*ctx(), section,
        outModIdx, outConnIdx, outIsOut, inModIdx, inConnIdx, inIsOut, true));
  });
  canvas.setCableDeletedCallback([patch, ctx, undoMgr]
      (int section, int outModIdx, int outConnIdx, bool outIsOut,
       int inModIdx, int inConnIdx, bool inIsOut) {
    if (!patch() || !ctx()) return;
    undoMgr().perform(new DeleteCableAction(*ctx(), section,
        outModIdx, outConnIdx, outIsOut, inModIdx, inConnIdx, inIsOut, true));
  });

  canvas.setInitModuleCallback([this, slot](int section, Module* module) {
    initializeModule(slot, section, module);
  });

  canvas.setSnippetSaveCallback([this](SnipData snip) { saveSnippet(std::move(snip)); });
  canvas.setSnippetDropCallback([this, slot](const juce::File& file, int, int gridX, int gridY) {
    importSnippetFromFile(slot, file, gridX, gridY);
  });

  // Paste and Duplicate insert a block of modules the same way the snippet
  // browser does, so they go through the same undoable action.
  canvas.setSnippetInsertCallback(
      [this, slot, patch, ctx, undoMgr, updateLoad](SnipData snip, int section, int offsetX, int offsetY) {
        std::vector<std::pair<int, int>> created;
        if (!patch() || !ctx()) return created;
        std::vector<int> types;
        for (const auto& e : snip.entries) types.push_back(e.typeIndex);
        if (!slotTakesTypes(slot, types)) return created;

        // perform() takes the action over and deletes it when it fails, so the
        // bare pointer is only good to read once it has reported success.
        auto* action = new InsertSnippetAction(*ctx(), std::move(snip),
                                              offsetX, offsetY, section);
        if (undoMgr().perform(action))
          created = action->getCreatedIndices();
        updateLoad();
        return created;
      });

  // Undo/redo keyboard shortcuts (Ctrl+Z / Ctrl+Shift+Z), scoped to this slot
  canvas.setUndoCallback([this, slot, updateLoad]() {
    runUndoRestoringSelection(slot, /*redo=*/false);
    updateLoad();
  });
  canvas.setRedoCallback([this, slot, updateLoad]() {
    runUndoRestoringSelection(slot, /*redo=*/true);
    updateLoad();
  });
  canvas.setUndoManager(&slotUndoManagers[slot]);

  canvas.setFileCommandCallback([this, slot](const juce::String& cmd) {
    handleSlotFileCommand(slot, cmd);
  });
}

// File/edit shortcuts arriving from a slot's canvas. The ones that name a patch
// act on that canvas's slot; the rest are editor-wide.
void MainComponent::handleSlotFileCommand(int slot, const juce::String& cmd) {
  // New and Open have no unambiguous per-canvas meaning — they ask "into which
  // slot?", which Open answers with its own chooser — so both stay on the
  // active slot.
  if (cmd == "new")   newPatch();
  else if (cmd == "open")  openPatch();
  else if (cmd == "save")   saveSlotPatch(slot);
  else if (cmd == "saveAs") saveSlotPatchAs(slot);
  else if (cmd == "randomize")         randomizeSlotParameters(slot, canvasFor(slot), false);
  else if (cmd == "randomizeGaussian") randomizeSlotParameters(slot, canvasFor(slot), true);
  else if (cmd == "patchSettings") showPatchSettingsDialog();
  else if (cmd == "synthSettings") showSynthSettingsDialog();
  else if (cmd == "presetBrowser") togglePresetBrowser();
  else if (cmd.startsWith("slot")) switchToSlot(cmd.getTrailingIntValue());
  else if (cmd.startsWith("floater")) {
    switch (cmd.getTrailingIntValue()) {
      case 0: toggleKnobFloater(); break;
      case 1: toggleKeyboardFloater(); break;
      case 2: togglePatchNotesFloater(); break;
      case 3: toggleMutatorWindow(); break;
    }
  }
}
void MainComponent::handleConnectionRequest(int synth, const juce::String &inputId,
                                            const juce::String &outputId) {
  synthState[static_cast<size_t>(synth)].lastInputId = inputId;
  synthState[static_cast<size_t>(synth)].lastOutputId = outputId;
  synthHub.synth(synth).connect(inputId, outputId);
}

bool MainComponent::refetchSlotFromSynth(int slot, juce::String &error) {
  if (!synthHub.active().isConnected()) {
    error = "No synth connected";
    return false;
  }
  if (slot < 0 || slot >= numSlots) {
    error = "slot must be 0-3";
    return false;
  }
  if (synthHub.active().isFetchingPatch() || synthHub.active().isUploadingPatch()) {
    error = "A patch transfer is already in flight; retry when get_synth_status says it is idle";
    return false;
  }
  synthHub.requestPatch(slot);
  return true;
}

void MainComponent::handleDisconnectionRequest(int synth) {
  // Release any held virtual-keyboard notes while the port is still open
  if (keyboardFloaterWindow)
    keyboardFloaterWindow->allNotesOff();
  synthHub.synth(synth).disconnect();
}

void MainComponent::onConnectionStatusChanged(
    int synth, const ConnectionManager::Status &status) {
  bool connected = (status.state == ConnectionManager::State::Connected);
  auto& state = synthState[static_cast<size_t>(synth)];
  const bool isActive = (synth == synthHub.activeSynth());
  if (isActive)
    refreshModsForActiveSynth();   // a G1-Mods OS says so on connecting
  refreshMissingModules();
  // A Micro Modular has one slot: its row in the slot bar shows one button.
  mainLayout->getSlotBar().setSlotCount(synth, slotsOfSynth(synth));
  {
    auto* info = new juce::DynamicObject();
    info->setProperty("state", connected ? "connected"
                               : status.state == ConnectionManager::State::Connecting ? "connecting"
                                                                                      : "disconnected");
    info->setProperty("message", status.message);
    info->setProperty("synth", synth);
    mcpEventLog.record("connection", -1, juce::var(info));
  }
  // Without this the dialog kept the state it opened with: Connect stayed Connect
  // after the handshake, and a lost connection still offered Disconnect.
  if (midiSettingsDialog != nullptr)
    midiSettingsDialog->setPortStatus(synth, status);
  if (!connected) {
    // Some of what follows is only for a connection that is really closed: a synth that is slow
    // to answer is "Disconnected" with its ports (or link) still open, and answers later.
    const bool portsGone = !synthHub.synth(synth).hasOpenPorts();
    if (portsGone) {
      state.autoNameTried = false;
      state.pendingAutoName.clear();
      state.autoNameAttempts = 0;
    }

    // Reconciling with the synth is a once-per-connection thing, so losing the
    // connection arms it again for the next one.
    state.enableStateKnown = false;
    // The next synth to answer may be a different one (a real G1, then G1-Emu):
    // its name must not be reported until its own settings arrive.
    state.settingsKnown = false;
    // Nor can the slots be taken to match it. Until a slot is fetched again it
    // is LOCAL and sends nothing: switching from G1-Emu to a real G1 left slot A
    // showing the emulator's patch, not LOCAL and with its synchronizer on, for
    // the seconds before the fetch, so an edit then went to the real synth's
    // own patch in that slot. Only this synth's slots: the others are still talking.
    for (int l = 0; l < kSlotsPerSynth; ++l) {
      const int s = SynthSlot::global(synth, l);
      if (!slotPatches[s])
        continue;
      slotSynchronizers[s].reset();
      setSlotLocal(s, true);
    }
    state.windowsReconciled = false;
    state.windowsReconcileScheduled = false;

    // A synth that is gone takes its windows with it (Port 1's stay: it is the editor's own
    // work area even with no synth). They come back when it connects again.
    if (synth > 0 && status.state == ConnectionManager::State::Disconnected && portsGone
        && mainLayout != nullptr && !editorOptions.restoreAllWindows) {
      auto& area = mainLayout->getPatchArea();
      const juce::ScopedValueSetter<bool> syncGuard(syncingSlotWindows, true);
      for (int l = 0; l < kSlotsPerSynth; ++l) {
        const int s = SynthSlot::global(synth, l);
        if (area.isSlotOpen(s) && area.getNumOpenSlots() > 1)
          area.closeSlot(s);
      }
    }

    // An emulator this editor connected by itself is gone (closed, or its plugin instance
    // removed): its port is switched off again, so its row goes and the next one can take it.
    if (status.state == ConnectionManager::State::Disconnected && portsGone
        && DirectLink::isDeviceId(state.lastInputId))
      if (auto* st = appProperties.getUserSettings())
        if (st->getBoolValue(portKey("midiAutoPort", synth), false)) {
          st->setValue(portKey("midiEnabled", synth), false);
          st->setValue(portKey("midiAutoOff", synth), true);
          st->saveIfNeeded();
          // If it was the synth being edited, the editor moves to one that is still there
          // (Port 1 when none is), after this notification has been dealt with.
          if (synth == synthHub.activeSynth()) {
            juce::Component::SafePointer<MainComponent> safeThis(this);
            juce::MessageManager::callAsync([safeThis, synth] {
              if (safeThis == nullptr || safeThis->synthHub.activeSynth() != synth
                  || safeThis->synthHub.synth(synth).isConnected())
                return;
              int target = 0;
              for (int other = 0; other < kMaxSynths; ++other)
                if (other != synth && safeThis->synthHub.synth(other).isConnected()) {
                  target = other;
                  break;
                }
              if (target == synth)
                return;
              auto& cm = safeThis->synthHub.synth(target);
              safeThis->switchToSlot(SynthSlot::global(target, cm.isConnected() ? cm.getCurrentSlot() : 0));
            });
          }
        }
  }

  // Every synth, not only the one being edited: its ports are remembered, and it is asked for
  // its settings (where its name is) and its bank list, and the slots it is known to hold send
  // their edits again.
  if (connected) {
    saveMidiSettings(synth, state.lastInputId, state.lastOutputId);
    // After the ports are saved (a new device there forgets the old one's synth): a real synth
    // answered on a MIDI port, so that port is its place from now on (isPortFreeForEmulator).
    const auto portName = synthHub.synth(synth).getConnectedPortName();
    if (auto* st = appProperties.getUserSettings();
        st != nullptr && portName.isNotEmpty() && !isEmulatorPort(state.lastInputId, portName)
        && !st->getBoolValue(portKey("midiRealSynth", synth), false)) {
      st->setValue(portKey("midiRealSynth", synth), true);
      st->saveIfNeeded();
      std::cout << "[PORT] Port " << (synth + 1) << ": a real synth answered on " << portName
                << ", the port is kept for it" << std::endl;
    }
    for (int l = 0; l < kSlotsPerSynth; ++l) {
      const int s = SynthSlot::global(synth, l);
      if (slotPatches[s] && !slotSynchronizers[s] && !slotIsLocal[s]) {
        slotSynchronizers[s] = std::make_unique<PatchSynchronizer>(
            *slotPatches[s], synthHub.synth(synth), l);
        std::cout << "[SYNC] Patch synchronizer enabled on connection, slot " << SynthSlot::label(s) << std::endl;
      }
    }
    synthHub.synth(synth).requestPatchList();
    synthHub.synth(synth).requestSynthSettings();
  }
  updateSlotBarRows();

  // Every synth's name, in the slot bar and on its windows, whether or not it is the one being edited.
  if (!connected)
    setSynthDisplayName(synth, {});
  else if (state.settingsKnown && !state.settings.name.empty())
    setSynthDisplayName(synth, juce::String(state.settings.name));
  else
    setSynthDisplayName(synth, synthHub.synth(synth).connectedModel() == SynthModel::Ag1tek ? "AG1TEK" : "Modular");

  if (!isActive)
    return;   // what follows is the editor's own display: it shows the synth being edited

  mainLayout->getStatusBar().setConnectionStatus(status.message, connected);
  mainLayout->getStatusBar().setSynthLink(
      SynthLink::describe(connected, synthHub.synth(synth).getConnectedPortName()));
  menuItemsChanged(); // rebuild native macOS menu bar to update enabled states
  updateStoreLocationDisplay();  // storing needs a synth to store into

  if (connected) {
    // Patch loading is triggered by SlotActivated (sc=0x09) from synth,
    // with a fallback timer in ConnectionManager if no slot message arrives.
    // The ports, the settings and bank list requests and the synchronizers were
    // seen to above, for every synth.

    // Show synth name in header bar (will be replaced by real name from SynthSettings later)
    mainLayout->getHeaderBar().setSynthName(synthHub.synth(synth).connectedModel() == SynthModel::Ag1tek ? "AG1TEK" : "Nord Modular");
    mainLayout->getPatchBrowser().setLoadingState(true);
  } else {
    // Disable the synchronizers of this synth's slots (done above); the keyboard
    // and the header belong to the synth being edited.
    if (keyboardFloaterWindow)
      keyboardFloaterWindow->allNotesOff();
    mainLayout->getHeaderBar().setSynthName({});
    mainLayout->getHeaderBar().setSynthDspLoad(-1, -1, -1, -1);
    std::cout << "[SYNC] Slot synchronizers of synth " << synth << " disabled on disconnect" << std::endl;
  }
}

bool MainComponent::autoConnectEmulatorsEnabled() const {
  auto* st = appProperties.getUserSettings();
  return st == nullptr || st->getBoolValue("autoConnectG1Emu", true);
}

// Looks for G1-Emu instances on a background thread (each knock on a listening emulator waits for
// its greeting) and, back on the message thread, connects every free instance to a free port.
void MainComponent::scanForEmulators() {
  if (!autoConnectEmulatorsEnabled() || emulatorScanRunning) {
    if (!autoConnectEmulatorsEnabled())
      mainLayout->getSlotBar().setWaitingEmulators(0);
    return;
  }
  // Looked for even with every port taken: the ones left out are counted in the slot panel.

  emulatorScanRunning = true;
  juce::Component::SafePointer<MainComponent> safeThis(this);
  juce::Thread::launch([safeThis] {
    auto found = DirectLink::discover();
    juce::MessageManager::callAsync([safeThis, found] {
      if (safeThis == nullptr)
        return;
      safeThis->emulatorScanRunning = false;
      safeThis->connectFoundEmulators(found);
    });
  });
}

// A port an emulator may take: switched on in MIDI Setup (or never set), not connected, not
// trying to connect, and not kept for MIDI ports of its own that are still around.
// G1-Emu's own ways in: its direct link, or its virtual PC Port ("G1-Emu PC Port", "G1-Emu 2 PC Port"...).
bool MainComponent::isEmulatorPort(const juce::String& id, const juce::String& name) {
  return DirectLink::isDeviceId(id) || name.startsWith("G1-Emu");
}

bool MainComponent::isPortFreeForEmulator(int synth) const {
  const auto& cm = synthHub.synth(synth);
  if (cm.isConnected() || cm.getStatus().state == ConnectionManager::State::Connecting
      || cm.hasOpenPorts())   // still listening to a synth that has not answered yet
    return false;
  // A port switched off by hand stays off; one this editor switched off when its emulator went
  // away is free again.
  auto* st = appProperties.getUserSettings();
  if (st != nullptr && !st->getBoolValue(portKey("midiEnabled", synth), true)
      && !st->getBoolValue(portKey("midiAutoOff", synth), false))
    return false;
  const auto& saved = synthState[static_cast<size_t>(synth)].lastInputId;
  if (saved.isEmpty() || DirectLink::isDeviceId(saved))
    return true;
  // Kept only for a real synth known to live behind it (midiRealSynth): an interface that never
  // had one, or an emulator's own virtual port, does not keep its place.
  if (st == nullptr || !st->getBoolValue(portKey("midiRealSynth", synth), false))
    return true;
  // MIDI ports only: listing the direct links would knock on every emulator from here.
  for (const auto& d : juce::MidiInput::getAvailableDevices())
    if (d.identifier == saved)
      return false;   // its own synth is plugged in and may answer yet
  return true;
}

void MainComponent::connectFoundEmulators(const std::vector<DirectLink::Instance>& found) {
  // An emulator still waiting for its name gets another try on every look: the name is given when
  // the synth's settings and a patch have both arrived, and a moment missed (the patch first, a
  // slow emulator) left it as "Modular" until it was clicked.
  for (int synth = 0; synth < kMaxSynths; ++synth) {
    const auto& st = synthState[static_cast<size_t>(synth)];
    if (st.settingsKnown && !st.autoNameTried && synthHub.synth(synth).isConnected())
      giveDuplicateEmulatorAName(synth);
  }

  lastFoundEmulators = found;
  // An instance released by hand stays off its own, until it is chosen again or goes away.
  for (int i = setAsideEmulators.size(); --i >= 0;) {
    bool present = false;
    for (const auto& inst : found)
      present = present || DirectLink::deviceId(inst.port) == setAsideEmulators[i];
    if (!present)
      setAsideEmulators.remove(i);
  }

  int waiting = 0;
  struct SetWaiting {
    MainComponent& mc; int& n;
    ~SetWaiting() { mc.mainLayout->getSlotBar().setWaitingEmulators(n); }
  } setWaiting { *this, waiting };
  for (const auto& inst : found) {
    if (inst.busy)
      continue;   // it has an editor already (maybe this one, on another port)
    // The same G1 already reached through its MIDI PC Port, on any port of this editor: once is enough.
    bool onMidi = false;
    for (int synth = 0; synth < kMaxSynths; ++synth) {
      const auto& st = synthState[static_cast<size_t>(synth)];
      const auto& cm = synthHub.synth(synth);
      const bool live = cm.isConnected() || cm.getStatus().state == ConnectionManager::State::Connecting;
      if (!live)
        continue;
      if (inst.pcPortIds.contains(st.lastInputId) || inst.pcPortIds.contains(st.lastOutputId))
        onMidi = true;
      // No ids to go by (JUCE's virtual ports on Linux): the port's name, which is the instance's own.
      else if (inst.pcPortIds.isEmpty() && inst.pcPortName.isNotEmpty()
               && cm.getConnectedPortName() == inst.pcPortName)
        onMidi = true;
    }
    if (onMidi)
      continue;
    const auto id = DirectLink::deviceId(inst.port);
    if (setAsideEmulators.contains(id)) {
      ++waiting;   // released by hand: it waits to be chosen
      continue;
    }
    // A port that last used this very instance gets it back; otherwise the first free one.
    int target = -1;
    for (int synth = 0; synth < kMaxSynths && target < 0; ++synth)
      if (isPortFreeForEmulator(synth) && synthState[static_cast<size_t>(synth)].lastInputId == id)
        target = synth;
    for (int synth = 0; synth < kMaxSynths && target < 0; ++synth)
      if (isPortFreeForEmulator(synth))
        target = synth;
    if (target < 0) {
      ++waiting;   // no port left for it
      continue;
    }
    std::cout << "[LINK] " << inst.name << " found on port " << inst.port
              << " - connecting it to Port " << (target + 1) << std::endl;
    // The port is switched on for it, and remembered as switched on by the editor, so it is
    // switched off again when the emulator goes.
    if (auto* st = appProperties.getUserSettings()) {
      st->setValue(portKey("midiEnabled", target), true);
      st->setValue(portKey("midiAutoOff", target), false);
      st->setValue(portKey("midiAutoPort", target), true);
      st->saveIfNeeded();
    }
    handleConnectionRequest(target, id, id);
  }
}

// Releasing a port: its synth is disconnected and the port is left free. A G1-Emu released so is set
// aside (not taken back by the next look); a real synth's port stops being kept for it.
void MainComponent::releaseSynthPort(int synth) {
  const auto id = synthState[static_cast<size_t>(synth)].lastInputId;
  if (DirectLink::isDeviceId(id))
    setAsideEmulators.addIfNotAlreadyThere(id);
  if (auto* st = appProperties.getUserSettings()) {
    st->setValue(portKey("midiRealSynth", synth), false);
    st->setValue(portKey("midiAutoPort", synth), true);   // the emulators may take it
    st->saveIfNeeded();
  }
  handleDisconnectionRequest(synth);
  std::cout << "[PORT] Port " << (synth + 1) << " released by hand" << std::endl;
}

void MainComponent::showSynthMenu(int synth) {
  auto& cm = synthHub.synth(synth);
  const bool live = cm.isConnected() || cm.getStatus().state == ConnectionManager::State::Connecting
                    || cm.hasOpenPorts();
  juce::PopupMenu menu;
  menu.addSectionHeader("Port " + juce::String(synth + 1));
  menu.addItem(1, "Rename...", cm.isConnected());
  menu.addItem(2, "Release port", live);
  bool anyLive = false;
  for (int s = 0; s < kMaxSynths; ++s)
    anyLive = anyLive || synthHub.synth(s).isConnected() || synthHub.synth(s).hasOpenPorts();
  menu.addItem(3, "Release all ports", anyLive);

  // Who could take this port: G1-Emu instances no editor has (left waiting, or set aside), and MIDI
  // inputs no port uses, with an output of the same name.
  juce::PopupMenu to;
  std::vector<DirectLink::Instance> emus;
  for (const auto& inst : lastFoundEmulators)
    if (!inst.busy) {
      bool used = false;
      for (int s = 0; s < kMaxSynths; ++s)
        used = used || (synthState[static_cast<size_t>(s)].lastInputId == DirectLink::deviceId(inst.port)
                        && (synthHub.synth(s).isConnected() || synthHub.synth(s).hasOpenPorts()));
      if (!used)
        emus.push_back(inst);
    }
  for (size_t i = 0; i < emus.size(); ++i)
    to.addItem(100 + static_cast<int>(i), emus[i].name);
  struct MidiPair { juce::String name, in, out; };
  std::vector<MidiPair> midis;
  const auto outs = ConnectionManager::getAvailableOutputDevices();
  for (const auto& in : ConnectionManager::getAvailableInputDevices()) {
    if (isEmulatorPort(in.identifier, in.name) || in.name.startsWith("Midi Through"))
      continue;
    bool used = false;
    for (int s = 0; s < kMaxSynths; ++s)
      used = used || (synthState[static_cast<size_t>(s)].lastInputId == in.identifier
                      && (synthHub.synth(s).isConnected() || synthHub.synth(s).hasOpenPorts()));
    if (used)
      continue;
    for (const auto& out : outs)
      if (out.name == in.name) {
        midis.push_back({in.name, in.identifier, out.identifier});
        break;
      }
  }
  if (!emus.empty() && !midis.empty())
    to.addSeparator();
  for (size_t i = 0; i < midis.size(); ++i)
    to.addItem(200 + static_cast<int>(i), "MIDI: " + midis[i].name);
  menu.addSubMenu("Switch to", to, !emus.empty() || !midis.empty());

  juce::Component::SafePointer<MainComponent> safeThis(this);
  menu.showMenuAsync(juce::PopupMenu::Options(), [safeThis, synth, emus, midis](int result) {
    if (safeThis == nullptr || result == 0)
      return;
    auto& self = *safeThis;
    if (result == 1) {
      self.renameSynth(synth);
      return;
    }
    if (result == 2) {
      self.releaseSynthPort(synth);
      return;
    }
    if (result == 3) {
      // Every synth off its port, the emulators set aside: none comes back on its own.
      for (int s = 0; s < kMaxSynths; ++s) {
        auto& c = self.synthHub.synth(s);
        if (c.isConnected() || c.hasOpenPorts() || c.getStatus().state == ConnectionManager::State::Connecting)
          self.releaseSynthPort(s);
      }
      return;
    }
    juce::String in, out;
    bool emulator = false;
    if (result >= 100 && result < 100 + static_cast<int>(emus.size())) {
      in = out = DirectLink::deviceId(emus[static_cast<size_t>(result - 100)].port);
      emulator = true;
    } else if (result >= 200 && result < 200 + static_cast<int>(midis.size())) {
      in = midis[static_cast<size_t>(result - 200)].in;
      out = midis[static_cast<size_t>(result - 200)].out;
    } else {
      return;
    }
    // What was on the port steps aside (a G1-Emu is not taken back on its own), the chosen one comes in.
    const auto was = self.synthState[static_cast<size_t>(synth)].lastInputId;
    if (DirectLink::isDeviceId(was) && was != in)
      self.setAsideEmulators.addIfNotAlreadyThere(was);
    self.setAsideEmulators.removeString(in);
    if (auto* st = self.appProperties.getUserSettings()) {
      st->setValue(portKey("midiEnabled", synth), true);
      st->setValue(portKey("midiAutoOff", synth), false);
      st->setValue(portKey("midiAutoPort", synth), emulator);
      st->saveIfNeeded();
    }
    std::cout << "[PORT] Port " << (synth + 1) << " switched by hand to " << in << std::endl;
    self.handleConnectionRequest(synth, in, out);
  });
}

void MainComponent::attemptAutoConnect() {
  for (int synth = 0; synth < kMaxSynths; ++synth)
    attemptAutoConnect(synth);
}

void MainComponent::attemptAutoConnect(int synth) {
  auto *settings = appProperties.getUserSettings();
  if (settings == nullptr)
    return;

  // A port the user switched off in MIDI Setup is not opened.
  if (!settings->getBoolValue(portKey("midiEnabled", synth), true))
    return;
  auto& state = synthState[static_cast<size_t>(synth)];

  auto savedInputId = settings->getValue(portKey("midiInputDevice", synth), "");
  auto savedOutputId = settings->getValue(portKey("midiOutputDevice", synth), "");
  auto savedInputName = settings->getValue(portKey("midiInputName", synth), "");
  auto savedOutputName = settings->getValue(portKey("midiOutputName", synth), "");

  if (savedInputId.isEmpty() && savedInputName.isEmpty())
    return;

  auto inputs = ConnectionManager::getAvailableInputDevices();
  auto outputs = ConnectionManager::getAvailableOutputDevices();

  DBG("Available MIDI inputs (" + juce::String(inputs.size()) + "):");
  for (auto &dev : inputs)
    DBG("  id=\"" + dev.identifier + "\" name=\"" + dev.name + "\"");
  DBG("Available MIDI outputs (" + juce::String(outputs.size()) + "):");
  for (auto &dev : outputs)
    DBG("  id=\"" + dev.identifier + "\" name=\"" + dev.name + "\"");

  // Find input: try identifier first, then fall back to name match
  juce::String resolvedInputId;
  for (auto &dev : inputs) {
    if (dev.identifier == savedInputId) {
      resolvedInputId = dev.identifier;
      break;
    }
  }
  if (resolvedInputId.isEmpty() && savedInputName.isNotEmpty()) {
    for (auto &dev : inputs)
      if (dev.name == savedInputName) {
        resolvedInputId = dev.identifier;
        break;
      }
  }

  // Find output: try identifier first, then fall back to name match
  juce::String resolvedOutputId;
  for (auto &dev : outputs) {
    if (dev.identifier == savedOutputId) {
      resolvedOutputId = dev.identifier;
      break;
    }
  }
  if (resolvedOutputId.isEmpty() && savedOutputName.isNotEmpty()) {
    for (auto &dev : outputs)
      if (dev.name == savedOutputName) {
        resolvedOutputId = dev.identifier;
        break;
      }
  }

  if (resolvedInputId.isNotEmpty() && resolvedOutputId.isNotEmpty()) {
    DBG("Auto-connecting synth " + juce::String(synth + 1) + ": input=" + resolvedInputId +
        " output=" + resolvedOutputId);
    state.lastInputId = resolvedInputId;
    state.lastOutputId = resolvedOutputId;
    synthHub.synth(synth).connect(resolvedInputId, resolvedOutputId);
    // A port with no real synth known behind it is tried, not kept: if nothing answers, it is closed
    // and left free for the first connection, automatic (an emulator) or by hand. One that a real
    // synth answered on before keeps listening for it, as before.
    if (!settings->getBoolValue(portKey("midiRealSynth", synth), false)) {
      juce::Component::SafePointer<MainComponent> safeThis(this);
      juce::Timer::callAfterDelay(kUnknownPortTryMs, [safeThis, synth, resolvedInputId]() {
        if (safeThis == nullptr)
          return;
        auto& cm = safeThis->synthHub.synth(synth);
        if (!cm.isConnected() && cm.hasOpenPorts()
            && safeThis->synthState[static_cast<size_t>(synth)].lastInputId == resolvedInputId) {
          std::cout << "[PORT] Port " << (synth + 1) << ": nothing answered, closed and left free" << std::endl;
          cm.disconnect("Nothing answered: the port is free");
        }
      });
    }
  } else {
    // ALSA may not have enumerated devices yet — retry a few times
    if (state.autoConnectRetries > 0 && (inputs.isEmpty() || outputs.isEmpty())) {
      state.autoConnectRetries--;
      DBG("No MIDI devices found yet, retrying in 500ms (" +
          juce::String(state.autoConnectRetries) + " left)");
      juce::Component::SafePointer<MainComponent> safeThis(this);
      juce::Timer::callAfterDelay(500, [safeThis, synth]() { if (safeThis) safeThis->attemptAutoConnect(synth); });
    } else {
      DBG("Saved MIDI ports not found (id=" + savedInputId + "/" +
          savedOutputId + " name=" + savedInputName + "/" + savedOutputName +
          ")");
    }
  }
}

void MainComponent::saveMidiSettings(int synth, const juce::String &inputId,
                                     const juce::String &outputId) {
  auto *settings = appProperties.getUserSettings();
  if (settings == nullptr)
    return;

  // Another device on this port: whatever real synth was known there is not known here; it is
  // learnt again when one answers (onConnectionStatusChanged).
  if (settings->getValue(portKey("midiInputDevice", synth)) != inputId)
    settings->setValue(portKey("midiRealSynth", synth), false);
  settings->setValue(portKey("midiInputDevice", synth), inputId);
  settings->setValue(portKey("midiOutputDevice", synth), outputId);

  // Also save device names for robust matching (ALSA identifiers can change
  // between reboots)
  for (auto &dev : ConnectionManager::getAvailableInputDevices())
    if (dev.identifier == inputId) {
      settings->setValue(portKey("midiInputName", synth), dev.name);
      break;
    }
  for (auto &dev : ConnectionManager::getAvailableOutputDevices())
    if (dev.identifier == outputId) {
      settings->setValue(portKey("midiOutputName", synth), dev.name);
      break;
    }

  settings->saveIfNeeded();
  DBG("Saved MIDI settings for synth " + juce::String(synth + 1) + ": input=" + inputId + " output=" + outputId);
}

// Self-owning beta warning popup using the same style as ModuleHelpPopup
class BetaWarningPopup : public juce::Component
{
public:
    BetaWarningPopup(juce::Component* relativeTo, juce::ApplicationProperties& props)
        : appProperties(props)
    {
        setOpaque(true);

        setName("beta-warning");   // the picture-taking run knows it by this
        closeButton.onClick = [this]() { removeFromDesktop(); delete this; };
        addAndMakeVisible(closeButton);

        bodyText.setFont(juce::Font(AppTheme::uiFont(14.0f)));
        bodyText.setColour(juce::Label::textColourId, AppTheme::palette().textSecondary);
        bodyText.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        bodyText.setText(
            "Welcome to Animatek NME (Nord Modular Editor G1) Beta!\n\n"
            "This software is under active development and may contain bugs "
            "that could corrupt patches on your Nord Modular.\n\n"
            "PLEASE:\n"
            "  - Use experimental patches only\n"
            "  - Back up any important patches before using this editor\n"
            "  - Do NOT use this with patches you rely on for live performance\n\n"
            "Found a bug? Click 'Report a bug' on the toolbar\n"
            "or visit: github.com/animatek/Animatek-NME/issues\n\n"
            "Nord Modular is a trademark of Clavia DMI AB.\n"
            "This project is not affiliated with or endorsed by Clavia.",
            juce::dontSendNotification);
        bodyText.setJustificationType(juce::Justification::topLeft);
        bodyText.setMinimumHorizontalScale(1.0f);
        addAndMakeVisible(bodyText);

        suppressToggle.setColour(juce::ToggleButton::textColourId, AppTheme::palette().textMuted);
        addAndMakeVisible(suppressToggle);

        okButton.setButtonText("I understand, let me in!");
        okButton.setColour(juce::TextButton::buttonColourId, AppTheme::palette().accentActive);   // the one thing to press
        okButton.setColour(juce::TextButton::textColourOffId, AppTheme::palette().backgroundMain);
        okButton.onClick = [this]() {
            if (suppressToggle.getToggleState()) {
                auto* s = appProperties.getUserSettings();
                if (s) { s->setValue("hideBetaWarning", true); s->saveIfNeeded(); }
            }
            removeFromDesktop();
            delete this;
        };
        addAndMakeVisible(okButton);

        setSize(540, 468);

        if (relativeTo) {
            auto* top = relativeTo->getTopLevelComponent();
            auto screen = top->localAreaToGlobal(top->getLocalBounds());
            setTopLeftPosition(screen.getX() + (screen.getWidth() - getWidth()) / 2,
                               screen.getY() + (screen.getHeight() - getHeight()) / 2);
        }

        addToDesktop(juce::ComponentPeer::windowHasDropShadow);
        setVisible(true);
        toFront(true);
        grabKeyboardFocus();
    }

    void paint(juce::Graphics& g) override { AppTheme::drawDialogChrome(g, getLocalBounds(), "Animatek NME - Beta", 40, 68); }
    void paintOverChildren(juce::Graphics& g) override { AppTheme::drawWindowFrame(g, getLocalBounds()); }

    void resized() override {
        closeButton.setBounds(getWidth() - 36, 6, 28, 28);
        bodyText.setBounds(24, 52, getWidth() - 48, 300);
        suppressToggle.setBounds(24, getHeight() - 68 - 40, getWidth() - 48, 28);
        okButton.setBounds(getWidth() - 24 - 220, getHeight() - 68 + 16, 220, 36);
    }

    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress::escapeKey || key == juce::KeyPress::returnKey) {
            okButton.triggerClick();
            return true;
        }
        return false;
    }

    void mouseDown(const juce::MouseEvent& e) override { if (e.getPosition().getY() < 40) dragger.startDraggingComponent(this, e); }
    void mouseDrag(const juce::MouseEvent& e) override { if (e.getMouseDownPosition().getY() < 40) dragger.dragComponent(this, e, nullptr); }

private:
    juce::ApplicationProperties& appProperties;
    juce::Label bodyText;
    FlatCloseButton closeButton;
    juce::TextButton okButton;
    juce::ToggleButton suppressToggle { "Don't show this warning at startup" };
    juce::ComponentDragger dragger;
};

void MainComponent::showKeyboardShortcutsDialog() {
  // Open already: asking again closes it (the list itself lives in ui/ShortcutsDialog.cpp)
  if (shortcutsDialog != nullptr) { shortcutsDialog->dismiss(); return; }
  auto* dialog = ShortcutsDialog::show(this);
  shortcutsDialog = dialog;
  // A key changed there: kept in the user settings, and shown at once in the menus and tooltips
  juce::Component::SafePointer<MainComponent> safeThis(this);
  dialog->onKeysChanged = [safeThis] {
    if (!safeThis) return;
    if (auto* st = safeThis->appProperties.getUserSettings()) {
      st->setValue(Shortcuts::settingsKey, Shortcuts::saveCustomKeys());
      st->saveIfNeeded();
    }
    safeThis->menuItemsChanged();
    if (safeThis->mainLayout)
      safeThis->mainLayout->getStatusBar().refreshShortcutTooltips();
    if (safeThis->mutatorWindow)
      safeThis->mutatorWindow->getPanel().refreshShortcutTooltips();
  };
  announceDialogOnSynth(dialog);
}

juce::String MainComponent::makeSynthCaption()
{
    // "ANME 0.17v": the editor and the version it is, and nothing about which
    // window is open. Naming the dialog was the first idea and it read as noise
    // on a display whose whole job is to tell you which patch you are on; what
    // is worth saying there is only that the editor has borrowed it.
    //
    // Ten characters, against a hard limit of fifteen: at sixteen the synth
    // hangs (see SetPatchTitleMessage, which truncates as a backstop). Fixed
    // rather than assembled from a label, so the limit cannot be reached at all.
    const juce::String version(JUCE_APPLICATION_VERSION_STRING);   // e.g. "0.17.0"
    const auto major = version.upToFirstOccurrenceOf(".", false, false);
    const auto minor = version.fromFirstOccurrenceOf(".", false, false)
                              .upToFirstOccurrenceOf(".", false, false);
    return ("ANME " + major + "." + minor + "v").substring(0, 15);
}

bool MainComponent::canBorrowSynthDisplay() const
{
    if (!editorOptions.synthDisplayCaptions || !synthHub.active().isConnected())
        return false;

    // Never squeeze in between the messages of an edit or a transfer already on
    // the wire. The display is cosmetic; the wire is not, and a patch title goes
    // out unqueued.
    if (!synthHub.active().isAckedQueueIdle()
        || synthHub.active().isFetchingPatch()
        || synthHub.active().isUploadingPatch())
        return false;

    return slotPatches[activeSlot] != nullptr;
}

void MainComponent::setSynthCaption()
{
    if (!canBorrowSynthDisplay())
        return;

    if (synthCaptionSlot < 0)
        synthCaptionSlot = activeSlot;

    synthHub.sendPatchTitle(synthCaptionSlot, makeSynthCaption());
}

void MainComponent::clearSynthCaption()
{
    if (synthCaptionSlot < 0)
        return;

    const int slot = synthCaptionSlot;
    synthCaptionSlot = -1;

    // Deliberately not gated on canBorrowSynthDisplay(): whatever the wire is
    // doing and whatever the option now says, a borrowed name has to go back.
    // The one case with nothing to do is a synth that is no longer there, whose
    // edit buffer went with it.
    if (!synthHub.isConnectedSlot(slot))
        return;

    if (slotPatches[slot])
        synthHub.sendPatchTitle(slot, slotPatches[slot]->getName());
}

void MainComponent::announceDialogOnSynth(juce::Component* dialog)
{
    if (dialog == nullptr || !editorOptions.synthDisplayCaptions)
        return;

    // One caption at a time. A dialog opened on top of another takes the display
    // over, and the last one to close is what puts the patch name back.
    if (synthCaptionWatcher.watched != nullptr)
        synthCaptionWatcher.watched->removeComponentListener(&synthCaptionWatcher);

    synthCaptionWatcher.watched = dialog;
    dialog->addComponentListener(&synthCaptionWatcher);
    setSynthCaption();
}

void MainComponent::showBetaWarning(bool forceShow)
{
    auto* settings = appProperties.getUserSettings();
    if (!forceShow && settings && settings->getBoolValue("hideBetaWarning", false))
        return;

    new BetaWarningPopup(this, appProperties);
}

// A patch arriving from the synth is swept of assignments naming a module it
// does not have (Patch::dropDanglingAssignments). The synth keeps them, and its
// panel keeps their lights on: the knob LEDs only follow the incremental
// assign/deassign messages, never the patch. So whatever the sweep dropped is
// deassigned here, or the light stays on for the rest of the session with
// nothing in the editor that could refer to it.
void MainComponent::clearDroppedPanelAssignments(int slot)
{
    if (slot < 0 || slot >= numSlots || !slotPatches[slot])
        return;

    auto& dropped = slotPatches[slot]->danglingDropped;
    if (dropped.knobs.empty() && dropped.ctrls.empty())
        return;

    if (synthHub.isConnectedSlot(slot))
    {
        const int pid = synthHub.getPatchId(slot);
        for (int knob : dropped.knobs)
            synthHub.sendEdit(slot, KnobAssignmentMessage::deassign(pid, knob, SynthHub::local(slot)));
        for (int ctrl : dropped.ctrls)
            synthHub.sendEdit(slot, MidiCtrlAssignmentMessage::deassign(pid, ctrl, SynthHub::local(slot)));

        std::cout << "[SYNC] Panel cleared of " << dropped.knobs.size()
                  << " orphaned knob assignment(s) and " << dropped.ctrls.size()
                  << " MIDI CC assignment(s)" << std::endl;
    }

    dropped = Patch::DroppedAssignments{};
}

void MainComponent::rebuildUndoContext(int slot)
{
    if (!slotPatches[slot]) { slotUndoContexts[slot].reset(); return; }
    slotUndoContexts[slot] = std::make_unique<UndoContext>(UndoContext{
        *slotPatches[slot], synthHub.forSlot(slot), slotSynchronizers[slot],   // the context speaks to its own synth, in its local slot numbers
        moduleDescs,
        // An edit to this slot always redraws this slot's own canvas, whether
        // or not it is the slot the shared surfaces are bound to. Those follow
        // the `slot == activeSlot` guard instead: repainting the header bar or
        // the inspector for a background edit would show the wrong patch's
        // numbers.
        // The load figures are recomputed here rather than at each call site:
        // repainting the header bar only redraws whatever load it was last told,
        // so a path that adds or deletes modules without its own explicit
        // update — the MCP bridge, the Mutator — left the meter reading the
        // previous patch's cost (issue #31).
        [this, slot]() {
            canvasFor(slot).repaintCanvas();
            if (slot == activeSlot) {
                mainLayout->getInspector().refreshMorphList();
                updateDspLoadDisplay();
                mainLayout->getHeaderBar().repaint();
                if (knobFloaterWindow)
                    knobFloaterWindow->refresh();
            }
        },
        // Values-only redraw. A parameter edit adds and removes nothing, so the
        // DSP figures and the morph/knob assignment list still read true; those
        // two walk the whole patch, and paying for them on every button press is
        // what made buttons feel heavier than knobs (issue #37).
        [this, slot]() {
            canvasFor(slot).repaintCanvas();
            if (slot == activeSlot) {
                mainLayout->getInspector().repaint();
                if (knobFloaterWindow)
                    knobFloaterWindow->refresh();
            }
        },
        [this, slot, syncGen = std::make_shared<int>(0)]() {
            if (!synthHub.isConnectedSlot(slot) || !slotPatches[slot] || slotIsLocal[slot]) return;
            int gen = ++(*syncGen);
            auto capturedGen = syncGen;
            juce::Component::SafePointer<MainComponent> safeThis(this);
            juce::Timer::callAfterDelay(80, [safeThis, capturedGen, gen, slot]() {
                if (!safeThis || *capturedGen != gen) return;
                if (!safeThis->synthHub.isConnectedSlot(slot) || !safeThis->slotPatches[slot] || safeThis->slotIsLocal[slot]) return;
                if (safeThis->slotSynchronizers[slot]) safeThis->slotSynchronizers[slot]->setSuppressed(true);
                safeThis->synthHub.setUploadCompleteCallback(slot, [safeThis, slot]() {
                    if (!safeThis) return;
                    safeThis->synthHub.setUploadCompleteCallback(slot, nullptr);
                    if (safeThis->slotSynchronizers[slot])
                        safeThis->slotSynchronizers[slot]->setSuppressed(false);
                    safeThis->mainLayout->getStatusBar().showMessage("Patch synced to synth", 2000);
                });
                safeThis->synthHub.uploadPatch(slot, *safeThis->slotPatches[slot]);
            });
        },
        [this, slot](int section, int moduleId, int paramId, int value) {
            variations[slot].updateValue(section, moduleId, paramId, value);
        },
        // An undo put a deleted module back. Collected here rather than
        // selected one at a time: undoing a delete of several modules restores
        // them one action at a time, and the selection is meant to come back
        // whole, so the undo that drives them reads this list afterwards.
        [this](int section, int containerIndex) {
            restoredModules.push_back({ section, containerIndex });
        },
        SynthHub::local(slot)
    });
}

// Undo and redo both run through here so that an undo which puts deleted
// modules back also puts the selection back on them. Restoring is what the
// undo of a delete does; the actions report each module as they re-insert it,
// and the selection is set once at the end, whole.
void MainComponent::runUndoRestoringSelection(int slot, bool redo) {
  if (slot < 0 || slot >= numSlots)
    return;

  restoredModules.clear();

  if (redo)
    slotUndoManagers[slot].redo();
  else
    slotUndoManagers[slot].undo();

  if (!restoredModules.empty()) {
    canvasFor(slot).selectRestored(restoredModules);
    restoredModules.clear();
  }
}

// --- Parameter Snapshots ---

void MainComponent::clearSnapshots(int slot) {
    if (slot < 0 || slot >= numSlots) return;

    // Stop interpolation if running on this slot
    if (interpolation.active && slot == activeSlot)
        stopInterpolation("patch snapshot reset");

    variations[slot].clear();
    if (slot == activeSlot) {
        resetMorphAB();  // A/B captures referenced the previous patch's modules
        refreshSnapshotUi();
    }
    // Mutator snapshots reference module indices of the previous patch
    if (mutatorWindow)
        mutatorWindow->getPanel().clearAll();
}

// ─── The extras library ──────────────────────────────────────────────────────
//
// The G1 stores modules, cables, values and names. Comments, patch notes, the
// eight variations and the Mutator's exclusions are the editor's own, and a
// patch read back from the synth arrives without a trace of them. They are kept
// in a small library beside the settings so the editor can put them back.

void MainComponent::attachExtrasFromLibrary(int slot) {
  if (slot < 0 || slot >= numSlots || !slotPatches[slot]) return;

  auto& patch = *slotPatches[slot];
  const auto fingerprint = patchFingerprint(patch);

  // The id the patch already carries wins: it is exact, where a fingerprint is
  // only a very good guess. A patch off the wire has no id, so it takes the
  // fingerprint route.
  auto* found = patchExtras.findById(patch.extrasId);
  if (found == nullptr)
    found = patchExtras.findByFingerprint(fingerprint);

  if (found == nullptr) {
    // Nothing known about this patch. Bind it to a fresh entry anyway, so that
    // the first comment written on it has somewhere to go.
    slotExtrasId[slot] = patch.extrasId.isNotEmpty() ? patch.extrasId
                                                     : PatchExtrasStore::newId();
    patch.extrasId = slotExtrasId[slot];
    auto& entry = patchExtras.obtain(slotExtrasId[slot]);
    entry.name = patch.getName();
    entry.rememberFingerprint(fingerprint);
    return;
  }

  patch.extrasId = found->id;
  slotExtrasId[slot] = found->id;
  found->rememberFingerprint(fingerprint);
  found->name = patch.getName();
  found->lastUsed = juce::Time::currentTimeMillis();

  // Not over the top of notes the patch already has: those came from the copy
  // that was in this slot a moment ago, which is more current than the library.
  if (patch.getComments().empty())
    patch.adoptComments(found->comments);
  if (patch.patchNotes.trim().isEmpty())
    patch.patchNotes = found->notes;

  variations[slot] = found->variations;
  for (auto& [section, moduleIndex] : variations[slot].mutationExcluded)
    if (auto* module = patch.getContainer(section).getModuleByIndex(moduleIndex))
      module->setExcludedFromMutation(true);

  if (slot == activeSlot) {
    refreshSnapshotUi();
    resetMorphAB();   // the library keeps the A-B Snapshot with the variations (#119)
    if (patchNotesFloaterWindow)
      patchNotesFloaterWindow->setPatch(&patch);
  }
  canvasFor(slot).repaint();

  markExtrasDirty(slot);
}

void MainComponent::bindExtrasFromPatch(int slot) {
  if (slot < 0 || slot >= numSlots || !slotPatches[slot]) return;

  auto& patch = *slotPatches[slot];

  // A patch opened from a file is the authority on its own extras: the file is
  // what the user just chose to open, comments deleted in it stay deleted. All
  // this does is make sure the library agrees with it from now on.
  if (patch.extrasId.isEmpty())
    patch.extrasId = PatchExtrasStore::newId();

  slotExtrasId[slot] = patch.extrasId;
  markExtrasDirty(slot);
  flushExtras(slot);
}

// One snapshot as a short string: filled, size, and a hash of every entry (where it is as
// well as its value) and of the four Morph values, which a capture changes on their own.
static juce::String snapshotDigest(const ParamSnapshot& snap) {
  juce::uint64 h = 1469598103934665603ull;   // FNV-1a
  auto mix = [&h](int v) {
    h ^= static_cast<juce::uint64>(static_cast<juce::uint32>(v));
    h *= 1099511628211ull;
  };
  for (const auto& e : snap.entries) {
    mix(e.section); mix(e.moduleId); mix(e.paramId); mix(e.value);
  }
  for (int m : snap.morphValues)
    mix(m);
  return juce::String(snap.filled ? 1 : 0) + ":" + juce::String(static_cast<int>(snap.entries.size()))
         + ":" + juce::String::toHexString(static_cast<juce::int64>(h));
}

juce::int64 MainComponent::extrasRevision(int slot) const {
  if (slot < 0 || slot >= numSlots || !slotPatches[slot]) return 0;

  const auto& patch = *slotPatches[slot];

  // The fingerprint is part of it: renaming a patch or adding a module changes
  // nothing about its extras but changes how it will be recognised next time, so
  // the entry has to be rewritten to remember the new fingerprint too. Without
  // this, editing a patch and re-reading it from the synth would lose the link.
  juce::String summary;
  summary << "fp:" << patchFingerprint(patch) << "\n";
  for (const auto& c : patch.getComments())
    summary << c.section << ";" << c.x << ";" << c.y << ";" << c.gridWidth() << ";"
            << c.gridHeight() << ";" << c.text << "\n";
  summary << "notes:" << patch.patchNotes << "\n";

  const auto& vars = variations[slot];
  summary << "active:" << vars.activeIndex << "\n";
  for (int i = 0; i < PatchVariations::kNumSlots; ++i) {
    const auto& s = vars.slots[i];
    // Values as well, so capturing a variation or letting the live write-through
    // change one is noticed. Hashed rather than listed: this runs on a timer.
    summary << "v" << i << ":" << snapshotDigest(s) << "\n";
  }
  // The A-B Snapshot (#119): its ends, the control driving it, and where the
  // fader was left. Moving the fader is a change worth keeping too.
  for (const auto* end : { &vars.morphA, &vars.morphB })
    summary << "ab:" << snapshotDigest(*end) << "\n";
  {
    const auto& f = vars.morphFader;
    summary << "abf:" << f.section << ":" << f.module << ":" << f.param << ":" << f.knobIndex
            << ":" << juce::roundToInt(vars.morphPos * 1000.0f) << "\n";
  }
  for (int section = 0; section <= 1; ++section)
    for (const auto& modulePtr : patch.getContainer(section).getModules())
      if (modulePtr != nullptr && modulePtr->isExcludedFromMutation())
        summary << "x" << section << ":" << modulePtr->getContainerIndex() << "\n";

  return summary.hashCode64();
}

void MainComponent::flushExtras(int slot) {
  if (slot < 0 || slot >= numSlots) return;
  extrasDirty[slot] = false;
  lastExtrasRevision[slot] = extrasRevision(slot);

  if (!slotPatches[slot] || slotExtrasId[slot].isEmpty()) return;

  auto& patch = *slotPatches[slot];

  collectMutationExclusions(slot);

  auto& entry = patchExtras.obtain(slotExtrasId[slot]);
  entry.name = patch.getName();
  entry.lastUsed = juce::Time::currentTimeMillis();
  entry.rememberFingerprint(patchFingerprint(patch));
  entry.comments = patch.getComments();
  entry.notes = patch.patchNotes;
  entry.variations = variations[slot];

  patchExtras.write(entry);
}

// Mutation exclusions live on the modules while a patch is open; collected back
// before writing or sending, the way saving the .var sidecar does.
void MainComponent::collectMutationExclusions(int slot) {
  variations[slot].mutationExcluded.clear();
  for (int section = 0; section <= 1; ++section)
    for (const auto& modulePtr : slotPatches[slot]->getContainer(section).getModules())
      if (modulePtr != nullptr && modulePtr->isExcludedFromMutation())
        variations[slot].mutationExcluded.emplace_back(section, modulePtr->getContainerIndex());
}

// ─── The variations, shared with AG1TEK ──────────────────────────────────────

void MainComponent::askHostVariations(int slot) {
  const int synth = SynthSlot::synthOf(slot);
  auto& cm = synthHub.synth(synth);
  if (SynthSlot::localOf(slot) != 0 || !cm.isVariationsHost()) return;
  auto& shared = sharedVariations[synth];
  shared.generation = slotPatchGeneration[slot];
  shared.told = {};
  shared.askedAt = juce::jmax<juce::uint32>(1, juce::Time::getMillisecondCounter());
  cm.sendVariations({ VariationsLink::Ask, shared.sequence, {} });
}

void MainComponent::shareVariations() {
  forEachSynth([this](int synth, ConnectionManager& cm) {
    auto& shared = sharedVariations[synth];
    const int slot = SynthSlot::global(synth, 0);
    if (!cm.isConnected() || !cm.isVariationsHost()) {
      shared = {};
      return;
    }
    if (!slotPatches[slot] || slotIsLocal[slot]) return;
    const bool another = shared.generation != slotPatchGeneration[slot];   // opened here: its variations are ours to tell
    if (!another && shared.askedAt != 0 && juce::Time::getMillisecondCounter() - shared.askedAt < 5000) return;
    collectMutationExclusions(slot);
    const auto text = varToText(variations[slot]);
    if (!another && text == shared.told) return;
    shared.generation = slotPatchGeneration[slot];
    shared.askedAt = 0;
    shared.told = text;
    shared.sequence = (shared.sequence + 1) & 0x3fff;
    cm.sendVariations({ VariationsLink::Text, shared.sequence, text });
  });
}

void MainComponent::takeHostVariations(int synth, const VariationsLink::Message& message) {
  auto& shared = sharedVariations[synth];
  const int slot = SynthSlot::global(synth, 0);
  if (message.kind != VariationsLink::Text || message.sequence != shared.sequence
      || !slotPatches[slot] || shared.generation != slotPatchGeneration[slot])
    return;
  const bool answer = std::exchange(shared.askedAt, 0u) != 0;
  if (answer && message.text.isEmpty())
    return;   // it has none: ours, if there are any, go to it

  PatchVariations incoming;
  if (message.text.isNotEmpty() && !varFromText(incoming, juce::StringArray::fromLines(message.text)))
    return;
  variations[slot] = std::move(incoming);
  const auto& excluded = variations[slot].mutationExcluded;
  for (int section = 0; section <= 1; ++section)
    for (const auto& module : slotPatches[slot]->getContainer(section).getModules())
      module->setExcludedFromMutation(std::find(excluded.begin(), excluded.end(),
                                                std::make_pair(section, module->getContainerIndex())) != excluded.end());
  collectMutationExclusions(slot);
  shared.told = varToText(variations[slot]);
  markExtrasDirty(slot);
  if (slot == activeSlot) {
    refreshSnapshotUi();
    resetMorphAB();
  }
  canvasFor(slot).repaint();
}

void MainComponent::flushAllExtras() {
  for (int slot = 0; slot < numSlots; ++slot)
    if (extrasDirty[slot] || extrasRevision(slot) != lastExtrasRevision[slot])
      flushExtras(slot);
}

void MainComponent::refreshSnapshotUi() {
    auto& vars = variations[activeSlot];
    for (int i = 0; i < PatchVariations::kNumSlots; ++i)
        mainLayout->getHeaderBar().setSnapshotFilled(i, vars.slots[i].filled);
    mainLayout->getHeaderBar().setActiveSnapshot(vars.activeIndex);
    if (mutatorWindow)
        mutatorWindow->getPanel().setVariations(vars);
}

void MainComponent::handleSnapshotClick(int index, bool isShiftClick) {
    if (!currentPatch()) return;
    if (isShiftClick)
        saveSnapshot(index);
    else if (variations[activeSlot].slots[index].filled)
        recallSnapshot(index);
    else
        saveSnapshot(index);  // click on empty = save
}

void MainComponent::saveSnapshot(int index) {
    if (!currentPatch() || index < 0 || index >= PatchVariations::kNumSlots) return;

    variations[activeSlot].captureFrom(*currentPatch(), index);
    refreshSnapshotUi();
    mainLayout->getStatusBar().showMessage(
        "Variation " + juce::String(index + 1) + " saved (" +
        juce::String(static_cast<int>(variations[activeSlot].slots[index].entries.size())) +
        " params)", 2000);
}

void MainComponent::applySnapshot(const ParamSnapshot& snap, const juce::String& undoName) {
    if (!currentPatch() || !undoContext() || !snap.filled) return;

    // Build changes list (skips locked params and deleted modules)
    std::vector<RandomizeAction::ParamChange> changes;
    for (auto& e : snap.entries) {
        auto& container = currentPatch()->getContainer(e.section);
        auto* mod = container.getModuleByIndex(e.moduleId);
        if (!mod) continue;
        auto* param = mod->getParameter(e.paramId);
        if (!param || param->isLocked()) continue;
        int oldVal = param->getValue();
        if (oldVal != e.value)
            changes.push_back({e.section, e.moduleId, e.paramId, oldVal, e.value});
    }

    if (!changes.empty()) {
        undoManager().beginNewTransaction(undoName);
        undoManager().perform(new RandomizeAction(*undoContext(), std::move(changes)));
        canvasFor(activeSlot).repaintCanvas();
    }

    // Morph knob values (protocol: section=2, module=1, param=morphIndex)
    if (currentPatch()->morphValues != snap.morphValues) {
        currentPatch()->morphValues = snap.morphValues;
        if (synthHub.active().isConnected())
            for (int m = 0; m < 4; ++m)
                synthHub.queueParameter(activeSlot, 2, 1, m, snap.morphValues[static_cast<size_t>(m)]);
        mainLayout->getHeaderBar().repaint();
        refreshKnobFloater();
    }
}

// ---- Morph A/B fader ------------------------------------------------------

void MainComponent::setMorphEndpoint(bool isB, int snapIndex) {
    if (!currentPatch()) return;

    juce::String sourceName;
    if (snapIndex < 0) {
        (isB ? ab().morphB : ab().morphA) = Mutator::captureCurrent(*currentPatch());
        sourceName = "current sound";
    } else {
        if (snapIndex >= PatchVariations::kNumSlots) return;
        auto& s = variations[activeSlot].slots[snapIndex];
        if (!s.filled) return;
        (isB ? ab().morphB : ab().morphA) = s;
        sourceName = "Snapshot " + juce::String(snapIndex + 1);
    }
    rebuildMorphPairs();
    refreshMorphUi();
    mainLayout->getStatusBar().showMessage(
        juce::String("Morph ") + (isB ? "B" : "A") + " set from " + sourceName, 2000);
}

bool MainComponent::setSlotMorphValue(int slot, int group, int value, juce::String& error) {
    if (slot < 0 || slot >= numSlots || !slotPatches[slot]) {
        error = "No patch loaded in slot " + juce::String(slot);
        return false;
    }
    if (group < 0 || group > 3) {
        error = "morph group must be 0-3";
        return false;
    }
    // What the header bar does when its dial is dragged: write the patch, send
    // the value as a parameter of the morph section, and move every knob cell
    // that shows it (issue #64). No undo step, exactly like the dial.
    const int clamped = juce::jlimit(0, 127, value);
    slotPatches[slot]->morphValues[static_cast<size_t>(group)] = clamped;
    synthHub.sendParameter(slot, 2, 1, group, clamped);
    if (slot == activeSlot)
        mainLayout->getHeaderBar().repaint();
    refreshKnobFloater();
    return true;
}

bool MainComponent::playNoteOnSynth(int note, int durationMs, juce::String& error) {
    if (!synthHub.active().isConnected()) {
        error = "No synth connected";
        return false;
    }
    if (note < 0 || note > 127) {
        error = "note must be 0-127";
        return false;
    }
    // Same message as the keyboard floater. The G1 plays it on the slot it has
    // focused, and the protocol carries no velocity.
    synthHub.active().sendNoteOn(note, 100);
    juce::Component::SafePointer<MainComponent> safeThis(this);
    juce::Timer::callAfterDelay(juce::jlimit(10, 10000, durationMs), [safeThis, note]() {
        if (safeThis != nullptr)
            safeThis->synthHub.active().sendNoteOff(note);
    });
    return true;
}

void MainComponent::assignMorphKnob(int knobIndex) {
    if (!currentPatch() || !undoContext()) return;

    // Carrier = a spare morph group (prefer the highest index so we don't steal
    // a low group the user is more likely to use). The synth reports morph-knob
    // positions to the editor, so an empty group is a free, inert control source.
    int group = -1;
    for (int g = 3; g >= 0; --g) {
        bool used = false;
        for (auto& ma : currentPatch()->morphAssignments)
            if (ma.morph == g) { used = true; break; }
        if (!used) { group = g; break; }
    }
    if (group < 0) {
        mainLayout->getStatusBar().showMessage(
            "No free morph group to use as carrier: all 4 are in use", 4000);
        return;
    }

    // Assign the physical knob to that morph group on the synth (native protocol).
    int prevKnob = -1;
    for (int k = 0; k < 23; ++k) {
        auto& ka = currentPatch()->knobAssignments[static_cast<size_t>(k)];
        if (ka.assigned && ka.section == 2 && ka.module == 1 && ka.param == group)
        { prevKnob = k; break; }
    }
    undoManager().beginNewTransaction("Assign Morph Fader Knob");
    undoManager().perform(new KnobAssignAction(*undoContext(), 2, 1, group, knobIndex, prevKnob));

    // Register that morph group as the fader's drive source.
    ab().morphFader.section = 2;
    ab().morphFader.module = 1;
    ab().morphFader.param = group;
    ab().morphFader.knobIndex = knobIndex;
    ab().morphFader.min = 0;
    ab().morphFader.max = 127;
    refreshMorphUi();
    mainLayout->getStatusBar().showMessage(
        "Morph fader assigned to Knob " + juce::String(knobIndex + 1)
        + " (carrier = morph group " + juce::String(group + 1) + ")", 5000);
}

void MainComponent::rebuildMorphPairs() {
    morphPairs.clear();
    if (!ab().morphA.filled || !ab().morphB.filled) return;
    for (auto& be : ab().morphB.entries) {
        int aVal = be.value;
        for (auto& ae : ab().morphA.entries)
            if (ae.section == be.section && ae.moduleId == be.moduleId
                && ae.paramId == be.paramId) { aVal = ae.value; break; }
        if (aVal != be.value)  // only params that actually differ between A and B
            morphPairs.push_back({be.section, be.moduleId, be.paramId, aVal, be.value});
    }
}

void MainComponent::applyMorphPosition(float t) {
    if (!currentPatch() || (!ab().morphA.filled || !ab().morphB.filled)) return;
    t = juce::jlimit(0.0f, 1.0f, t);
    ab().morphPos = t;

    // Live scrub: lerp each differing param and push to model + synth. The
    // connection's coalescing queue collapses rapid ticks. No undo — this is a
    // performance gesture, like a morph knob.
    for (auto& p : morphPairs) {
        int v = juce::roundToInt(p.aVal + (p.bVal - p.aVal) * t);
        auto& container = currentPatch()->getContainer(p.section);
        auto* mod = container.getModuleByIndex(p.moduleId);
        if (!mod) continue;
        auto* param = mod->getParameter(p.paramId);
        if (!param || param->isLocked()) continue;
        if (param->getValue() == v) continue;
        param->setValue(v);
        synthHub.queueParameter(activeSlot, p.section, p.moduleId, p.paramId, v);
    }

    // Morph knob values (protocol: section=2, module=1, param=morphIndex)
    for (int m = 0; m < 4; ++m) {
        // Skip the group used as the fader's knob carrier — the physical knob
        // owns that value; overwriting it here would fight the knob.
        if (ab().morphFader.section == 2 && ab().morphFader.module == 1 && ab().morphFader.param == m)
            continue;
        int av = ab().morphA.morphValues[static_cast<size_t>(m)];
        int bv = ab().morphB.morphValues[static_cast<size_t>(m)];
        int v = juce::roundToInt(av + (bv - av) * t);
        if (currentPatch()->morphValues[static_cast<size_t>(m)] != v) {
            currentPatch()->morphValues[static_cast<size_t>(m)] = v;
            if (synthHub.active().isConnected())
                synthHub.queueParameter(activeSlot, 2, 1, m, v);
        }
    }

    canvasFor(activeSlot).repaintCanvas();
    mainLayout->getHeaderBar().repaint();
    refreshKnobFloater();
}

void MainComponent::armMorphKnobLearn() {
    morphLearnArmed = true;
    refreshMorphUi();
    mainLayout->getStatusBar().showMessage(
        "Turn a front-panel knob to assign it to the Morph fader...", 8000);
}

void MainComponent::clearMorphKnobAssignment() {
    // If we assigned a carrier knob (via the fader's Knob menu), deassign it on
    // the synth too. Learn-based mappings leave ab().morphFader.knobIndex == -1 and reuse a
    // real param's own knob, so we must not touch those.
    if (ab().morphFader.knobIndex >= 0 && ab().morphFader.section == 2 && ab().morphFader.module == 1
        && ab().morphFader.param >= 0 && currentPatch() && undoContext()) {
        undoManager().beginNewTransaction("Remove Morph Fader Knob");
        undoManager().perform(new KnobAssignAction(*undoContext(), 2, 1, ab().morphFader.param, -1, ab().morphFader.knobIndex));
    }
    ab().morphFader.section = ab().morphFader.module = ab().morphFader.param = -1;
    ab().morphFader.knobIndex = -1;
    morphLearnArmed = false;
    refreshMorphUi();
    mainLayout->getStatusBar().showMessage("Morph fader knob assignment cleared", 2000);
}

// Shows the active slot's A-B Snapshot: each slot keeps its own, and a patch
// brings the one saved with it (issue #119). A new patch has none, because
// clearSnapshots() empties the slot's variations before anything else loads.
void MainComponent::resetMorphAB() {
    rebuildMorphPairs();
    morphLearnArmed = false;
    if (mainLayout) {
        mainLayout->getHeaderBar().setMorphFaderPos(ab().morphPos);
        refreshMorphUi();
    }
}

void MainComponent::refreshKnobFloater() {
    if (knobFloaterWindow && knobFloaterWindow->isVisible())
        knobFloaterWindow->refresh();
}

void MainComponent::refreshMorphUi() {
    if (!mainLayout) return;
    auto& hb = mainLayout->getHeaderBar();
    hb.setMorphEndpoints(ab().morphA.filled, ab().morphB.filled);
    hb.setMorphKnobAssigned(ab().morphFader.param >= 0);
    hb.setMorphLearnArmed(morphLearnArmed);
    // Surface the carrier knob in the inspector (only carrier assignments carry a
    // physical knob index; Learn-based ones leave ab().morphFader.knobIndex == -1).
    mainLayout->getInspector().setMorphFaderKnob(ab().morphFader.knobIndex, ab().morphFader.param);
}

void MainComponent::recallSnapshot(int index) {
    if (!currentPatch() || !undoContext() || index < 0 || index >= PatchVariations::kNumSlots)
        return;
    auto& vars = variations[activeSlot];
    auto& snap = vars.slots[index];
    if (!snap.filled) return;

    // Stop any running interpolation before applying an instant recall.
    if (interpolation.active)
        stopInterpolation("instant variation recall");

    // Mark active BEFORE applying so write-through into the recalled slot is a no-op
    vars.activeIndex = index;
    applySnapshot(snap, "Recall Variation " + juce::String(index + 1));

    refreshSnapshotUi();
    mainLayout->getStatusBar().showMessage(
        "Variation " + juce::String(index + 1) + " recalled", 2000);
}

void MainComponent::copySnapshot(int from, int to) {
    if (!currentPatch()) return;
    auto& vars = variations[activeSlot];
    if (from < 0 || from >= PatchVariations::kNumSlots || !vars.slots[from].filled) return;
    vars.copySlot(from, to);
    refreshSnapshotUi();
    mainLayout->getStatusBar().showMessage(
        "Variation " + juce::String(from + 1) + " copied to " + juce::String(to + 1), 2000);
}

void MainComponent::initSnapshot(int index) {
    if (!currentPatch() || index < 0 || index >= PatchVariations::kNumSlots) return;
    variations[activeSlot].initFromDefaults(*currentPatch(), index);
    refreshSnapshotUi();
    mainLayout->getStatusBar().showMessage(
        "Variation " + juce::String(index + 1) + " set to default values", 2000);
}

void MainComponent::interpolateSnapshots(int /*fromIndex*/, int toIndex, float seconds) {
    if (!currentPatch() || toIndex < 0 || toIndex >= PatchVariations::kNumSlots) return;
    auto& toSnap = variations[activeSlot].slots[toIndex];
    if (!toSnap.filled) return;
    startInterpolationTo(toSnap, seconds, toIndex);
}

void MainComponent::startInterpolationTo(const ParamSnapshot& toSnap, float seconds,
                                         int targetVariation) {
    if (!currentPatch() || !toSnap.filled) return;

    // Stop any running interpolation
    if (interpolation.active)
        stopInterpolation("new interpolation");

    // Capture current state as "from"
    interpolation.from.clear();
    interpolation.to.clear();

    // Build matched pairs: current value → target value
    for (auto& e : toSnap.entries) {
        auto& container = currentPatch()->getContainer(e.section);
        auto* mod = container.getModuleByIndex(e.moduleId);
        if (!mod) continue;
        auto* param = mod->getParameter(e.paramId);
        if (!param || param->isLocked()) continue;
        if (param->getDescriptor()->paramClass != "parameter") continue;

        interpolation.from.push_back({e.section, e.moduleId, e.paramId, param->getValue()});
        interpolation.to.push_back({e.section, e.moduleId, e.paramId, e.value});
    }

    interpolation.durationMs = seconds * 1000.0f;
    interpolation.elapsedMs = 0.0f;
    interpolation.targetSnapshot = targetVariation;
    interpolation.targetMorphs = toSnap.morphValues;
    interpolation.active = true;

    const juce::String targetName = targetVariation >= 0
        ? "variation " + juce::String(targetVariation + 1)
        : juce::String("mutator sound");
    std::cout << "[SNAP] Interpolation START -> " << targetName
              << ", " << interpolation.from.size() << " params, "
              << seconds << "s (" << interpolation.durationMs << "ms)" << std::endl;

    mainLayout->getHeaderBar().setInterpolationProgress(0.0f);
    mainLayout->getStatusBar().showMessage(
        "Interpolating to " + targetName +
        " over " + juce::String(seconds, 1) + "s", static_cast<int>(seconds * 1000));

    // Timer: ~30ms ticks for smooth interpolation
    struct InterpTimer : public juce::Timer {
        MainComponent& mc;
        InterpTimer(MainComponent& m) : mc(m) {}
        void timerCallback() override { mc.onInterpolationTick(); }
    };

    interpolationTimer = std::make_unique<InterpTimer>(*this);
    interpolationTimer->startTimer(30);
}

void MainComponent::stopInterpolation(const char* reason) {
    if (!interpolation.active && !interpolationTimer)
        return;

    std::cout << "[SNAP] Interpolation cancelled: " << reason << std::endl;
    interpolation.active = false;
    if (interpolationTimer)
        interpolationTimer->stopTimer();
    interpolationTimer.reset();
    interpolation = {};
    if (mainLayout)
        mainLayout->getHeaderBar().setInterpolationProgress(-1.0f);
}

void MainComponent::onInterpolationTick() {
    if (!interpolation.active || !currentPatch()) {
        std::cout << "[SNAP] Tick ABORTED: active=" << interpolation.active
                  << " patch=" << (currentPatch() != nullptr) << std::endl;
        interpolation.active = false;
        if (interpolationTimer) interpolationTimer->stopTimer();
        interpolationTimer.reset();
        mainLayout->getHeaderBar().setInterpolationProgress(-1.0f);
        return;
    }

    interpolation.elapsedMs += 30.0f;
    float t = juce::jlimit(0.0f, 1.0f, interpolation.elapsedMs / interpolation.durationMs);

    if (interpolation.elapsedMs <= 60.0f || t >= 0.99f)
        std::cout << "[SNAP] Tick: elapsed=" << interpolation.elapsedMs
                  << "ms t=" << t << " duration=" << interpolation.durationMs << "ms" << std::endl;

    // Apply interpolated values and queue changed params for the synth. The
    // connection's coalescing queue collapses repeated ticks on the same
    // parameter to the latest value, so long interpolations stay smooth.
    for (size_t i = 0; i < interpolation.from.size(); ++i) {
        auto& f = interpolation.from[i];
        auto& toE = interpolation.to[i];
        int interpolatedVal = juce::roundToInt(
            f.value + (toE.value - f.value) * t);

        auto& container = currentPatch()->getContainer(f.section);
        auto* mod = container.getModuleByIndex(f.moduleId);
        if (!mod) continue;
        auto* param = mod->getParameter(f.paramId);
        if (!param) continue;

        int oldVal = param->getValue();
        param->setValue(interpolatedVal);
        if (oldVal != interpolatedVal)
            synthHub.queueParameter(activeSlot, f.section, f.moduleId, f.paramId, interpolatedVal);
    }

    canvasFor(activeSlot).repaintCanvas();
    mainLayout->getHeaderBar().setInterpolationProgress(t);

    // Done?
    if (t >= 1.0f) {
        std::cout << "[SNAP] Interpolation COMPLETE (target "
                  << interpolation.targetSnapshot << ")" << std::endl;
        interpolation.active = false;
        if (interpolationTimer) interpolationTimer->stopTimer();
        interpolationTimer.reset();
        mainLayout->getHeaderBar().setInterpolationProgress(-1.0f);
        if (interpolation.targetSnapshot >= 0) {
            // Variation recall: mark it active (mutator auditions don't)
            variations[activeSlot].activeIndex = interpolation.targetSnapshot;
            mainLayout->getHeaderBar().setActiveSnapshot(interpolation.targetSnapshot);
        }

        // Morph knob values land at the end (protocol: section=2, module=1)
        if (currentPatch() && currentPatch()->morphValues != interpolation.targetMorphs) {
            currentPatch()->morphValues = interpolation.targetMorphs;
            if (synthHub.active().isConnected())
                for (int m = 0; m < 4; ++m)
                    synthHub.queueParameter(activeSlot, 2, 1, m,
                        interpolation.targetMorphs[static_cast<size_t>(m)]);
            mainLayout->getHeaderBar().repaint();
        }

        // Queue all final values so the synth lands exactly on the target sound.
        for (size_t i = 0; i < interpolation.to.size(); ++i) {
            auto& e = interpolation.to[i];
            synthHub.queueParameter(activeSlot, e.section, e.moduleId, e.paramId, e.value);
        }

        mainLayout->getStatusBar().showMessage(
            interpolation.targetSnapshot >= 0
                ? "Interpolation complete: Variation " +
                      juce::String(interpolation.targetSnapshot + 1)
                : juce::String("Interpolation complete"), 2000);
    }
}

void MainComponent::initializeModule(int slot, int section, Module* module) {
  if (slot < 0 || slot >= numSlots) return;
  Patch* p = slotPatches[slot].get();
  UndoContext* uc = slotUndoContexts[slot].get();
  if (!module || !p || !uc) return;

  std::vector<RandomizeAction::ParamChange> changes;
  for (auto& param : module->getParameters()) {
      if (param.isLocked()) continue;
      auto* pd = param.getDescriptor();
      if (!pd || pd->paramClass != "parameter") continue;
      int oldVal = param.getValue();
      int newVal = pd->defaultValue;
      if (oldVal != newVal)
          changes.push_back({section, module->getContainerIndex(),
                             pd->index, oldVal, newVal});
  }
  if (changes.empty()) return;

  auto& undo = slotUndoManagers[slot];
  // Use the current transaction if one is already open (multi-select groups calls)
  if (!undo.isPerformingUndoRedo())
      undo.beginNewTransaction("Initialize Module");
  undo.perform(new RandomizeAction(*uc, std::move(changes)));
  canvasFor(slot).repaintCanvas();
  mainLayout->getStatusBar().showMessage(
      "Initialized " + module->getTitle(), 2000);
}

// Always slot-scoped (issue #22): Randomize acts on the patch of the canvas the
// keystroke came from and honours that canvas's own module selection. The Edit
// menu passes activeSlot.
void MainComponent::randomizeSlotParameters(int slot, PatchCanvasComponent& canvas, bool gaussian) {
  if (slot < 0 || slot >= numSlots) return;
  Patch* p = slotPatches[slot].get();
  UndoContext* uc = slotUndoContexts[slot].get();
  if (!p || !uc) return;

  // Auto-exclude list: parameter names that should not be randomized
  static const juce::StringArray excludeNames = {
      "Mute", "mute", "Level", "level", "Vol", "vol",
      "Active", "active", "Bypass", "bypass"
  };

  auto shouldExclude = [&](const Parameter& param) -> bool {
      if (param.isLocked()) return true;
      auto* pd = param.getDescriptor();
      if (!pd) return true;
      if (pd->paramClass != "parameter") return true;  // skip morph/custom
      if (pd->minValue == pd->maxValue) return true;    // no range
      if (pd->maxValue - pd->minValue <= 1) return true; // skip binary switches
      if (pd->role.containsIgnoreCase("level")) return true;
      for (auto& ex : excludeNames)
          if (pd->name.containsIgnoreCase(ex)) return true;
      return false;
  };

  juce::Random rng;

  std::vector<RandomizeAction::ParamChange> changes;

  // If modules are selected, only randomize those; otherwise randomize all
  auto selected = canvas.getSelectedModules();
  std::set<Module*> selectedSet;
  for (auto& [mod, sec] : selected)
      selectedSet.insert(mod);
  bool hasSelection = !selectedSet.empty();
  // Modules excluded from mutation are left alone here too: the manual always
  // said so, but only the Mutator and the MCP bridge actually checked.
  int excludedSkipped = 0;

  auto processContainer = [&](ModuleContainer& container, int section) {
      for (auto& modPtr : container.getModules()) {
          if (!modPtr) continue;
          if (hasSelection && selectedSet.count(modPtr.get()) == 0) continue;
          if (modPtr->isExcludedFromMutation()) { ++excludedSkipped; continue; }
          for (auto& param : modPtr->getParameters()) {
              if (shouldExclude(param)) continue;
              auto* pd = param.getDescriptor();
              int oldVal = param.getValue();
              int newVal;
              if (gaussian) {
                  // Gaussian centered on midpoint, sigma = range/6
                  float mid = (pd->minValue + pd->maxValue) * 0.5f;
                  float sigma = (pd->maxValue - pd->minValue) / 6.0f;
                  float g1 = rng.nextFloat();
                  float g2 = rng.nextFloat();
                  // Box-Muller
                  float z = std::sqrt(-2.0f * std::log(juce::jmax(g1, 1e-10f)))
                            * std::cos(2.0f * juce::MathConstants<float>::pi * g2);
                  newVal = juce::jlimit(pd->minValue, pd->maxValue,
                                        juce::roundToInt(mid + z * sigma));
              } else {
                  newVal = pd->minValue + rng.nextInt(pd->maxValue - pd->minValue + 1);
              }
              if (newVal != oldVal) {
                  changes.push_back({section, modPtr->getContainerIndex(),
                                     pd->index, oldVal, newVal});
              }
          }
      }
  };

  processContainer(p->getPolyVoiceArea(), 1);
  processContainer(p->getCommonArea(), 0);

  if (changes.empty()) {
    if (excludedSkipped > 0)
      mainLayout->getStatusBar().showMessage(
          "Nothing randomized: " + juce::String(excludedSkipped)
          + (excludedSkipped == 1 ? " module is" : " modules are") + " excluded from randomization", 3000);
    return;
  }

  // Single undo transaction with batched synth upload. The RandomizeAction runs
  // against this slot's UndoContext, whose repaint callback already redraws
  // that slot's canvas, so we don't repaint here explicitly.
  int numChanges = static_cast<int>(changes.size());
  slotUndoManagers[slot].beginNewTransaction("Randomize Parameters");
  slotUndoManagers[slot].perform(new RandomizeAction(*uc, std::move(changes)));

  juce::String scope = hasSelection ? " (selection)" : " (all)";
  mainLayout->getStatusBar().showMessage(
      "Randomized " + juce::String(numChanges) + " parameters" + scope
      + (gaussian ? " (Gaussian)" : " (Simple)")
      + (excludedSkipped > 0 ? " - " + juce::String(excludedSkipped)
                                   + (excludedSkipped == 1 ? " excluded module" : " excluded modules")
                                   + " left alone"
                             : juce::String()), 3000);
}

// What the slots add up to, as a fraction of one DSP (module cycles are percentages);
// negative when no slot holds a patch.
float MainComponent::synthDspLoad(int synth) const {
  double total = 0.0;
  bool any = false;
  for (int l = 0; l < kSlotsPerSynth; ++l) {
    const int s = SynthSlot::global(synth, l);
    if (!slotPatches[s])
      continue;
    any = true;
    for (auto* area : {&slotPatches[s]->getPolyVoiceArea(), &slotPatches[s]->getCommonArea()})
      for (auto& mod : area->getModules())
        if (mod && mod->getDescriptor())
          total += mod->getDescriptor()->cycles;
  }
  return any ? static_cast<float>(total / 100.0) : -1.0f;
}

void MainComponent::updateDspLoadDisplay() {
  for (int synth = 0; synth < kMaxSynths; ++synth)
    mainLayout->getSlotBar().setLoad(synth, synthDspLoad(synth));

  activeCanvas().refreshMissingModules();   // a module added or removed

  if (currentPatch() == nullptr) {
    mainLayout->getHeaderBar().setLoadValues(-1.0f, -1.0f);
    return;
  }

  // Sum cycles from all modules in each voice area
  double polyCycles = 0.0;
  for (auto& mod : currentPatch()->getPolyVoiceArea().getModules())
    if (mod && mod->getDescriptor())
      polyCycles += mod->getDescriptor()->cycles;

  double commonCycles = 0.0;
  for (auto& mod : currentPatch()->getCommonArea().getModules())
    if (mod && mod->getDescriptor())
      commonCycles += mod->getDescriptor()->cycles;

  double total = polyCycles + commonCycles;

  // cycles values in modules.xml are already percentages (0-100 scale)
  mainLayout->getHeaderBar().setLoadValues(
      static_cast<float>(polyCycles / 100.0),
      static_cast<float>(total / 100.0));
}

// ── Module presets ───────────────────────────────────────────────────────────

// Parameter lookup by the component-id a preset stores its values under.
static Parameter* findParamByComponentId(Module& m, const juce::String& componentId)
{
  for (auto& p : m.getParameters())
    if (p.getDescriptor() != nullptr && p.getDescriptor()->componentId == componentId)
      return &p;
  return nullptr;
}

void MainComponent::initModulePresetLibrary()
{
  // Presets that ship with the editor. They are registered here rather than
  // inside any one component so every surface reads the same library, and they
  // are never written to disk, so a user pack can never shadow or delete them.
  // Values are p1..p15 in descriptor order, the same way the original editor's
  // own presets get transcribed.
  struct BuiltIn { const char* type; const char* name; std::array<int, 15> values; };
  // The Drum Synthesizer's factory presets, exactly as Clavia shipped them.
  // Read out of a patch holding one module per preset rather than transcribed
  // from the original editor's readouts: the readouts are rounded, several sit
  // on top of each other, and a wrong digit in a decay time is invisible.
  // Clavia lists 30; "Tom2 3" is missing from the patch these came from.
  static const BuiltIn builtIns[] = {
      { "DrumSynth", "Kick 1",
        {  42,  15,  67,  71, 120, 102,  57,  32,  39,  70,   1,  68,  82,  79, 115 } },
      { "DrumSynth", "Kick 2",
        {  43,  26,  76,  74, 105,  94,  63,  18,  78,  55,   1,  76,  65,  25, 123 } },
      { "DrumSynth", "Kick 3",
        {  31,  71,  66,  54, 127,   0,  90,  24,  71,  41,   0,  84,  63,  81, 112 } },
      { "DrumSynth", "Kick 4",
        {  32,  61,  79,  63, 113, 110,  90,   0,   0,  41,   1,  37,  76,  90, 127 } },
      { "DrumSynth", "Kick 5",
        {  36,  39,  71,  73, 104,  92, 111,   0,  40,  49,   0,  34,  88,  79,  69 } },
      { "DrumSynth", "Snare 1",
        {  79,  55,  54,  64, 127,  42, 102,  46,   0,  57,   2,   2,   0, 127, 127 } },
      { "DrumSynth", "Snare 2",
        {  68,   3,  69,  63,  84, 127,  55,  66,  63,  60,   2,  63,  58, 126, 122 } },
      { "DrumSynth", "Snare 3",
        {  64,  23,  56,  65, 120,  84,  26,   0,  19,  65,   2,  24,  65, 127,  98 } },
      { "DrumSynth", "Snare 4",
        {  68,  57,  68,  52, 105,   0,  91,  28,  42,  63,   0,  81,  65, 112, 127 } },
      { "DrumSynth", "Snare 5",
        {  85, 107,  49,  31, 127,  94,   0,   0,  63,  66,   2,  39,  76, 102,  98 } },
      { "DrumSynth", "Tom1 1",
        {  80,  38,  77,  68, 102,  58,  98,  26,  27,  71,   0,  33,  89, 105,  97 } },
      { "DrumSynth", "Tom1 2",
        {  69,  38,  78,  73, 102,  58,  96,  26,  27,  72,   0,  33,  89, 105,  89 } },
      { "DrumSynth", "Tom1 3",
        {  56,  38,  79,  73, 102,  58,  93,  26,  27,  74,   0,  33,  89, 105,  89 } },
      { "DrumSynth", "Tom2 1",
        {  86,   2,  76,  65,  99,   0,  67,   0,  56,  76,   0,  86,  86,  81, 117 } },
      { "DrumSynth", "Tom2 2",
        {  69,   2,  77,  66,  99,   0,  67,   0,  56,  76,   0,  86,  86,  81, 117 } },
      // Tom2 3 was missing from the patch the rest came from; read off the
      // original editor instead. Every value it shares with Tom2 1 and Tom2 2,
      // which differ from each other only in tuning and the two decays, is
      // confirmed by both.
      { "DrumSynth", "Tom2 3",
        {  55,   2,  79,  70,  99,   0,  67,   0,  56,  78,   0,  86,  86,  81, 117 } },
      { "DrumSynth", "Tom3 1",
        {  70,  28,  64,  72, 113,  81, 102,   4,  12,  68,   0,  44,  67,  96,  97 } },
      { "DrumSynth", "Tom3 2",
        {  58,  28,  67,  74, 113,  81, 102,   4,  12,  68,   0,  44,  78,  93,  97 } },
      { "DrumSynth", "Tom3 3",
        {  48,  28,  73,  75, 108,  81, 102,   4,  12,  68,   0,  44,  87,  96, 103 } },
      { "DrumSynth", "Cymb 1",
        { 127,  93,   0,   0,   0, 102,  91,   0,  26,  67,   2, 127,   0,   0, 127 } },
      { "DrumSynth", "Cymb 2",
        { 127,  93,   0,   0,   0, 102,  91,  50,  16,  76,   2, 127,   0,   0, 127 } },
      { "DrumSynth", "Cymb 3",
        { 127, 127,  26,   0,  28,  58, 112,  60,   0,  71,   2,   0,   0,  81, 107 } },
      { "DrumSynth", "Cymb 4",
        { 127, 127,   0,   0,   0, 127, 102, 107,   0,  74,   2, 127,   0,   0, 127 } },
      { "DrumSynth", "Cymb 5",
        {  28, 111,  63,  86,  73,  28,  83,  57,  37,  91,   0,  83,  71, 109, 123 } },
      { "DrumSynth", "Perc 1",
        {  77,  32,  48,  66, 117,  93,  32,  32,  40,  66,   2, 110, 126, 116,  30 } },
      { "DrumSynth", "Perc 2",
        { 127,  99,  73,  69,  86,  71, 110, 120,   0,  66,   2,  47,  20,  49, 114 } },
      { "DrumSynth", "Perc 3",
        {  96,  60,  56,  63, 127,  72,  32,  32,  40,  66,   2,  46,  37,  89,  46 } },
      { "DrumSynth", "Perc 4",
        {  87,  60,  56,  63, 127,  72,  32,  32,  40,  66,   2,  46,  37,  89,  46 } },
      { "DrumSynth", "Perc 5",
        { 110,  93,  79,  89,  92,  79,  92, 127,   0,  79,   0,   0,   0, 127,  89 } },
      { "DrumSynth", "Perc 6",
        {  30,  45,  83,  67, 127, 127,  55, 127,  28,  62,   2,  81,  76,  80,  97 } },
  };

  for (const auto& b : builtIns) {
    ModulePreset preset;
    preset.name = b.name;
    preset.moduleType = b.type;
    for (size_t i = 0; i < b.values.size(); ++i)
      preset.values["p" + juce::String(static_cast<int>(i) + 1)] = b.values[i];
    modulePresets.addBuiltIn(std::move(preset));
  }

  // And those the module data carries (<preset> in a module's entry: G1-Mods' Op4 has its sounds
  // there). A preset's values are the plain parameters in index order, keyed by their component-ids.
  for (const auto& desc : moduleDescs.getAllModules()) {
    if (desc.presets.empty()) continue;
    std::vector<const ParameterDescriptor*> plain;
    for (const auto& pd : desc.parameters)
      if (pd.paramClass == "parameter") plain.push_back(&pd);
    std::sort(plain.begin(), plain.end(),
              [](const ParameterDescriptor* a, const ParameterDescriptor* b) { return a->index < b->index; });
    for (const auto& p : desc.presets) {
      ModulePreset preset;
      preset.name = p.name;
      preset.moduleType = desc.name;
      for (size_t i = 0; i < p.values.size() && i < plain.size(); ++i)
        preset.values[plain[i]->componentId] =
            juce::jlimit(plain[i]->minValue, plain[i]->maxValue, p.values[i]);
      modulePresets.addBuiltIn(std::move(preset));
    }
  }

  modulePresets.setFolder(presetsFolder());
  modulePresets.migrateLegacyDrumPresets(appConfigFolder().getChildFile("drum_presets.txt"));
}

juce::File MainComponent::appConfigFolder()
{
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
             .getChildFile("AnimatekNME");
}

// Presets belong in the shared library when there is one, since that is what
// gets backed up and passed around. Without a library folder configured they
// still have to work, so they fall back beside the settings, which is where the
// DrumSynth presets lived before they became a library.
juce::File MainComponent::presetsFolder() const
{
  auto configured = editorOptions.getPresetsFolder();
  return configured != juce::File() ? configured : appConfigFolder().getChildFile("Presets");
}

void MainComponent::wirePresetCallbacks(InspectorPanel& inspector, int slot)
{
  inspector.setPresetLibrary(&modulePresets);
  // The module faces, so the Parameters list draws a module's buttons as
  // buttons rather than as the bare numbers behind them.
  inspector.setThemeData(&themeData);

  inspector.onPresetRecall = [this, slot](int section, Module* module, int index) {
    recallModulePreset(slot < 0 ? activeSlot : slot, section, module, index);
  };

  inspector.onPresetSave = [this](int, Module* module) {
    if (module == nullptr || module->getDescriptor() == nullptr) return;
    if (!modulePresets.canSave()) {
      mainLayout->getStatusBar().showMessage(
          "Choose a preset library folder in Editor Options to save module presets", 5000);
      return;
    }
    const auto type = module->getDescriptor()->name;
    auto preset = ModulePresetLibrary::capture(*module, modulePresets.suggestName(type));
    if (modulePresets.add(std::move(preset)) < 0)
      mainLayout->getStatusBar().showMessage("ERROR: could not write the preset pack", 5000);
    else
      mainLayout->getStatusBar().showMessage("Saved preset for " + type, 3000);
    refreshInspectorPresets();
  };

  inspector.onPresetDelete = [this](int, Module* module, int index) {
    if (module == nullptr || module->getDescriptor() == nullptr) return;
    modulePresets.remove(module->getDescriptor()->name, index);
    refreshInspectorPresets();
  };

  inspector.onPresetRename = [this](int, Module* module, int index) {
    if (module == nullptr || module->getDescriptor() == nullptr) return;
    const auto type = module->getDescriptor()->name;
    const auto* preset = modulePresets.find(type, index);
    if (preset == nullptr) return;

    auto* dialog = new juce::AlertWindow("Rename Preset", "Preset name:",
                                         juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor("name", preset->name, "");
    dialog->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    dialog->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    dialog->enterModalState(true, juce::ModalCallbackFunction::create(
        [this, dialog, type, index](int r) {
          if (r == 1)
          {
            modulePresets.rename(type, index, dialog->getTextEditorContents("name"));
            refreshInspectorPresets();
          }
          delete dialog;
        }), true);
  };
}

void MainComponent::recallModulePreset(int slot, int section, Module* module, int presetIndex)
{
  if (module == nullptr || module->getDescriptor() == nullptr) return;
  auto* ctx = getSlotUndoContext(slot);
  if (ctx == nullptr) return;

  const auto* preset = modulePresets.find(module->getDescriptor()->name, presetIndex);
  if (preset == nullptr) return;

  // One transaction for the whole recall, so undoing it is a single Ctrl+Z
  // rather than one per parameter the preset happened to change.
  auto& undo = getSlotUndoManager(slot);
  undo.beginNewTransaction("Recall Preset: " + preset->name);

  for (const auto& [componentId, value] : preset->values) {
    auto* param = findParamByComponentId(*module, componentId);
    if (param == nullptr) continue;
    const int oldValue = param->getValue();
    if (oldValue == value) continue;
    undo.perform(new ParameterChangeAction(*ctx, section, module->getContainerIndex(),
                                           param->getDescriptor()->index, oldValue, value));
  }

  // The module may draw its own preset name (the DrumSynth does), which has to
  // follow a recall made from the Inspector rather than from the module itself.
  canvasFor(slot).notePresetRecalled(section, module->getContainerIndex(), presetIndex);
}

void MainComponent::refreshInspectorPresets()
{
  mainLayout->getInspector().refreshMorphList();
}

void MainComponent::saveSnippet(SnipData snip)
{
  auto startFolder = editorOptions.getSnippetsFolder();
  auto chooser = std::make_shared<juce::FileChooser>(
      "Save Snippet", startFolder.exists() ? startFolder : juce::File(), "*.pch");

  chooser->launchAsync(
      juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
      [this, chooser, snip = std::move(snip)](const juce::FileChooser& fc) mutable {
        auto result = fc.getResult();
        if (result == juce::File()) return;

        auto file = result.hasFileExtension(".pch") ? result : result.withFileExtension("pch");
        snip.name = file.getFileNameWithoutExtension();

        auto tempPatch = snipDataToPatch(snip, moduleDescs);
        PchFileIO io(moduleDescs);
        if (io.writeFile(*tempPatch, file))
          mainLayout->getStatusBar().showMessage("Snippet saved: " + file.getFileName(), 3000);
        else
          mainLayout->getStatusBar().showMessage("ERROR: Failed to save snippet", 5000);
      });
}

void MainComponent::importSnippet()
{
  if (!currentPatch() || !undoContext()) return;

  auto startFolder = editorOptions.getSnippetsFolder();
  auto chooser = std::make_shared<juce::FileChooser>(
      "Import Snippet", startFolder.exists() ? startFolder : juce::File(), "*.pch");

  chooser->launchAsync(
      juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
      [this, chooser](const juce::FileChooser& fc) {
        auto result = fc.getResult();
        importSnippetFromFile(activeSlot, result);
      });
}

void MainComponent::importSnippetFromFile(int slot, const juce::File& file)
{
  importSnippetFromFile(slot, file, 3, 3);
}

void MainComponent::importSnippetFromFile(int slot, const juce::File& file,
                                          int targetGridX, int targetGridY)
{
  if (slot < 0 || slot >= numSlots) return;
  UndoContext* uc = slotUndoContexts[slot].get();
  if (!slotPatches[slot] || !uc) return;
  if (!file.existsAsFile()) return;

  PchFileIO io(moduleDescs);
  auto tempPatch = io.readFile(file);
  if (!tempPatch)
  {
    mainLayout->getStatusBar().showMessage("ERROR: Could not read .pch file", 5000);
    return;
  }

  auto snip = patchToSnipData(*tempPatch);
  if (snip.entries.empty())
  {
    mainLayout->getStatusBar().showMessage("ERROR: No modules found in file", 5000);
    return;
  }
  {
    std::vector<int> types;
    for (const auto& e : snip.entries) types.push_back(e.typeIndex);
    if (!slotTakesTypes(slot, types)) return;
  }

  // Offset so snippet lands at the requested grid position.
  int minX = snip.entries[0].gridPos.x;
  int minY = snip.entries[0].gridPos.y;
  for (auto& e : snip.entries)
  {
    minX = std::min(minX, e.gridPos.x);
    minY = std::min(minY, e.gridPos.y);
  }

  slotUndoManagers[slot].beginNewTransaction("Import Snippet");
  slotUndoManagers[slot].perform(new InsertSnippetAction(
      *uc, std::move(snip), targetGridX - minX, targetGridY - minY));

  mainLayout->getStatusBar().showMessage(
      "Snippet imported from " + file.getFileName(), 3000);
}
