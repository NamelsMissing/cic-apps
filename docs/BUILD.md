# Building

> [!CAUTION]
> **Do not install your own builds in a car.** No program from this repository has been tested on a real CIC yet.

## On a PC or Raspberry Pi (no QNX needed)
| Command | Result |
|---|---|
| `make` | `out/pc/cicsim` – PC preview (simulated time, scripted input, 1280×480 pictures) |
| `make test` | logic tests (gcc), tool and web tests (Python, Node), installer flow test, rule check |
| `make sh4check` | compiles every CIC source with a free SH4 GCC and checks for floating-point code |
| `make site` | preview pictures and the store page in `docs/` |
| `make cic` | free build of the CIC programs `probe` and `cicapps` (`out/qnxfree/`) |
| `sh tools/freedoom/fetch.sh && sh tools/freedoom/build_pc.sh` | Doom PC preview with the real engine |

The free SH4 compiler is the Debian package `gcc-sh4-linux-gnu`, extracted without root rights
(`apt-get download` + `dpkg -x`).

## Why QNX matters
The CIC runs the QNX 6.3.2 operating system. A program for it must be compiled for the SH4 processor, use the QNX
program loader (`/usr/lib/ldqnx.so.2`) and QNX's own values for file flags, system structures and process access.
The official QNX Momentics 6.3.0 SP3 SDK provides all of this, but is not required:

| Part | QNX Momentics 6.3 | free route (this repository) |
|---|---|---|
| compiler | ntosh-gcc 3.3.5 | Debian gcc-sh4-linux-gnu 14 – done |
| program start, loader | SDK start code | own start code `tools/qnxfree/start.S` – done |
| libraries for linking | SDK | stub libraries with symbol names only – done |
| QNX constants and structures | SDK headers | own file `tools/qnxfree/include/qnx63.h`, evidence in [QNX_VALUES.md](QNX_VALUES.md) – done |

## Status of the CIC programs
- **Test program `probe`:** built with the free route. Whether it runs on the CIC is checked by the test stick.
- **App program `cicapps`:** builds with the free route. Not tested in a car and not on the store page yet.
  Alternative with the QNX SDK: `QNX_HOST=… QNX_TARGET=… python3 tools/build_cic.py`.
- **Doom:** like `cicapps`, plus controller input and faster screen output.
- **Plugin (BMW menu entry):** additionally the HmiMain plugin interface (C++).

## Sticks from the command line
`python3 -I tools/stick_build.py --bin DIR --out X.zip [--apps …] [--mode apps|start|probe|analyse|notfall|uninstall]`
and `python3 -I tools/stick_check.py X.zip`. The store page builds the same sticks in the browser
(`docs/stickbuilder.js`); a test makes sure both produce the same content.
