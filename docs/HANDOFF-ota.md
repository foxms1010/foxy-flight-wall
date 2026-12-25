# Update over Wi-Fi (upload page)

Built 2026-12-24. The owner has flashed it on the 5" board and installed an update over Wi-Fi.

## Installing an update on a board

1. Build for the board's screen model: `pio run -e s3_5in_tn` (or `s3_5in_ips`). The file is
   `.pio/build/<env>/firmware.bin`.
2. On the board, open Settings > Update. It shows an address and a 4-digit code.
3. On a phone or computer on the same Wi-Fi, open the address, enter the code, choose the file
   and click Upload.
4. The board restarts. Leave it powered for at least 30 seconds, or it goes back to the
   previous version.

The text shifts around the screen while the file is written (the frame buffer is in PSRAM, which
is held up by flash writes). It is cosmetic; don't unplug the board.

**`firmware.bin` contains everything in `secrets.h`** (Wi-Fi passwords, the OpenSky key,
locations and names). Send it privately, never in a release, and take out networks the board's
owner shouldn't have before building.

## How it works

See the "Update over Wi-Fi" row in [CLAUDE.md](../CLAUDE.md). The 2.8" CYD has no room for a
second program and doesn't offer it. The first install of the two-slot layout needs a cable;
saved settings survive it.

## Not checked on hardware

- That a program which crashes in its first 30 seconds is rolled back.
- That a dropped or refused upload leaves the board on the old program.
