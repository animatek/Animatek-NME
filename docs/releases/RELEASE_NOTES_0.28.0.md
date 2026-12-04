# Animatek NME 0.28.0: your own shortcuts

The keyboard shortcuts are now yours to change, the computer keyboard plays cleanly with the Patch
Mutator open, and a round of fixes makes the plugin keep its state in the DAW project more reliably.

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

The window now has one row per action (Copy, Paste, each slot and each Mutator box have their own), and
`Ctrl+,` (Editor options) no longer shows as `Ctrl+`. Behind it, every shortcut now lives in a single
table, which is what keeps the keys, that window and the menus from drifting apart.

## The computer keyboard plays with the Mutator open (#127)

With Caps Lock on, the note and octave keys reach the keyboard before the Patch Mutator and the canvas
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

- The plugin's project recall (#94) has not been tried in every DAW yet. Tell us how it behaves in yours.
- The new shortcut editor has been tested with the automated tests and on screen, but not yet on every
  keyboard layout: if a key does not take, please report it with your layout.
- The bank transfer dialog still lists nine banks on a Micro.
- Still beta: the first-start warning stays.

The binaries are on Patreon and in the Animatek store (a one-time purchase, updates included). Thanks to
bacizone and Omnichordman for the reports behind this version.
