# Installing NYMA on the FM-1

NYMA replaces the FM-1's firmware. It keeps the update entry, so you can always install something else over it,
including M-VAVE's own firmware. At your own risk; keep a backup (step 4 makes one).

**The easiest way:** open [The Firmware Hub](https://thefirmwarehub.com) in Chrome or Edge, find NYMA and click
Install. The steps below are the same by hand, from a Mac Terminal.

## 1. Once: the installer's Python

On a Mac, in Terminal:

```
python3 -m venv ~/fm1-env
~/fm1-env/bin/pip install mido python-rtmidi
```

## 2. Install or update

1. Connect the FM-1 with a USB **data** cable (a charge-only cable is not seen) and switch it on.
2. Quit any app that uses MIDI (DAW, editor, browser tab with Web MIDI): the installer needs the port.
3. Run, from the folder that holds `nyma/` and `nyma.fwsc`:

```
~/fm1-env/bin/python nyma/firmware/bsp/tools/fm1_install.py nyma.fwsc
```

The FM-1 restarts into NYMA. The splash shows the version and build under the name, e.g.
`v1.0  2026-11-28 1a2b3c4`: compare it with the build you meant to install.

`… fm1_install.py --info` shows what is running (NYMA reports `FM-1_1350`).

Your sound, user presets (USER 1–10), scenes and settings stay through updates.

## 3. If something goes wrong

| What you see | What to do |
|---|---|
| `error: FM-1 not found` | Another app has the MIDI port, or the cable is charge-only. Quit MIDI apps, try another cable. |
| A black screen after switching on, every time | NYMA stops itself after three starts in a row that crash before the main screen and waits in update mode (black). Install again (step 2), or run the rescue below. |
| Stuck in update mode, the installer can't reach it | Run the rescue (below). |
| It starts, but behaves oddly | Hold **REC** while switching on: the boot log (below). Send a photo. |
| Start with a clean memory | Hold **SAVE** while switching on, then press **SAVE** again: the user presets, scenes and the last sound are erased (any other button: nothing erased). |

**Update mode by hand:** switch off, hold **OCT−** and **OCT+** together, switch on, and keep them held through
the 3 s countdown until the screen goes black. Any installer or the rescue tool can reach it then. Let go during
the countdown and NYMA starts as usual.

**Rescue** (Felucca's tool; it backs up the whole flash to `~/fm1-rescue/` first; when it waits for update mode,
use the OCT− + OCT+ countdown above):

```
bash -c "$(curl -fsSL https://raw.githubusercontent.com/hugelton/felucca-bsp/main/tools/fm1_rescue.sh)"
```

Answer **no** when it offers to write: it only makes the backup and restarts the FM-1 into NYMA. Then install
again with step 2 if needed.

## 4. Going back to the official firmware

The Firmware Hub's stock firmware entry, Felucca's web installer (it restores M-VAVE's V15/V16) or M-VAVE's own
updater. NYMA's flash areas (0xF0000–0xF3FFF: user presets and scenes, boot log, the sound) are not used by M-VAVE's
firmware in a way that matters: if NYMA finds something else there later, it starts those areas afresh.

## 5. The boot log

Hold **REC** while switching on: instead of the intro, the last bytes of the start log, as hex, until any button.
Each start is one line of codes:

| Code | Means |
|---|---|
| `B0 pp ss` | a start; `pp` the reset cause: `01` power switch, `40` restart after an install, `04` bit set: the watchdog |
| `14 60 85` | the flash chip's id |
| one byte | failed starts in a row before this one (3 → update mode, logged `A9`) |
| `B1 B2` | power and memory guards set up |
| `C0`–`C5` | screen, flash, sound and presets, keys, audio, USB |
| `A8` | update mode chosen by hand (OCT− + OCT+) |
| `C8` | the main loop runs (a good start) |
| `C9` | still running 2 s later |
| `EE vv pppppppp …` | a crash: vector and address (send a photo) |

The log is written once per start (at `C9`, or at a crash), so it costs the flash almost nothing.

## 6. Building it yourself

See the README: `./build_mac.sh` (Docker Desktop and the JieLi toolchain in `../../Abyss/buildtools/`, or `BUILDTOOLS=`) makes `build/nyma.fwsc`.
