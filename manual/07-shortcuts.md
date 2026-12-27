# Keyboard Shortcuts

Also available in-app: **Help → Keyboard Shortcuts...**
(Keep this file in sync with the table in `source/ui/ShortcutTable.cpp`, which the keys, that window and the menus all read.)

On macOS, `Ctrl` is `Cmd`. These are the default keys; the ones you change are shown in the window and the menus.

## Changing a shortcut

In **Help → Keyboard Shortcuts...**, click a key and press the new combination; `Escape` cancels.

- If another action already has that key, the window says which one and offers to **swap** them: that action takes the key you are replacing. No action is ever left without a key.
- A row with two keys (Redo: `Ctrl+Shift+Z`, `Ctrl+Y`) changes one key at a time.
- The arrow beside a changed row puts its keys back; **Restore Defaults** puts back all of them.
- Some keys stay fixed and their rows cannot be clicked: `Escape`, `Enter`, `Tab`, the arrow keys (also with `Ctrl+Shift`, which moves slots), `+` / `-` without `Ctrl`, and the mouse gestures.
- The Patch Mutator's keys go without `Ctrl`, which is the editor's, and answer in either case.
- What you change is kept with the editor's settings, so the app and the plugin share it.

## File

| Shortcut | Action |
|----------|--------|
| `Ctrl+N` | New patch |
| `Ctrl+O` | Open patch |
| `Ctrl+S` | Save |
| `Ctrl+Shift+S` | Save as |
| `Ctrl+B` | Preset browser |
| `Ctrl+P` | Patch settings |
| `Ctrl+G` | Synth settings |
| `Ctrl+,` | Editor options |
| `Ctrl+Q` | Quit |

## Edit

| Shortcut | Action |
|----------|--------|
| `Ctrl+Z` | Undo |
| `Ctrl+Shift+Z`, `Ctrl+Y` | Redo |
| `Ctrl+A` | Select all modules in the section |
| `Ctrl+X` / `Ctrl+C` / `Ctrl+V` | Cut / copy / paste modules (paste drops on the next click) |
| `Ctrl+D` | Duplicate selection with cables |
| `Delete`, `Backspace` | Delete selection |
| `Escape` | Cancel a pending paste or add, otherwise clear selection |
| Arrow keys | Nudge selected modules one grid cell |
| `Ctrl+R` | Randomize parameters |
| `Ctrl+Shift+R` | Randomize parameters (gaussian) |

## Canvas

| Shortcut | Action |
|----------|--------|
| `Enter`, double-click | Quick Add module; `Enter` again drops it at the pointer |
| `F1` | Module help for the hovered/selected module |
| `F5` | Toggle parameter values overlay for the whole patch (morphed ones show their range) |
| hover | Rest the cursor on a control to read its value |
| `F7` | Toggle morph groups overlay |
| `F8` | Toggle knob assignments overlay |
| `F9` | Toggle MIDI CC assignments overlay |
| `F3` (or `F10`) | Toggle module DSP cost overlay |
| double-click | Double-click a module to read its DSP cost |
| `+` / `-` | Step the knob, slider or arrow-pair the pointer is over, one value at a time. Hold to repeat; the whole run is one undo step |
| `Z` | Zoom to the selection; press `Z` again to go back to where you were (reset to 100% when nothing is selected) |
| `Shift+Z` | Reset zoom to 100% |
| `Ctrl++` / `Ctrl+-` | Zoom in / out |
| `Ctrl`+wheel, trackpad pinch | Zoom in / out around the pointer |
| `Ctrl+T` | Cycle color theme |
| `Ctrl+W` | Toggle wireframe modules (**macOS: `Cmd+Shift+W`**, because macOS keeps `Cmd+W` for closing windows) |
| `Ctrl+H` | Toggle hardware look (**macOS: `Cmd+Shift+H`**) |
| `Ctrl+I` | Toggle the inspector panel (left side) |
| `Ctrl+Shift+I` | Toggle the patch browser (right side) |
| `Ctrl+L` | Lock opening to the active slot: patches open straight into it, with no question, until you press it again. Same switch as *Ask which slot when opening a patch* in Editor Options. A Micro Modular never asks |
| `S` | Shake cables |
| `C` | Show or hide all cables at once. In the header, press on one cable colour and swipe over the others to set them all the same way |
| Middle-drag | Pan the canvas |
| `Ctrl`-drag a connector | Re-route: lift the cable off that end and drop it on another connector (`Cmd` or `Alt` also work). One undo step |
| Double-click-hold a connector, then drag | With **Editor Options > Cables > Cable drag** set to **Clavia**: lift its cable, like `Ctrl`-drag. In Clavia and Drag off, a drop on the empty canvas removes the cable and `Esc` puts it back. One undo step |
| Drag a connector | With **Cable drag** set to **Drag off**: lift its cable (default NME and Clavia: start a new cable) |
| `Shift`-drag a connector | With **Cable drag** set to **Drag off**: start a new cable from a connector that already has one |

