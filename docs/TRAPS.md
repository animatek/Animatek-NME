# Traps

Things that cost hours and that neither the compiler nor the tests will tell you.
Protocol facts live in `RESEARCH.md`; this file is about the code, JUCE and testing.

## JUCE strings

- `juce::String(char)` does not exist. `juce::String(static_cast<char>('A' + i))` picks the
  `int` overload and prints "66" instead of "B", with no warning. Use
  `juce::String::charToString(c)`.
- `juce::String(const char*)` reads bytes as Latin-1. Any non-ASCII character in a plain
  literal reaches the UI garbled, on every platform. Keep user-visible literals in ASCII; for a
  deliberate glyph use `juce::CharPointer_UTF8` with hex escapes, and for embedded resources
  `juce::String::createStringFromData`. The `check_ascii_literals` target guards this. An
  assertion at `juce_String.cpp:327` on startup means one slipped in.

## macOS menus

`MenuBarModel::setMacMainMenu` builds a real `NSMenu`:

- `PopupMenu::Item::shortcutKeyDescription` is dropped. Put the hint in the item's text on Mac
  (`addShortcutItem`).
- `addCustomItem` components are stripped and leave a blank line. Never put a control in a menu.
- To check that the Mac path compiles from Linux, flip the `#if JUCE_MAC` guards to `#if 1`,
  build, and revert.

## The patched JUCE submodule

`m JUCE` in `git status` is the correct state. The ALSA SysEx reassembly patch
(`packaging/patches/juce-alsa-sysex-reassembly.patch`) is applied at configure time only.
Without it, SysEx over about 256 bytes is cut and cables or modules go missing. Never
`git checkout` inside `JUCE/`: the next incremental build silently loses the fix.

## Sending to the synth

- Fetching a patch: `GetPatch` section requests must be `expectsReply = true`. A burst overruns
  the G1 and sections are dropped without an error.
- Uploading is not the download run backwards: one byte stream cut into packets of at most 166
  decoded bytes. An upload that stops without its `last` packet leaves the synth answering no
  MIDI at all; one empty packet with the last flag releases it. Use the C library
  (`libnmprotocol`) as the reference, not the Java one.
- A cable net has one output at most. In a binary CableDump the type bit belongs to the source
  end; type 0 is a daisy-chained input to input cable.
- Slots have two separate states: pinned (fixed LED, several at once) and selected (blinking LED,
  only one). Never send a slot mask before the synth has reported its real state.
- Meter pairs: even global slot is wire channel B, odd is channel A. Single-light modules use B.
- 2.10 patches: the output Destination is 1-based; in 3.0 it is 0-based.

## Module pointers

Never keep a `Module*` across edits. Use `ModuleRef` and `Patch::getModule(ref)`, which returns
nullptr when the module is gone. Two holders of raw pointers remain on purpose, both guarded and
commented: `PatchCanvas::dragState` and the assignment rows of `InspectorPanel`.

## Testing

- The Debug build draws the canvas several times slower and looks like a regression. Hand out the
  Release from `build-release/` for anything that will be judged by eye.
- To prove a crash is fixed, run the negative control: remove the fix, reproduce it under ASan,
  put the fix back and confirm silence. Run UBSan too; plain `ctest` does not see undefined
  behaviour.
- The editor connects by itself to any Nord it finds and syncs every edit. Check what it is
  connected to before launching it or calling an MCP tool that changes a slot.
- For tests with no synth, run NME with its own `HOME`: it will only find G1-Emu.
- Changes to the C++ side of the MCP bridge need the app restarted. They can be tested straight
  through the socket (`127.0.0.1:51027`, one line of JSON per call) without the Python server.

## Writing

No em dashes in the manual, docs, changelog or commit messages: use a colon, a comma,
parentheses or a new sentence.
