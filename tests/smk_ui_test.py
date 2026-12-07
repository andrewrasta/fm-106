#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The SMK-37 mapping on the host (tests/host.c with BOARD_SMK37): the keys with velocity, the outer keys, the pads and
their lights, the fader banks, the wheels, the knobs and the pages. Builds build/host/fm106-smk37-test, runs
tests/smk/*.txt, checks what comes out (MIDI out, the dumped state, the pad colours, the sound). Exit 1 on a failure.

  python3 tests/smk_ui_test.py
"""
import re
import struct
import subprocess
import sys
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "host"
BIN = OUT / "fm106-smk37-test"
fails = 0


def check(name, ok, detail=""):
    global fails
    print(("  ok    " if ok else "  FAIL  ") + name + ("" if ok else f"  ({detail})"))
    fails += not ok


def run(script):
    out = subprocess.run([str(BIN), str(OUT / f"smk-{script}"), str(ROOT / "tests" / "smk" / f"{script}.txt")],
                         capture_output=True, text=True, check=True).stdout
    dumps = {}
    for ln in out.splitlines():
        m = re.match(r"\s*(\d+) ms  (PADS|STATE)(.*)$", ln)
        if m:
            dumps.setdefault(int(m[1]), {})[m[2]] = m[3].strip()
    return out, dumps


def state(d, t):
    return {k: int(v) for k, v in (kv.split("=") for kv in d[t]["STATE"].split())}


def pads(d, t):
    return [((c >> 8) & 255, (c >> 16) & 255, c & 255) for c in (int(x, 16) for x in d[t]["PADS"].split())]


def rms(path, t0, t1):
    with wave.open(str(path)) as w:
        fr = w.getframerate()
        w.setpos(int(t0 * fr / 1000))
        raw = w.readframes(int((t1 - t0) * fr / 1000))
    v = struct.unpack("<%dh" % (len(raw) // 2), raw)
    return (sum(x * x for x in v) / max(len(v), 1)) ** 0.5


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(["cc", "-O1", "-Wall", "-Wno-unused-function", "-DDINGHY_HOST", "-DBOARD_SMK37=1", '-DAPP_VER="test"',
                    "-I" + str(ROOT / "firmware/hal"), "-I" + str(ROOT / "firmware/src"),
                    "-I" + str(ROOT / "firmware/gen"), "-o", str(BIN),
                    str(ROOT / "firmware/src/fm106.c")], check=True)

    print("== keys: velocity, the outer keys")
    out, d = run("keys")
    check("a key sends its velocity (C4 at 10, then at 127)", "MIDI out 90 60 10" in out and "MIDI out 90 60 127" in out)
    soft, hard = rms(OUT / "smk-keys.wav", 500, 1000), rms(OUT / "smk-keys.wav", 1800, 2300)
    check("velocity scales the VCA level: a hard key is louder (> x1.3)", soft > 0 and hard / soft > 1.3, f"{soft:.0f} {hard:.0f}")
    check("the lowest key is C3 (keybed 0, OCTAVE 0), with its velocity", "MIDI out 90 48 90" in out and "MIDI out 80 48 0" in out)
    check("the highest key is C6 (keybed 36)", "MIDI out 90 84 70" in out)
    check("OCT- moves the outer keys too (C2)", "MIDI out 90 36 50" in out)

    print("== pads: white keys in performance mode, 16-step grid on SEQ page")
    out, d = run("pads")
    p0 = pads(d, 100)
    check("at rest: pad 0 (G4) cyan, pad 3 (C5) & pad 12 (C4) amber",
          p0[0] == (0, 55, 85) and p0[3] == (85, 55, 5) and p0[12] == (85, 55, 5), p0[:6])
    check("pad 8 plays F3 (MIDI 53, vel 110) and lights Roland red",
          "MIDI out 90 53 110" in out and "MIDI out 80 53 0" in out and pads(d, 500)[8] == (120, 15, 10))
    check("pad 12 plays C4 (MIDI 60, vel 95)", "MIDI out 90 60 95" in out and "MIDI out 80 60 0" in out)
    check("BTN_SEQ switches to PAGE_SEQ (page 9)", state(d, 1500)["page"] == 9)
    check("pad 3 on PAGE_SEQ toggles step 3, selects cursor 3, and lights",
          state(d, 1900)["seq_cur"] == 3 and state(d, 1900)["seq_n3"] == 1 and pads(d, 1900)[3] == (120, 15, 10))

    print("== faders: 4 banks (VCF, ENV, DCO, FX) with pickup guard")
    out, d = run("faders")
    s0 = state(d, 400)
    s1 = state(d, 1100)
    check("faders at rest after power-on: preset values untouched", s0["bank"] == 0 and s0["cutoff"] != 100, s0)
    check("bank A (VCF): FREQ 100, RES 40, ENV 80, LFO 20",
          (s1["cutoff"], s1["res"], s1["env"], s1["lfo"]) == (100, 40, 80, 20), s1)
    check("FADER BANK -> bank B (ENV)", state(d, 1500)["bank"] == 1)
    s2 = state(d, 2000)
    check("bank B: ATK 90, REL 110; unmoved fader 2 (SUS) and bank A cutoff untouched",
          s2["atk"] == 90 and s2["rel"] == 110 and s2["sus"] == s0["sus"] and s2["cutoff"] == 100, s2)
    s3 = state(d, 2600)
    check("cycle back to bank A: FREQ follows fader 0 again (50)", s3["bank"] == 0 and s3["cutoff"] == 50, s3)

    print("== wheels: pitch bender and mod wheel")
    out, d = run("wheels")
    check("at rest: no bend, no mod", state(d, 400)["bend"] == 0 and state(d, 400)["mod"] == 0)
    check("pitch wheel up: positive bend (+8192)", state(d, 900)["bend"] == 8192, state(d, 900))
    check("pitch wheel back to rest: 0", state(d, 1400)["bend"] == 0)
    check("pitch wheel down: negative bend (-8192)", state(d, 1900)["bend"] == -8192, state(d, 1900))
    check("mod wheel up: LFO depth raised (> 60)", 60 < state(d, 2700)["mod"] <= 127, state(d, 2700))
    check("mod wheel back to rest: 0", state(d, 3300)["mod"] == 0)

    print("== knobs and pages")
    out, d = run("knobs")
    s0 = state(d, 200)
    s1 = state(d, 600)
    check("ENC_PRESETS advances patch to 1", s1["patch"] == 1, s1)
    check("BTN_RIGHT (>): next page (PAGE_VCF2 = 1)", state(d, 800)["page"] == 1)
    check("BTN_LEFT (<) twice: wraps to last page (PAGE_SEQ = 9)", state(d, 1100)["page"] == 9)
    check("BTN_ENV: jumps to PAGE_ENVELOPE (page 4)", state(d, 1400)["page"] == 4)

    print("ALL SMK UI TESTS PASSED" if not fails else f"{fails} SMK UI TEST(S) FAILED")
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