## Slots

| Shortcut | Action |
|----------|--------|
| `Ctrl+1`..`Ctrl+4` | Switch to slot A..D (opens its sub-window if closed) |
| `Ctrl+Shift+1`..`Ctrl+Shift+4` | Show/hide slot A..D's sub-window (**macOS: `Cmd+Alt+1`..`Cmd+Alt+4`**, because macOS keeps `Cmd+Shift+3` and `Cmd+Shift+4` for its screen capture) |
| `F4` (or `F11`) | Focus mode: blow the focused slot up to the full area, and back. `F4` is the advertised key because macOS reserves `F11` for Show Desktop |
| `F6` | Zen mode: closes the inspector and the patch browser and zooms every module to fill the area; press again to restore the panels and the zoom |
| `Shift+F6` | Performance mode: Zen plus no module bar, no status bar and no cables. What stays is the modules and the header with the macros and snapshots. `Esc` or `Shift+F6` leaves |
| Maximise button | The same, on that sub-window's own title bar |
| `Ctrl+Shift+` arrows | Move the focused slot to the neighbouring tile, swapping with whatever is there. Up and down only exist in the four-slot 2x2; nothing happens at an edge |
| Right-click a slot row | Show/hide that slot's sub-window |
| Right-click a patch in the Synth browser | **Load to Slot A..D**: fetch it into a named slot |
| Arrow keys then `Enter` in the Preset browser | Walk the list and load what is selected |
| Arrow keys over the Inspector's preset list | Walk the module's presets, recalling each as you pass it |
| The two arrow buttons in the Preset browser | Load the previous or next entry outright, one click per preset |
| `Ctrl+click` a slot row | Enable/disable the slot without selecting it |

Open slots tile themselves, the way a tiling window manager does: one fills the
work area, two split it down the middle, three go in thirds, four go 2x2. The
layout re-flows whenever you open or close one. Dragging or resizing a
sub-window leaves the windows where you put them from then on; **View > Slots >
Tile Slots** puts them back.

The **ABCD** button in the header bar, right of MUT, goes further: it puts the
slots back in A, B, C, D order within that tiling, so four open slots land as
A|B over C|D whatever order you opened or shuffled them into. It also drops
focus mode and a dragged-about layout on the way, and it greys out when there
is nothing left to put in order. **View > Slots > Reset Slot Order (ABCD)** is
the same thing.

## Floaters

| Shortcut | Action |
|----------|--------|
| `Ctrl+5` | Knob Floater |
| `Ctrl+6` | Keyboard Floater |
| `Ctrl+7` | Patch Notes |
| `Ctrl+8` | Patch Mutator |
| `Ctrl+9` | SysEx Monitor |

### Playing from the computer keyboard

In the standalone app, with **Caps Lock** on, the computer keyboard plays the synth through the
Keyboard Floater, so DRONE, REPEAT and its octave apply. The floater does not have to be open; when
it is, its keys light up as they sound. Text fields still take what you type.

| Key | Action |
|-----|--------|
| `A W S E D F T G Y H U J K O L P ;` | C up to the E of the next octave (`;` is `Ñ` on a Spanish layout) |
| `Z` / `X` | Octave down / up |

While Caps Lock is on, the other letters, the digits and signs such as `+` and `-` do nothing, so a
slip while playing does not run a shortcut. `Shift+Z` (reset zoom), the F keys, the arrows, `Esc`,
`Enter`, `Del` and every `Ctrl` or `Alt` chord work as always.

## Sub-window (the one with focus)

All of these act on that window's own slot and selection.

| Shortcut | Action |
|----------|--------|
| `Ctrl+R` / `Ctrl+Shift+R` | Randomize parameters (uniform / gaussian) |
| `Ctrl+S` / `Ctrl+Shift+S` | Save / Save as |

## Patch Mutator (window focused)

| Shortcut | Action |
|----------|--------|
| `1`-`8` | Focus Mother / Children / Father |
| `O` / `T` | Copy focused sound to Mother / Father |
| `E` / `U` | Mutate from focused / from Mother |
| `N` | Randomize |
| `I` / `X` | Interpolate / Cross (Mother + Father) |
| `S` | Save focused sound to Temporary Storage |
| Shift+drag | Interpolate two sounds |
| Ctrl+drag | Cross two sounds |
