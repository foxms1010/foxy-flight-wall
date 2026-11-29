# CLAUDE.md

Guidance for Claude Code in this repo. What the project is: [README.md](README.md). Toolchain
setup: [docs/DEV_SETUP.md](docs/DEV_SETUP.md).

---

## Owner sections — written by the project owner

<!-- Claude: read and follow these sections. Never edit them; suggest changes in chat instead. -->

### Goals and current focus

<!-- What you're working toward right now, and what's out of scope. -->
Goals:
1. Adapt the open source FlightWall project to a more compact display.
2. Extend to two operating modes: current flights overhead and follow single flight
3. Use touchscreen in order to navigate settings

I will prototype on windows-based SIM first. Then on CYD. And eventually port to bigger capacitive display.

### How I want Claude to work

<!-- Your preferences: how much to explain, when to act vs. instruct, review style, etc. -->

- Clean architecture separating app logic from hardware layers
- Every call to hardware MUST go through some kind of abstraction layer
- Comments on every function that include the typical contents of docstrings
- Comments inline on lines of code that would benefit from explanation
- Test-driven development - write failing tests first. Then write code to fix them.
- For now while I am in learning mode, guide me instead of writing complete files for me. Eventually we will pivot this and move to Intention-based Programming

---

## AI-maintained sections — kept current by Claude

<!-- Claude: update these whenever layout, commands, rules or hardware facts change. -->

### Layout

| Path | Contents |
|---|---|
| `src/app/` | UI and flight logic shared by every target |
| `src/platform/sim/` | Desktop simulator: `main()`, SDL window, mouse as touch |
| `src/platform/cyd/` | Device firmware: `setup()`/`loop()`, LovyanGFX, Wi-Fi *(planned)* |
| `docs/` | Developer docs |

### Commands

| Task | Command |
|---|---|
| Build and run the simulator | `pio run -e native -t exec` |
| Build the simulator only | `pio run -e native` |

### Architecture rules

- `src/app/` includes only `lvgl.h` and standard C++. Never SDL, Arduino or LovyanGFX headers.
- Each platform owns its entry point and its LVGL setup: tick source, display and input drivers.
  Shared code is reached through functions such as `ui_create()`.
- Each `[env:*]` in `platformio.ini` picks its sources with `build_src_filter`
  (`+<app/> +<platform/NAME/>`).
- Hardware-specific services (network, clock, storage) go behind an interface in `src/app/`,
  with one implementation per platform. The simulator uses saved JSON fixtures instead of
  live APIs.

### Repository rules

- The default branch is `main`. Never create or use `master`.
- Never commit credentials. Wi-Fi and API keys live in `secrets.h` (gitignored); commit a
  `secrets.example.h` with placeholder values.
- New source files start with:
  `// Copyright 2026 foxms1010` and `// SPDX-License-Identifier: Apache-2.0`.
  Code ported from TheFlightWall also gets
  `// Adapted from TheFlightWall (AxisNimble), modified.` (the Apache-2.0 license requires it).
- Pin dependency versions exactly in `lib_deps` (e.g. `lvgl/lvgl@9.2.2`).
- Don't install tools, SDKs, drivers or extensions. Add the steps to `docs/DEV_SETUP.md` and
  tell the user.

### Hardware: ESP32-2432S028R ("Cheap Yellow Display")

- ESP32-WROOM-32, 4 MB flash, **no PSRAM** (about 150–200 KB of heap free once Wi-Fi is running). Use partial
  LVGL draw buffers, one HTTPS request at a time, and filtered ArduinoJson parsing.
- Display: ILI9341, 320×240, SPI on MOSI 13, MISO 12, SCK 14, CS 15, DC 2, backlight 21.
  Some batches use an ST7789 instead (needs color inversion).
- Touch: XPT2046 resistive on its own SPI bus: CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36.
- Extras: RGB LED on 4/16/17, light sensor on 34, speaker on 26, microSD slot. USB serial is a CH340.
