# Building FM-106

## Prerequisites

1. **JieLi AC79 (`pi32v2`) toolchain** (`clang`, `ld.lld`, `llvm-objcopy`, `llvm-objdump`) installed at `JIELI_TOOLCHAIN` (default: `$HOME/.jieli/toolchain`; install via `tools/get_toolchain.sh`).
2. **JieLi `fw-AC79_AIoT_SDK`** checkout at `AC79_SDK` (default: `$HOME/fw-AC79_AIoT_SDK`).
3. **Python 3** with `Pillow` (`pip3 install Pillow`).
4. **Host C compiler (`cc` / `gcc`)** for host simulation and unit tests.
5. **Docker** (on macOS / non-x86_64 hosts; on Linux/WSL x86_64 the toolchain runs natively).

```sh
export TZ=UTC
export JIELI_TOOLCHAIN="$HOME/.jieli/toolchain"
export AC79_SDK="$HOME/fw-AC79_AIoT_SDK"
```

---

## Building for M-VAVE FM-1 (Default)

```sh
./build.sh
```

Produces:
- `build/fm106.bin` — application binary
- `build/loader/ota.bin` — RAM update loader
- `build/fm106.fwsc` — installable FM-1 firmware package (`FM-1_907`)

---

## Building for M-Vave SMK-37 (Pro / Elite / MKE-P37 / Starrykey 37 Play)

```sh
# Build all three SMK-37 model packages at once:
./build.sh smk37 all

# Or build a single model (pro, elite, or mke):
./build.sh smk37 pro
./build.sh smk37 elite
./build.sh smk37 mke
```

Produces:
- `build/fm106.bin` — SMK-37 application binary (`BOARD_SMK37=1`)
- `build/loader/ota.bin` — SMK-37 RAM update loader (`BOARD_SMK37=1`)
- `build/fm-106-smk37.fwsc` — M-Vave SMK-37 Pro / Donner Starrykey 37 Play (`SMK-37 Pro_907`)
- `build/fm-106-smk37-elite.fwsc` — M-Vave SMK-37 Elite (`SMK-37 Elite_907`)
- `build/fm-106-smk37-mke.fwsc` — M-Vave MKE-P37 (`MKE-P37_907`)

See [SMK37.md](SMK37.md) for control mappings, flash layout, and installation instructions.

---

## Running Host Tests

Build the SMK-37 packages first and the FM-1 package last (the test suite checks both boards and expects `build/fm106.bin` to be the FM-1 binary), then run `tests/run_tests.sh`:

```sh
./build.sh smk37 all
./build.sh
sh tests/run_tests.sh
```

To run the standalone host simulator and render audio (`WAV`) and screen captures (`PNG`):

```sh
# FM-1 host render (-> build/host/fm106.wav, build/host/fm106-*.png):
sh tests/run_host.sh

# SMK-37 host render (-> build/host/fm106-smk37.wav, build/host/fm106-smk37-*.png):
BOARD=smk37 sh tests/run_host.sh
```
