# Handoff: remaining work

Written 2026-12-14, updated 2026-12-24. Read [CLAUDE.md](../CLAUDE.md) first for layout, commands and rules.

## Where things stand

The 2.8" CYD (320x240) runs:

- Live OpenSky flights on the "Night sky" card, tap to skip.
- Airline, aircraft type and registered owner from adsbdb; routes from the VRS standing data.
  "Unknown route" when a route is missing or can't fit the aircraft's position.
- Settings from the gear: Wi-Fi, Location, Display, "Restore original lists", and on-screen
  adding, editing and deleting of networks and locations.
- One-time touch calibration on first start (hold the screen while it starts to redo it).

All 238 tests pass and `native` and `cyd` build. The simulator also has an 800x480 window
(`native_800x480`), last built with stage 3. CYD static RAM is about 108 KB of 124,580 bytes;
flash about 1.5 MB of 3 MB.

Stages 1 to 3 of the redesign (card, settings screens, on-screen typing) are committed. The
owner has checked them on the board: the card, routes, gear, Wi-Fi scan, adding a Wi-Fi network
with the keyboard, new entries surviving a restart, "Restore original lists", the map pin, and no
memory errors with the keyboard open.

## To do, in order

The owner flashes the board and checks after each step. Test-first, as CLAUDE.md says.

### 1. Shared ESP32 code

Done 2026-12-24 and checked by the owner on the board: shared code is in `src/platform/esp32/`, and each
board folder holds only `board_display.cpp` and `platform_config.h`. `secrets.h` moved to
`src/platform/esp32/`.

### 2. First run on the 5" board

Code written 2026-12-24 (`src/platform/s3_5in/`, environments `s3_5in_ips` and `s3_5in_tn`);
`s3_5in_tn` compiles; **not yet flashed** (`s3_5in_ips` not compiled). See DEV_SETUP section 5. The owner's board is FNK0115N (TN,
resistive), so build `s3_5in_tn`. Then check: picture steady and colors right, taps land where touched after calibration, no dropped lines while the screen redraws, live data.

### Network status (added 2026-12-24)

The empty card says why it is empty, old flights are marked "Offline" or "Not updating", and
the Wi-Fi page marks the network in use and any that failed. Tests and builds pass; **not yet
seen on a board**.

### 3. Turn the display off and on

Asked for by the owner on 2026-12-14: a way to turn the display off while the board stays
powered, and a way to turn it back on. Not designed. Ask before building:

- **How to turn it off:** a button in settings, a long press on the card, a physical button (the
  CYD has BOOT and RST buttons; check which the new board has), a schedule, or the room going
  dark (the CYD has a light sensor on GPIO 34).
- **How to turn it on:** a tap anywhere is the obvious choice. That tap should only wake the
  screen, not skip a flight or press a button underneath.
- **While off:** whether to keep fetching flights (the card is current on waking) or pause (no
  OpenSky credits or lookups used).

What exists: `hal_set_brightness(0)` should turn the CYD's backlight off (not yet tried). The
settings' brightness steps stop at 20% on purpose, so "off" needs to be its own action.

## Later

- **Follow a single flight.** The owner's second operating mode (see Goals in CLAUDE.md). Not
  designed: ask how a flight is chosen and what the screen shows before building.
- **README.md** is out of date: it says nothing works and names FlightAware as the source.
- **Template backport** of general lessons to the owner's `cyd-reference-architecture` repo,
  put off by the owner. Project-neutral parts only, no flight code.

## Things that are easy to get wrong

- Never read out, print or commit `secrets.h`; the repo is public. It holds `kLocations`,
  `kNetworks` and the OpenSky client (shape in `secrets.example.h`). To check a change to the
  template, build a scratch copy of the project with the template as its `secrets.h`.
- `secrets.h` is used until something is edited on the board's screen. After that the saved
  book wins, until "Restore original lists".
- Passwords saved on the board are unencrypted flash.
- Static RAM is tight: big objects go on the heap (`BackgroundFlightSource` does).
- `platform/esp32/main.cpp` has no tests, and order matters: anything handed to the app must be
  created first (the scanner was once passed before it existed).
- On Windows, put `C:\msys64\ucrt64\bin` first on `PATH` before running `pio`.

## Route data

- VRS standing data is community-submitted, so some entries will be wrong (corrections:
  sdm.virtualradarserver.co.uk). The files come from adsb.lol; the same data is on
  github.com/vradarserver/standing-data if that stops.
- adsb.lol's `/api/0/routeset` is not used: it returned an empty 201 to scripts, and its
  `plausible` flag is cached from the first caller.
- FlightAware AeroAPI (owner's own key, about $5 of free use a month, personal use only; card
  requirement and spending cap unconfirmed) is still an option for current routes.
- hexdb.io had better aircraft type coverage but stale routes, and is free for personal use
  only. Not adopted.
