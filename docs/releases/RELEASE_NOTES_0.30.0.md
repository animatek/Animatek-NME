# Animatek NME 0.30.0: 40 new modules, and patches that don't get lost

NME now knows the 54 G1-Mods modules, 40 more than 0.29, almost all of them by **zombieFredrik**. It also
closes several ways of losing a patch or a Store.

## 40 new G1-Mods modules

They need a synth (or G1-Emu) running the G1-Mods OS. With Clavia's own, NME works as before.

- **Oscillators and voices:** TZFM, CSaw, Swarm, CZ, Triple, Chip, Trio, Wave, Byte, Organ, Monk, Speak, Op4.
- **Shapers, gates and filter:** Fold, Strike, StrikeFold, LPG, DirtySpike, DirtySpkB, Acid.
- **Effects and more:** Reverb, Rotary, Circles, PLL, Lorenz, ChainVCA.
- **Drums:** Kick8, Snare8, Hat8, Kick9, Snare9, Hat9.
- **Sequencing and control:** Divider, Lucy, Cartesian, Source, ChipArp, Slope, Follow, KnobCV.

If you built an OS with all the modules and NME 0.29 showed only some of them, this is the version you need.

## Finding your way around them

- **On a second row of the module bar**, inside Clavia's own categories, in the theme's second colour. The
  row only shows when the synth has the G1-Mods OS. Long names give way to short ones when they do not fit.
- **F1 explains each one**, in English and Spanish: what it is, how to start and what every control does.
- **The inspector says who made it and what it is based on.**
- **Modules your synth lacks are drawn in grey.** A patch that uses G1-Mods opens whole on a synth without
  that OS, and a strip at the top names the modules that are missing and says the patch will not be sent.

## Patches and Stores that don't get lost

- **Stores after an upload.** With many knobs assigned, about one Store in three was not kept. NME now sends
  the assignments one at a time, and no longer waits three seconds after each Store.
- **One-click Store** could write a patch opened from disk over the bank position of the previous patch. It
  asks where now.
- **Ctrl+S** could write a patch that came from the synth over the file opened before it. It asks now.
- **LOCAL stays in the editor.** Undo, knobs, names, morphs and assignments of a LOCAL slot no longer reach
  the synth.
- **Unsaved changes** no longer look saved after a copy is written somewhere else.

## Uploads

- **Code 6, "Unfinished bubble"** (G1-Emu #81): nothing goes out between the packets of an upload any more.
- **Quick edits stay in order.** A parameter changed right after adding its module could reach the synth
  first and be lost, so the synth played something else than NME showed.
- **A new module no longer takes the custom values** (an OscA's frequency unit, for instance) of a deleted
  one.
- **Taking a parameter out of a morph** reaches the synth.
- **The slot on screen is read when you connect.** With all four slots on, it could stay at "No patch open"
  until you went to another slot and back.

## Editing

- **Choose a MIDI controller by typing.** "MIDI Controller..." opens a small box: write the number or the name
  ("74", "cutoff", "mod wheel") and press Enter. The 120-row submenu is gone.
- **Drop `.pch` files on the window** to open them, or a `.nmset` slot set.
- **Cable drag**, in Editor Options > Cables: NME's way (the default, unchanged), Clavia's, or dragging a cable
  straight off its connector.
- **Caps Lock leaves only the notes** (#127): with it on, no other letter, digit or sign is a shortcut.
  `Shift+Z`, the F keys, the arrows, Esc, Enter, Del and the Ctrl/Cmd/Alt shortcuts still work.
- **The EventSeq starts with Loop on**, as the other sequencers do.
- **Save Patch As** starts in `Patches/User` for a patch that did not come from a file.

## Known

- G1-Mods: two Note Out modules in one patch have hung a real G1. The OS has a likely fix since, not yet tried
  with two. Keep to one Note Out a patch for now.
- G1-Mods: Reverb can crackle on a real G1 in a very heavy patch, and OscString can click.
- On a Micro with G1-Mods, NME still offers Note Out, Ctrl Send and KnobCV, which that OS does not have.
- Most of this has been tested on Linux only. Tell us how it goes on Windows and macOS.
- Still beta: the first-start warning stays.

The binaries are on Patreon and in the Animatek store (a one-time purchase, updates included). Thanks to
zombieFredrik for the modules and much of the editor work, and to bacizone and GitHubberGeko for the reports.
