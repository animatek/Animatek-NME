# Animatek NME 0.29.0: a cleaner look, your own shortcuts

A quieter interface with thin outlines instead of coloured boxes, two new themes and a Nord Classic much
closer to Clavia's editor, floaters you can resize, and keyboard shortcuts you can change. 0.28 was never
released, so everything it was going to bring is here as well.

## A cleaner look

- **Thin outlines everywhere.** Buttons, menus, number fields and selectors no longer sit in grey or black
  boxes: they are drawn as a thin line over the window's own background, with a soft highlight under the
  mouse and the theme's accent for what is on. It runs through Editor Options, the MIDI, Synth and Patch
  Settings dialogs, Themes, Keyboard Shortcuts, the header, the SYNTHS list, the module bar, the Patch
  Mutator and the floaters. The `-` / `+` buttons beside numbers are smaller.
- **A proper right-click menu on a parameter**: the parameter's name as a title (with a capital letter), its
  module beside it in grey, and the options lined up under it. In every menu, ticks now sit at the right,
  so the words no longer start halfway across.
- **Modules excluded from the Mutator** show a faint thin frame instead of a thick red one.
- **Load meters** (PVA/E and each synth's row) take the theme's colours and no longer cover their outline.

## Editor Options: Apply

An **Apply** button applies the options (theme, interface size, cables...) and leaves the window open, so
you can try a theme without closing it. **Cancel** goes back to what you last applied.

The **interface size** now goes up to 200 % (it went to 300 %, too large to reach the controls to bring it
back), and never larger than your screen: a setting saved at 300 % opens at what fits.

## Themes

- **Animatek** (it was "Animatek Rack") follows the Animatek theme made for Bitwig: blue accent, cool
  greys, flat knobs. Patches and settings that say the old name still find it.
- **Mono**, new: black, white and greys with a single blue for what is on or chosen. Modules have no
  colours of their own, and cables and jacks are greys and blue (audio white, control blue, logic grey).
- **Nord Classic**, much closer to Clavia's editor: teal graphs with a pale green curve, grey buttons that
  turn pale blue when pressed, group boxes as outlines only, no grid on the desk, and a blue accent instead
  of the gold and green. Choosing it turns flat knobs off, as the original had none.
- **The Themes window follows the theme in use** (it was always dark), and the morph dials, the cable
  filter and the macros outside the patch now show the theme's colours, the same as the patch.

## Floaters you can resize

The **Knob Floater**, the **Patch Mutator** and the **Keyboard Floater** resize from their corner: the
whole panel scales with the window, from 60 % to 150 % of its size, keeping its proportions.

## Duplicate puts the copy below

**Duplicate** places the copy right under the original, in the same column, or in the first free space
further down, instead of a little to the right and below.

## Change any shortcut (#110)

Open **Help → Keyboard Shortcuts...**, click a key and press the new combination; `Escape` cancels.

- If another action already has that key, the window tells you which one and offers to **Swap** them:
  that action takes the key you are replacing, so no action is ever left without a key.
- A row with two keys (Redo: `Ctrl+Shift+Z` and `Ctrl+Y`) changes one key at a time.
- The arrow beside a changed row puts it back; **Restore Defaults** puts back all of them.
- `Escape`, `Enter`, `Tab`, the arrow keys, `+` / `-` without `Ctrl` and the mouse gestures stay fixed.
- The Patch Mutator's keys go without `Ctrl`, which belongs to the editor.
- Your keys are saved with the editor's settings and shared by the app and the plugin. The menus, the
  tooltips and the status messages show the key you chose.

The window has one row per action (Copy, Paste, each slot and each Mutator box have their own), and
`Ctrl+,` (Editor options) no longer shows as `Ctrl+`.

## The computer keyboard plays with the Mutator open (#127)

With Caps Lock on, the note and octave keys reach the keyboard before the Patch Mutator and the patch
shortcuts: `S` plays a D instead of storing two copies of the selected variant. `Shift+Z` resets the zoom
again with Caps Lock on, and `Z` alone shifts the octave down.

## Overlay labels in full (#128)

The MIDI CC, assignment, value and cost labels on the patch are no longer clipped.

## Safer sessions, banks and files

- **Plugin state (#94).** With the editor open, the state the DAW saves is refreshed every two seconds, so
  a DAW that asks for it from another thread no longer saves an old or empty one. A restore that arrives
  from another thread is handed to the editor safely. Restoring a session also empties the slots it does
  not include, instead of keeping the previous patch there.
- **Store to bank.** A patch with G1-Mods modules sent to a synth without that OS is refused with a
  warning before anything happens, and a refused upload can no longer leave a store armed for the next
  patch, which could have written a different patch into that bank position.
- **Patch files.** Overwriting a `.pch` with a patch that has no snapshots removes the old `.var`, which
  used to come back with the file. Recapturing A or B after changing only a Morph value is saved now.
- **Deleting from the browser** asks before deleting for good when the trash does not accept the file.
- **Two synths:** a computer-keyboard note is released on the synth that started it, even if you switch
  synths while holding the key, and held notes are released when NME loses the focus.
- **Linux:** Caps Lock is read from the X server, so it also works in virtual and remote sessions without
  a keyboard LED. An incomplete SysEx stream from a faulty MIDI device can no longer make memory grow
  without limit.

## Known

- The size you give a floater is not remembered after closing NME (nor is its position yet).
- The plugin's project recall (#94) has not been tried in every DAW yet. Tell us how it behaves in yours.
- The shortcut editor has not been tried on every keyboard layout: if a key does not take, please report
  it with your layout.
- G1-Mods: two Note Out modules in one patch can hang a real G1 when the patch loads; one works. Keep to
  one Note Out a patch until it is fixed.
- The bank transfer dialog still lists nine banks on a Micro.
- Still beta: the first-start warning stays.

The binaries are on Patreon and in the Animatek store (a one-time purchase, updates included). Thanks to
bacizone and Omnichordman for the reports behind this version.
