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
| `src/app/` | UI and flight logic shared by every target; `hal.h` declares the hardware interface |
| `src/app/strings.h` | All user-visible text |
| `src/app/` flight modules | `flight.h` (model), `opensky_parser`, `geo` (ported GeoUtils), `flight_list` (airborne, closest first), `carousel` (timed and tap-driven rotation), `interval_timer` (poll cadence), `flight_card` (the "Night sky" screen; fonts and spacing picked from the display size), `icons` (line-drawn plane and heading arrow, filled map pin), `theme.h` (colours), `flight_source.h` (non-blocking `request_refresh()`/`poll()` interface) with `demo_flight_source` + `demo_flights` (fixture compiled in) + `demo_details` (made-up sample routes and aircraft for it), `http_client.h` (the one network interface; tests use `platform/fake/fake_http_client.h`), `opensky_fetcher` (OAuth + states query + radius filter over `HttpClient`; blocking, so run off the UI thread on the device) |
| `src/app/route_check` | `apply_route()` picks the leg of a remembered route being flown (position, then heading); `route_fits()` says whether a route is believable from the aircraft's position (the card shows "Unknown route" if not); `heading_fits()` flags a route the aircraft is flying away from (the card shows its airport codes in red) |
| `src/app/` route and aircraft enrichment | Routes: `vrs_client` / `vrs_parser` (one file per airline callsign from `vrs-standing-data.adsb.lol`, CC0 community data, no key) into `route_record.h`. Airline names (by the callsign's 3-letter code) and aircraft (by ICAO address): `adsbdb_client` / `adsbdb_parser`. Both clients use `HttpClient` and answer with `lookup_result.h` (404 = remembered "unknown", other errors = retry later). `lookup_cache.h` (template: 32 entries, TTL, remembers "unknown" too) is used as `route_cache.h`, `airline_cache.h` and `aircraft_cache.h`. `flight_enricher` copies cached answers into flights, then looks up at most `app_cfg::kLookupsPerRefresh` of each kind per refresh, closest first, routes first so each host's requests share a connection. Split in two so the cards never wait for lookups: `apply_cached()` (instant) runs before a list is published, `fill_cache()` (slow, blocking) runs in the CYD fetch task right after, and its answers show up on the next refresh. A TLS handshake can take about 12 s on the ESP32 (certificate chain checked in software), so `Esp32HttpClient` keeps one `HTTPClient`/TLS connection open between requests to the same host. Each `Flight` carries a `FlightRoute` and an `AircraftInfo` (about 230 bytes per flight), so `app_cfg::kMaxFlights` is 64 to stay inside static RAM |
| `src/app/` settings | `settings.h` (the viewer's choices, `active_location()`), `address_book.h` (saved networks with passwords and locations: add, edit, remove, save), `settings_store.h` (saved across restarts: NVS on the CYD, a file in the sim, memory in tests), `network_scanner.h` (Wi-Fi scan), `settings_screen` (menu, pages and editors with `lv_keyboard`, each its own LVGL screen). The platform preloads a book (the CYD from `secrets.h`); once an entry is changed on screen the saved book wins. Choices and edits apply when settings close, brightness at once. `FlightSource::set_networks()` / `configure()` pass them on; `connected_network()` lets "Match Wi-Fi" follow the network. Passwords are stored unencrypted in flash |
| `src/platform/esp32/` | Shared by both boards: `main.cpp` (reads `secrets.h`, builds the services as statics, calls `app_set_observer` and `app_use_flight_source`), `lgfx_hal.cpp` (all of `hal.h`, over the board's `board_display()` from `board_display.h`), `touch_calibration` (resistive panels), `esp32_config.h` (serial, network, fetch task, NVS names), `nvs_settings_store.h`, `esp32_http_client` (Wi-Fi + NTP clock + HTTPS verified against `root_certs.h`, ISRG Root X1 and GTS Root R4; never insecure), `background_flight_source` (FreeRTOS task on core 0 around `OpenSkyFetcher`; coordinates with the UI through `src/app/async_refresh.h`) |
| `src/platform/esp32/secrets.h` | **Gitignored.** Wi-Fi, OpenSky OAuth client and the viewer's location. Copy from the committed `secrets.example.h`. Only `src/platform/esp32/` may include it; values reach `src/app/` as config structs (e.g. `OpenSkyConfig`) |
| `src/platform/sim/` | Desktop simulator: `main()`, HAL via SDL and `std::chrono` |
| `src/platform/fake/` | HAL for tests: hand-driven clock, in-memory display, settable pointer; test controls in `hal_fake.h` |
| `src/platform/cyd/`, `src/platform/s3_5in/` | One per board: `board_display.cpp` (LovyanGFX description of its screen and touch) and `platform_config.h` |
| `src/platform/<name>/platform_config.h` | That platform's hardware constants (display size, pins) |
| `test/fixtures/` | Saved real API responses (e.g. `opensky_states_atl.json`); tests open them by path relative to the project folder |
| `test/test_<module>/` | One Unity test suite per `src/app/` module, each with its own `main()`; `test_hal_fake` checks the fake keeps the `hal.h` contract |
| `docs/` | Developer docs |

### Commands

| Task | Command |
|---|---|
| Build and run the simulator | `pio run -e native -t exec` |
| Build for a board | `pio run -e cyd`, `-e s3_5in_ips`, `-e s3_5in_tn` |
| Simulator with an 800×480 window | `pio run -e native_800x480 -t exec` |
| Run all tests | `pio test -e test` |
| Run one test suite | `pio test -e test -f test_flight_card` |
| Show resolved build config | `pio project config` |

### Architecture rules

- `src/app/` includes only `lvgl.h`, `hal.h` and standard C++. Never SDL, Arduino or
  LovyanGFX headers. Tests run headless, so nothing in `src/app/` may need SDL.
- `hal.h` is a set of free functions. Each build links exactly one implementation,
  chosen by `build_src_filter`: `native` uses sim, `test` uses fake, the board environments use esp32.
- Platform entry points only call `app_setup()` and `app_loop()`.
- Network and storage services become interfaces in `src/app/` with one implementation per
  platform. The simulator and the tests use saved JSON fixtures instead of live APIs.
- No hard-coded literals. Text goes in `src/app/strings.h`, and hardware constants go in
  `platform_config.h`. App code reads the display size from LVGL at runtime, and tests
  compare against those constants. Constants are `constexpr`, live in a namespace, and are
  named `kPascalCase`.
- UI builders return a struct of widget handles (e.g. `FlightCardHandles flight_card_create()`) instead of
  keeping widget pointers in globals. Calling a builder again resets its state.
- In `platformio.ini`, shared settings live in `[base]`. Each env uses `extends = base` and
  starts every list setting with `${base.<key>}`.

### Repository rules

- The default branch is `main`. Never create or use `master`.
- Never commit credentials. Wi-Fi and API keys live in `secrets.h` (gitignored); commit a
  `secrets.example.h` with placeholder values.
- New source files start with:
  `// Copyright 2026 foxms1010` and `// SPDX-License-Identifier: Apache-2.0`. Headers then
  use `#pragma once`.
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
- Memory layout: static RAM (`.bss`/`.data`) is limited to 124,580 bytes, so big buffers must not be static (`BackgroundFlightSource` is allocated in `setup()`). The cyd env builds LVGL with `LV_USE_STDLIB_MALLOC=1` (heap instead of its 64 KB pool) for that reason. Wi-Fi + TLS use about 1.2 MB of flash, so the cyd env uses the `huge_app.csv` partition (3 MB app, no OTA).
- Extras: RGB LED on 4/16/17, light sensor on 34, speaker on 26, microSD slot. USB serial is a CH340.

### Hardware: Freenove ESP32-S3 5" (FNK0115N / FNK0115Q)

- ESP32-S3 module, PSRAM (the build assumes octal, "N16R8"), CH340 USB serial.
- Display: 800×480 16-bit RGB parallel with no controller memory; the frame buffer is in PSRAM.
  DE 40, VSYNC 41, HSYNC 39, PCLK 42, backlight 2; data pins and both models' timing are in
  `src/platform/s3_5in/platform_config.h`.
- FNK0115Q (IPS): GT911 capacitive touch, I2C SDA 19, SCL 20, RST 38; INT (18) is shared with
  the speaker amplifier. FNK0115N (TN, the owner's board): XPT2046 resistive on SPI, CLK 12, MOSI 11, MISO 13, CS 38.
- Source: the sketches in Freenove's FNK0115 repository (CC BY-NC-SA: take facts, not code).
- Not yet verified on hardware.
