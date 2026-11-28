# AGENTS.md

This file provides guidance to Codex and other coding agents when working with code in this repository.

## Project

Animatek NME (Nord Modular Editor G1, formerly Nomad2026) reimplements the Nomad editor for the Clavia Nord Modular G1 synthesizer, porting from Java (Swing/JPF) to JUCE/C++17. The original editor requires JDK 8 and is incompatible with Java 9+ due to JPF 1.5.1's classloader design.

## Build Commands

```bash
# Configure (from project root, first time or after CMakeLists.txt changes)
cmake -B build -DCMAKE_BUILD_TYPE=Debug

# Build (macOS has no nproc: the fallback asks sysctl)
cmake --build build -j$(nproc 2>/dev/null || sysctl -n hw.ncpu)

# Run (Linux)
./build/AnimatekNME_artefacts/Debug/AnimatekNME

# Run (macOS: the target is an .app bundle)
open build/AnimatekNME_artefacts/Debug/AnimatekNME.app

# Run original Java editor (for reference/comparison)
cd nomad-0-3_2 && ../jdk8u482-b08/bin/java -jar nomad.jar
```

```bash
# Run unit tests (pure layers: patch codec, SysEx, packetizer, placement)
cmake --build build --target nme_tests && ctest --test-dir build --output-on-failure

# Before pushing: the same tests under the sanitizers. The plain build says
# nothing about undefined behaviour, and CI runs this job.
cmake -B build-asan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build-asan --target nme_tests -j$(nproc 2>/dev/null || sysctl -n hw.ncpu)
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
  ctest --test-dir build-asan --output-on-failure
```

Tests live in `tests/` (doctest, vendored at `libs/doctest/`); CI runs them on
every push (`.github/workflows/ci.yml`), plain and under ASan/UBSan. No linter
is configured.

## Architecture

The JUCE app is minimal scaffolding so far:
- `source/Main.cpp` — `NomadApplication` (JUCEApplication) and `MainWindow` (DocumentWindow)
- `source/MainComponent.cpp` — Root UI component (currently just a splash)
- `CMakeLists.txt` — JUCE is included as a subdirectory, app links against juce_core, juce_gui_basics, juce_gui_extra, juce_audio_basics, juce_audio_devices

JUCE lives at `JUCE/` as a git submodule (juce-framework/JUCE, 8.x). CI checks it out
with `submodules: recursive`; locally run `git submodule update --init` after a fresh clone.
`.github/workflows/build-binaries.yml` (manual `workflow_dispatch`) builds Release
binaries for Linux/Windows/macOS-universal as short-lived artifacts — binaries are
distributed via Patreon and the Animatek store (SureCart, one-time 19 €, updates included:
`https://animatek.net/products/animatek-nme/`, `VersionCheck::kStoreUrl`), never as public
GitHub Releases. Release binaries are normally
built locally (`VERSION=x.y.z bash packaging/build-appimage.sh`) and dropped into
`#Ejecutables/<version>/`.

## Documentation Layout

- `manual/` — user manual (chapters + `07-shortcuts.md`, keep in sync with the in-app shortcuts dialog)
- `docs/` — project docs: STATUS, ROADMAP, MODULE_CHECKLIST, RELEASE_CHECKLIST, PLUGIN_ARCHITECTURE, RESEARCH, MDI_PLAN
- `docs/releases/` — per-version release notes (`RELEASE_NOTES_x.y.z.md`)
- Root keeps only README.md, CHANGELOG.md, CLAUDE.md/AGENTS.md, LICENSE

## Reference Material

All reverse-engineering docs live in `docs/RESEARCH.md` — protocol spec, patch format, module system, PDL2 grammar, and architecture of the original editor. This is the primary reference for implementation work.

### Key data sources (gitignored, present on the Linux workstation only)
| Path | Content |
|------|---------|
| `nmedit/libs/codecs/midi.pdl2` | Binary spec for MIDI SysEx protocol |
| `nmedit/libs/codecs/patch.pdl2` | Binary spec for .pch patch files |
| `nmedit/libs/nordmodular/data/module-descriptions/modules.xml` | All 110+ module definitions (params, connectors, signals) |
| `nmedit/libs/nordmodular/data/module-descriptions/transformations.xml` | Module-to-UI component mappings |
| `nmedit/libs/jnmprotocol2/src/` | Java protocol messages (reference implementation) |
| `nmedit/libs/jpatch/src/` | Java patch data model |
| `nmedit/libs/libnmprotocol/` | C/C++ protocol implementation |

