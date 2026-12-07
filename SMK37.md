# FM-106 on the M-Vave SMK-37

Ported to the M-Vave SMK-37 by andrii.tsyhanok (ra5ta).

FM-106 builds natively for the M-Vave SMK-37 family of 37-key synth keyboards built on the same JieLi AC7911B (`pi32v2`) dual-core processor as the FM-1. The default FM-1 build (`./build.sh`) is byte-for-byte unchanged; all SMK-37 hardware support is gated behind `BOARD_SMK37`. On the SMK-37 it runs the full 6-voice dual-core Roland Juno-106 engine (PolyBLEP DCO, IR3109 24 dB/oct OTA ladder VCF, 4-position HPF, NEC uPD7811G 14-bit ADSR, MN3009 BBD Stereo Chorus, Tape insert, 128 factory presets, 128 user presets, arpeggiator, and 64-step sequencer) with 37 velocity-sensitive keys, 16 RGB velocity pads, 4 banked faders, pitch and modulation wheels, and 8 endless encoders.

## Supported Models

| Keyboard Model | Package File | Package Identity |
| --- | --- | --- |
| **M-Vave SMK-37 Pro** / **Donner Starrykey 37 Play** | `build/fm-106-smk37.fwsc` | `SMK-37 Pro_907` |
| **M-Vave SMK-37 Elite** | `build/fm-106-smk37-elite.fwsc` | `SMK-37 Elite_907` |
| **M-Vave MKE-P37** | `build/fm-106-smk37-mke.fwsc` | `MKE-P37_907` |

All four keyboards share the same circuit board, pinout, and 1 MiB NOR flash layout. Each package carries its model's identity string so M-Vave's official updater (`M-UPGRADE`) accepts that unit's stock firmware package when returning to stock.

## Controls Mapping

| SMK-37 Control | FM-106 Function |
| --- | --- |
| **Keys F3..G5 (middle 27, keybed 5..31)** | The FM-1's 27 keys, with per-key two-contact velocity (using the unit's factory calibration curves in `0xC1000` `trimdat`) scaling the voice VCA and step sequencer recording |
| **Keys C3..E3 & G#5..C6 (outer 10, keybed 0..4 & 32..36)** | Extend the playable keyboard down to `C3` and up to `C6` at `OCTAVE 0` (shifted by `OCTAVE-` / `OCTAVE+`), with velocity, step sequencer entry, and USB-MIDI out |
| **Pads 1–16 (Synthesizer pages)** | Play the 16 white keys `F3`..`G5` with velocity: bottom row (`Pads 9–16`) = `F3`..`F4`, top row (`Pads 1–8`) = `G4`..`G5`. Lit in the 1980s Juno-106 palette (cyan on natural keys, Roland amber on `C` roots and `F3`, Roland red while sounding) |
| **Pads 1–16 (`SEQ` page)** | 16-step sequencer grid in reading order (`Pads 1–8` top row, `Pads 9–16` bottom row): tap a pad to select and toggle that step in the active 16-step window. Lit white on the playhead, Roland red on the selected cursor step, Roland amber on active steps, dim cyan on downbeats |
| **K1** | `MASTER` output volume |
| **K2 / K3 / K4** | `SELECT` (cursor / menu selection) / `ALGORITHM` (bank / category) / `PRESETS` (browse 128 factory + 128 user patches) |
| **K5..K8** | `KNOB 1..4` — the 4 parameters on the active edit page (relabeled `K5`..`K8` in the on-screen header) |
| **PATCH** | `HOME`: return to `PAGE_VCF` or exit menus |
| **PARA** | `EDIT`: cycle through the 10 edit pages (`VCF`, `VCF 2`, `DCO`, `DCO 2`, `ENV`, `LFO`, `ARP`, `FX`, `TAPE`, `SEQ`); on `SEQ`, tap for note menu or hold (0.5 s) for pattern menu |
| **CHORD** | `ENV`: jump to `ENVELOPE` (`ATK`, `DEC`, `SUS`, `REL`), or toggle step slide on `SEQ` |
| **NOTE REPEAT** | `LFO`: jump to `LFO` (`RATE`, `DELAY`, `PWM MD`) |
| **FX** | `FX`: toggle between `FX` (`CHO`, `HPF`, `VCA`, `LEVEL`) and `TAPE` (`TAPE`, `MIX`, `RATE`, `CHAR`) |
| **SCALE** | `SEL`: toggle VCA mode (`ENV` / `GATE`), confirm menu items, or clear step (tap) / clear pattern (hold 0.5 s) on `SEQ` |
| **ARP** | `ARP`: jump to Arpeggiator page (`ARP`, `MODE`, `ARAT`, `ARNG`) |
| **SEQ** | `SEQ`: jump to 64-step Sequencer page (`SEQ`, `LEN`, `DIV`, `GATE`) |
| **SEQ PLAY / SEQ REC** | `PLAY` (start/stop sequencer) / `REC` (arm live/step recording; `REC` + `PLAY` starts a 4-beat count-in) |
| **GLOBE** | `GLO`: open/close `SYSTEM` & `MIDI` configuration menu |
| **BT** | `SAVE`: tap to quick-save current patch to a user slot; hold (0.5 s) to open the user patch name editor (`U11`–`U88`, `B11`–`B88`) |
| **OCTAVE- / OCTAVE+** | Shift keyboard octave (`-2` to `+2` octaves) |
| **`<` / `>`** | Step backward / forward through all 10 parameter pages (`VCF` &harr; ... &harr; `SEQ`) |
| **FADER BANK** | Cycle the 4 fader banks `A` &rarr; `B` &rarr; `C` &rarr; `D` (button LED lit on banks `B`, `C`, `D`, active bank shown in header as `FB:VCF`, `FB:ENV`, `FB:DCO`, `FB:FX`):<br>- **Bank A (`FADERS A: VCF`)**: `CUTOFF`, `RESO`, `VCF ENV`, `VCF LFO`<br>- **Bank B (`FADERS B: ENV`)**: `ATTACK`, `DECAY`, `SUSTAIN`, `RELEASE`<br>- **Bank C (`FADERS C: DCO`)**: `SUB LVL`, `NOISE`, `PWM`, `DCO LFO`<br>- **Bank D (`FADERS D: FX`)**: `CHORUS` (`OFF`/`I`/`II`/`I+II`), `HPF` (`BST`/`FLT`/`236`/`754`), `TAPE MIX`, `VCA LVL` |
| **Faders 1–4** | Control the 4 parameters in the current fader bank with pickup guard (a fader takes effect only once moved after power-on or a bank switch, so patches never jump) |
| **Pitch wheel** | Pitch bend, &plusmn;2 semitones (self-calibrating center and range, scaled by `B.DCO` and `B.VCF` bend depth) |
| **Mod wheel** | DCO LFO vibrato depth (`0`..`127`, self-calibrating) |
| **KNOB BANK (held)** | `PANEL CHECK` hardware diagnostic screen (flash JEDEC ID, `trimdat` calibration status, ADC health, faders, battery, wheels, buttons, key velocity, and live pad readings) |
| **OCTAVE- held at power-on** | USB rescue / recovery mode |

