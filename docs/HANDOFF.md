# Handoff: card redesign, settings screens and the bigger display

Written 2026-12-13. Read [CLAUDE.md](../CLAUDE.md) first for layout, commands and rules. This
file holds what was agreed and not yet built.

## Where things stand

- Working on the 2.8" CYD: live OpenSky flights, adsbdb airline / route / aircraft type /
  registered owner, "Unknown route" when a route is missing or can't fit the aircraft's
  position, taps to skip.
- 167 tests pass; `native`, `test` and `cyd` build. CYD static RAM is about 114 KB of roughly
  125 KB.
- **Not yet checked on the board:** the newest card changes. Ask the owner how they look.
- Nothing below is built. The owner approved building all of it.

## Build in this order

The owner flashes the board and checks after each stage. Test-first, as CLAUDE.md says.

1. **Flight card** for both screen sizes (320x240 and 800x480), sample routes and aircraft in
   the demo data, and an 800x480 simulator window.
2. **Settings screens** with saved Wi-Fi and location lists.
3. **On-screen typing** to add and edit networks and locations.
4. **Platform folder for the new board.**

## Flight card design ("Night sky")

Dark navy background, lighter navy rounded tiles, light blue accents.

| Area | Content |
|---|---|
| Header, left | Callsign (large); under it the airline, or `Private: <owner>` on up to two lines |
| Header, right | Badge: distance, and `km NW` under it (direction **from the viewer** to the aircraft) |
| Route tile | Origin code, plane icon, destination code; or `Unknown route` |
| Three tiles | `ALTITUDE`, `SPEED`, `HEADING` (arrow plus compass point the aircraft is **flying**) |
| Next row | Aircraft type on the left, `n / total` on the right |
| Bottom row | Gear button **lower left**; pin icon and location name **centre**, always orange; `Tap for next` **lower right** |

- Tapping the gear opens settings. Tapping elsewhere skips to the next flight.
- With no flights: "No flights overhead", the bottom row without "Tap for next".
- Keep the logic simple: the location name is always shown, always in the same orange.
- LVGL has no plane symbol, and rotated labels cost memory: draw the plane and arrows with
  lines.
- Take fonts and spacing from the screen size; don't hard-code for 320x240.

## Settings screens

- **Menu** (from the gear): Wi-Fi, Location, Display. Back arrow top left on every screen.
- **Wi-Fi:** `Auto`, then saved networks (pencil to edit), then `+ Add a network`.
- **Location:** `Match Wi-Fi` (default: each network has a usual location), then saved
  locations (pencil to edit), then `+ Add a location`. A picked location stays until changed,
  including after a restart. Wi-Fi and location are chosen separately.
- **Display:** search radius, seconds per card, brightness (+ and - buttons), km / mi.
- **Add a network:** pick from a scan list (2.4 GHz), then type the password on the LVGL
  keyboard, with a show/hide button. The same keyboard names a location.
- **Add a location:** latitude and longitude on a number pad.
- Create each screen when it is opened and delete it on leaving, to save memory. Measure on
  the CYD: if the keyboard doesn't fit, the small board keeps the lists only.
- The stylus is fine on resistive touch; add a one-time touch calibration.
- Saved values live in the board's flash (unencrypted by default). Preload from `secrets.h`
  so nothing has to be retyped. Never put real values in the repo or the demo data; the demo
  location is Atlanta airport.

## New board (due 2026-12-15)

Freenove ESP32-S3 "CYD", 5.0", 800x480
([listing](https://www.amazon.com/dp/B0H93Z5DW2)). The listing title says resistive TN touch.
A community project ([CYD-MacSE](https://github.com/tomtombombadil/CYD-MacSE)) describes a
Freenove 5" with capacitive GT911 touch (FNK0115Q, 16 MB flash, 8 MB PSRAM). **Confirm the
model and touch type from the board's label before writing drivers.** Vendor code:
[Freenove_ESP32_S3_Display](https://github.com/Freenove/Freenove_ESP32_S3_Display).

## Open items

- Search radius: 30 km feels too far; 10 km is the proposed default, adjustable in settings.
- Distance and direction are up to 30 s old. Estimating position from speed and heading was
  proposed, not decided.
- Routes: adsbdb is often out of date (flight numbers are reused). The owner may try
  FlightAware AeroAPI with their own key: about $5 of free use a month, personal use only;
  card requirement and spending cap unconfirmed. If added: daily cap saved in flash, and call
  it only when adsbdb's route is missing or rejected.
- hexdb.io had better aircraft type coverage (49 of 50 against 41) but stale routes, needs
  Google's GTS Root R4 certificate, and is free for personal use only. Not adopted.
- Test fixtures include two real adsbdb route responses; adsbdb's README restricts
  republishing its route data. Consider replacing them with made-up data.
- README.md is out of date (says nothing works and names FlightAware as the source).
