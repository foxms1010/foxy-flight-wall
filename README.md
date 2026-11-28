# Foxy Flight Wall

A pocket-sized, touchscreen take on a "flight wall": a small ESP32 display that shows live
information about aircraft flying overhead — callsign, airline, route, aircraft type,
altitude and distance.

> **Status:** early development. Nothing here works yet; the README describes where the
> project is headed.

## Acknowledgements

This project is inspired by and derived from
**[TheFlightWall](https://github.com/AxisNimble/TheFlightWall_OSS)** by
[AxisNimble](https://github.com/AxisNimble), an open-source LED wall that shows live flight
information for planes in your area. TheFlightWall is licensed under the
[Apache License 2.0](https://github.com/AxisNimble/TheFlightWall_OSS/blob/main/LICENSE).

Foxy Flight Wall keeps TheFlightWall's overall approach — fetch nearby aircraft from
OpenSky Network, enrich them with FlightAware AeroAPI, and render a flight card — but
replaces the 20-panel WS2812B LED matrix with a small touchscreen and an LVGL-based UI.
Any code adapted from TheFlightWall is marked as such in the source files, as the Apache
License requires. See [NOTICE](NOTICE) for details.

Thanks to AxisNimble for publishing the original project.

## Hardware

- **Current target:** ESP32-2432S028R ("Cheap Yellow Display") — ESP32-WROOM-32,
  2.8" 320×240 ILI9341 display, XPT2046 resistive touch.
- **Possible later target:** a larger ESP32-S3 board with PSRAM and capacitive touch. The
  code keeps hardware-specific pieces in a separate platform layer to make that swap easy.

## Software stack

- C++ on the Arduino framework, built with [PlatformIO](https://platformio.org/)
- [LVGL](https://lvgl.io/) for the user interface
- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) for display and touch drivers
- [ArduinoJson](https://arduinojson.org/) for parsing API responses
- A desktop (SDL2) build of the UI for developing without hardware

## Data sources

- [OpenSky Network](https://opensky-network.org/) — live aircraft positions
- [FlightAware AeroAPI](https://www.flightaware.com/commercial/aeroapi/) — routes and
  aircraft details (a paid API; usage is billed per query)

You need your own credentials for both. They go in a local `secrets.h` file that is never
committed (see `.gitignore`).

## License

Licensed under the [Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attribution.