### Protocol essentials
- SysEx envelope: `F0 33 [0:1 cc:5 slot:2] 06 [payload] F7` (the device byte `06` comes after the cc/slot byte)
- All data 7-bit encoded, checksums = `sum % 128`
- 3-second request/response timeout
- Key commands: IAm(0x00), Parameter(0x13), NMInfo(0x14), ACK(0x16), PatchHandling(0x17)

## Environment Notes

The project is worked on from two machines. Check which one you are on (`uname`) before
following a path or a tool below.

### Linux workstation

- Filesystem is NTFS at `/mnt/SPEED` — shell scripts need `bash -c` wrappers, no exec bit support
- The Write tool may produce CRLF line endings on this filesystem — verify with `xxd` when binary-sensitive
- Fish shell escapes `!` in shebangs — use python or heredocs when generating shell scripts
- `nmedit/`, `nomad-0-3_2/`, and `jdk8u482-b08/` are gitignored (local reference only)

### macOS

- Checkout at `~/Documents/GitHub/Animatek-NME` (APFS, zsh, LF line endings: none of the
  Linux notes above apply). AppleClang from the Command Line Tools, CMake from Homebrew.
- The build makes `AnimatekNME.app`; the binary is in `Contents/MacOS/AnimatekNME`.
- AppleClang reports ~430 warnings in a full build (sign and precision conversions,
  missing `override`, hidden overloads). They are not new and not errors.
- Not on this machine: the reference trees (`nmedit/`, `nomad-0-3_2/`, the JDK), so
  `/nomad source` and `/nomad run` have nothing to read, and `/mnt/SPEED`, so neither the
  shared CODE changelog nor `cambios`. Write this repo's `CHANGELOG.md` and report the
  shared entry as pending for the Linux side; do not create the file or a stand-in here.
- Git: `origin` is a fork; `upstream` is `animatek/Animatek-NME`, which the account `gh` is
  signed in with can only read. Push to the fork and open a PR to `upstream`. CI does not
  run on the fork (Actions off), and on such a PR it waits as `action_required` until a
  maintainer approves the workflows.
- CoreMIDI lists a new virtual port only after ~300 ms (ALSA at once): a test that makes
  virtual ports must poll for them, not wait a fixed time. CI only runs on Ubuntu, so
  macOS-only failures show up only when the tests are run here.

## Slash Commands

Use `/nomad` with subcommands for quick reference:
- `/nomad protocol` — SysEx protocol summary
- `/nomad modules [name]` — Browse/search module definitions
- `/nomad patch` — Patch file format reference
- `/nomad run` — Launch original editor
- `/nomad source <keyword>` — Search original Java/C++ source
- `/nomad arch` — Architecture overview
- `/nomad status` — Project roadmap progress

## The shared CODE changelog

On top of this repo's `CHANGELOG.md`, **every meaningful change also gets an entry in
`/mnt/SPEED/CODE/CHANGELOG.md`**: the shared log across the seven projects, and what the panel's
`Cambios` page shows. Without that line the change does not exist outside this repo — which is
exactly what happened until 2026-09-10, when the panel only read the `Animatek.net` changelog.

That entry is the summary: what changed, the real verification, the agent, and the commit or the
path to this repo's changelog. Technical detail stays here and is not duplicated.

- **Write entries with `cambios apuntar "<project>" "<what changed, verification, commit>" -a <agent>`**, not by editing the file: it files them under the date and project without rewriting anything or breaking the symlink (`cambios proyectos` lists the names; if the link is already broken, `cambios reparar`). Never `sed -i`, `>` or a whole-file write on it: that is how the symlink broke three times.
- The path is a **symlink** to the canonical Obsidian note `00 - Sistema/CHANGELOG - CODE.md`.
  Resolve it and edit the target; never replace it with a separate file or start a second copy.
  If it is unavailable, report the blocker instead of inventing another location. It is
  always unavailable on the Mac (see Environment Notes).
- Write under the local date (Europe/Madrid), newest first, one section per project. Re-read the
  current dated block first and patch only your own entry: several agents write there.
- Uncommitted work is marked explicitly as `cambio local, sin commit`.
- The panel picks it up in the next morning's ingest. To see it now:
  `Animatek.net/panel/ingesta/actualizar.sh`.
- **Do not read the whole thing just to write in it.** It grows ~13 KB a day and is split by
  month: the current month in the note, closed months in `CHANGELOG - CODE/AAAA-MM.md` next to
  it. Query it with `cambios` — `cambios buscar "morph"`, `cambios de NME`, `cambios ver
  2026-09-10` — which asks the database and returns the entry, not the file.