## Building

See [BUILDING.md](BUILDING.md) for toolchain and SDK prerequisites.

```sh
./build.sh smk37 all        # builds build/fm-106-smk37.fwsc, fm-106-smk37-elite.fwsc, fm-106-smk37-mke.fwsc
./build.sh smk37 pro        # SMK-37 Pro / Starrykey 37 Play only
./build.sh smk37 elite      # SMK-37 Elite only
./build.sh smk37 mke        # MKE-P37 only
./build.sh                  # FM-1 build (build/fm106.fwsc, byte-identical to upstream)
sh tests/run_tests.sh       # run all FM-1 and SMK-37 host tests
```

## Installing

Connect the keyboard over USB and run `tools/fm1_install.py` with the package matching your model:

```sh
python3 tools/fm1_install.py build/fm-106-smk37.fwsc          # SMK-37 Pro / Starrykey 37 Play
python3 tools/fm1_install.py build/fm-106-smk37-elite.fwsc    # SMK-37 Elite
python3 tools/fm1_install.py build/fm-106-smk37-mke.fwsc      # MKE-P37
```

`fm1_install.py` requires `mido` and `python-rtmidi` (`pip3 install mido python-rtmidi`). It verifies that the package matches the connected keyboard before staging an update.

## Returning to Stock Firmware

Install M-Vave's official `.fwsc` package for your keyboard model using M-Vave's **M-UPGRADE** utility (or `python3 tools/fm1_install.py --force <stock.fwsc>`). Because the installed firmware preserves your keyboard's model name and region table, M-UPGRADE accepts the official package directly.

## Flash Layout & Safety

Every flash erase and write in both the application (`firmware/hal/fm1_flash.h`, `firmware/src/smk_store.h`) and the RAM update loader (`firmware/loader/loader.c`) is checked at compile time and runtime against `firmware/hal/fm1_flash_map.h`:

| Flash Range | Purpose | Access |
| --- | --- | --- |
| `0x00000–0x03FFF` | Boot header, SPL (`uboot.boot`), `isd_config.ini` | **Protected (never erased/written)** |
| `0x04000–0x9CFFF` | Application area (`PRCT`, 612 KiB) | Written only by the update loader |
| `0x9D000–0x9DFFF` | FM-106 settings sector (4 KiB) | App store |
| `0x9E000–0x9FFFF` | 128 user presets (`U11`–`U88`, `B11`–`B88`, 8 KiB) | App store |
| `0xAF000–0xAFFFF` | Data store owner tag (`SMK37DATAFM106\0\0`, 4 KiB) | App store (clears stale data once on first boot) |
| `0xBB000–0xBFFFF` | Update loader staging (`0xBB000`) & OTA record (`0xBFF00`) | App OTA / update loader |
| `0xC0000–0xC0FFF` | `BTIF` (Bluetooth pairing) | **Protected (never erased/written)** |
| `0xC1000–0xC1FFF` | `USRTRIM` (`trimdat` factory key/pad/wheel calibration) | **Protected (read-only, never erased/written)** |
| `0xC2000–0xEAFFF` | `USRFLASH` (stock key, knob, and fader MIDI mappings) | **Protected (never written by FM-106)** |
| `0xF4000–0xFDFFF` | `USR` (stock resources) | **Protected (never erased/written)** |
| `0xFF000–0xFFFFF` | `key_mac` (factory MAC / key sector) | **Protected (never erased/written)** |
