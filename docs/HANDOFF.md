# Handoff: remaining work

Written 2026-12-14, updated 2026-12-24. Read [CLAUDE.md](../CLAUDE.md) first for layout, commands and rules.

## Where things stand

The 5" board (FNK0115N, `s3_5in_tn`) is flashed and working, and is being given away as a
present. The 2.8" CYD also builds. On top of live flights and the settings screens:

- A Christmas greeting at start-up, and Santa's sleigh among the cards on 24 and 25 December.
- Screen off: the moon button, and off and on times to the minute (Settings > Display).
- New boards start with a 30-mile radius, in miles.
- Updates over Wi-Fi on the 5" board: [HANDOFF-ota.md](HANDOFF-ota.md).

All 291 tests passed on 2026-12-24, and `cyd`, `s3_5in_ips`, `s3_5in_tn` and `native` built.

## To check or fix

- The bottom third of the 5" screen flickers for the first 2 to 4 minutes after start-up,
  probably Wi-Fi and TLS work competing for the PSRAM that holds the frame buffer. Lowering the
  pixel clock from 9 MHz to 8 MHz made it worse, so that was undone. LovyanGFX has no bounce
  buffer; a fix likely means changing the display driver.
- The `s3_5in_ips` build has never run on hardware, and the CYD hasn't been flashed with the
  work of 2026-12-24.

## Later

- **Follow a single flight.** The owner's second operating mode (see Goals in CLAUDE.md).
  Dropped on 2026-12-24 for now; scheduled times would need FlightAware.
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
