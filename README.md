# Foxy Flight Wall

A pocket-sized, touchscreen take on a "flight wall": a small ESP32 display that shows live
information about aircraft flying overhead — callsign, airline, route, aircraft type,
altitude and distance.

> **Status:** working on the 5" 800×480 resistive-touch board (FNK0115N) and the 2.8" board.
> The IPS model of the 5" board builds but has not been tried on hardware.

## What it does

- Shows the aircraft in the air near you, closest first: route, airline, aircraft type,
  altitude, speed, heading and distance. Tap for the next one.
- Settings on the touchscreen: Wi-Fi networks (picked from a scan or typed), locations, search
  radius, units, card time and brightness.
- Turns the screen off with a button, or between two times you set.
- On the 5" boards, installs new firmware over Wi-Fi from a web browser.
- At Christmas: a greeting at start-up, and Santa's sleigh among the flights on 24 and 25
  December.

## Acknowledgements

This project is inspired by and derived from
**[TheFlightWall](https://github.com/AxisNimble/TheFlightWall_OSS)** by
[AxisNimble](https://github.com/AxisNimble), an open-source LED wall that shows live flight
information for planes in your area. TheFlightWall is licensed under the
[Apache License 2.0](https://github.com/AxisNimble/TheFlightWall_OSS/blob/main/LICENSE).

Foxy Flight Wall keeps TheFlightWall's overall approach — fetch nearby aircraft from
OpenSky Network, look up more about them, and render a flight card — but replaces the
20-panel WS2812B LED matrix with a small touchscreen and an LVGL-based UI.
Any code adapted from TheFlightWall is marked as such in the source files, as the Apache
License requires. See [NOTICE](NOTICE) for details.

Thanks to AxisNimble for publishing the original project.

## Hardware

- **ESP32-2432S028R** ("Cheap Yellow Display") — ESP32-WROOM-32, 2.8" 320×240 ILI9341,
  XPT2046 resistive touch. Build environment `cyd`.
- **Freenove ESP32-S3 5" 800×480** — FNK0115Q (IPS, capacitive touch; environment
  `s3_5in_ips`) or FNK0115N (TN, resistive touch; `s3_5in_tn`).

## Software stack

- C++ on the Arduino framework, built with [PlatformIO](https://platformio.org/)
- [LVGL](https://lvgl.io/) for the user interface
- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) for display and touch drivers
- [ArduinoJson](https://arduinojson.org/) for parsing API responses
- A desktop (SDL2) build of the UI for developing without hardware

## Data sources

- [OpenSky Network](https://opensky-network.org/) — live aircraft positions (needs your own
  free OAuth client)
- [VRS standing data](https://github.com/vradarserver/standing-data) — routes
- [adsbdb](https://www.adsbdb.com/) — airline names, aircraft type and registered owner

Your OpenSky client, Wi-Fi and location go in a local `secrets.h` file that is never committed.
See [docs/DEV_SETUP.md](docs/DEV_SETUP.md), which also covers updating a 5" board over Wi-Fi.

## License

Licensed under the [Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attribution.
