# Handoff: remaining work

Written 2026-12-14. Read [CLAUDE.md](../CLAUDE.md) first for layout, commands and rules.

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

### 1. Prepare shared ESP32 code for the new board

Not started; the owner said "not yet" on 2026-12-14, so ask first.

These files in `src/platform/cyd/` are not specific to that board and should move to a folder
both ESP32 builds compile: `cyd_http_client`, `background_flight_source`, `root_certs.h`,
`nvs_settings_store.h`, and the seeding of the preloaded lists in `main.cpp`. Constants they
use from `platform_config.h` (timeouts, task settings, NVS names) need a shared home too. What
stays per board: display, touch, backlight, pins, draw buffer. `secrets.h` should be one file
for both.

### 2. Platform folder for the new board (due 2026-12-15)

Freenove ESP32-S3 "CYD", 5.0", 800x480
([listing](https://www.amazon.com/dp/B0H93Z5DW2)). The listing title says resistive TN touch.
A community project ([CYD-MacSE](https://github.com/tomtombombadil/CYD-MacSE)) describes a
Freenove 5" with capacitive GT911 touch (FNK0115Q, 16 MB flash, 8 MB PSRAM). **Confirm the
model and touch type from the board's label before writing drivers.** Vendor code:
[Freenove_ESP32_S3_Display](https://github.com/Freenove/Freenove_ESP32_S3_Display).

The app already picks fonts and spacing from the display size. Needed: a `platformio.ini` env,
`hal.h` for the display and touch (capacitive touch needs no calibration), `platform_config.h`
and hardware notes in CLAUDE.md.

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
- `platform/cyd/main.cpp` has no tests, and order matters: anything handed to the app must be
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
