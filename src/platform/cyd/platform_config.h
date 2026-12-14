// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file platform_config.h
 * @brief Hardware constants for the CYD (ESP32-2432S028R): screen size, pins and bus speeds.
 *
 * Only src/platform/cyd/ includes this. Values follow the hardware notes in CLAUDE.md. The
 * display and the touch controller are on two separate SPI buses, so each has its own set
 * of pins. Pin numbers are ESP32 GPIO numbers; -1 means "not connected".
 */
#pragma once

#include <cstdint>  // int16_t, int32_t, uint8_t, uint32_t

namespace platform_cfg {

// ---------------------------------------------------------------------------------------------
// Screen, as the app sees it
// ---------------------------------------------------------------------------------------------

/** Width of the screen in landscape, in pixels. LVGL and the app use this size. */
constexpr int32_t kDisplayWidth = 320;

/** Height of the screen in landscape, in pixels. */
constexpr int32_t kDisplayHeight = 240;

/**
 * LovyanGFX rotation that turns the panel to landscape. 0 = portrait, 1 = landscape,
 * 2 = portrait upside down, 3 = landscape upside down. Change to 3 if the image is upside down.
 */
constexpr uint8_t kRotation = 1;

/** Display lines in LVGL's partial draw buffer. Small, because the board has no PSRAM. */
constexpr int32_t kDrawBufLines = 20;

// ---------------------------------------------------------------------------------------------
// Display panel: ILI9341 on SPI (the ESP32's HSPI peripheral)
// ---------------------------------------------------------------------------------------------

/** The panel's own width before rotation. It is a portrait panel, so it's the short side. */
constexpr int16_t kPanelNativeWidth = 240;

/** The panel's own height before rotation. */
constexpr int16_t kPanelNativeHeight = 320;

/**
 * Whether the panel needs its colors inverted. False for ILI9341. Set true if white shows as
 * black: some batches ship with an ST7789 panel, which needs inversion.
 */
constexpr bool kPanelInvert = false;

constexpr int16_t kPinSCLK = 14;  ///< SPI clock.
constexpr int16_t kPinMOSI = 13;  ///< SPI data out aka SDO (ESP32 → panel).
constexpr int16_t kPinMISO = 12;  ///< SPI data in aka SDI (panel → ESP32), used for reading back pixels.
constexpr int16_t kPinCS = 15;    ///< Chip select: low while talking to the panel.
constexpr int16_t kPinDC = 2;     ///< Data/command: tells the panel whether a byte is a command or pixel data.
constexpr int16_t kPinRESET = -1;   ///< Reset pin. Not wired on the CYD; the panel resets in software.

/** SPI clock for writing pixels, in Hz. 40 MHz is a reliable maximum for the ILI9341. */
constexpr uint32_t kDisplayWriteHz = 40000000;

/** SPI clock for reading from the panel, in Hz. Reads are slower than writes. */
constexpr uint32_t kDisplayReadHz = 16000000;

// ---------------------------------------------------------------------------------------------
// Backlight
// ---------------------------------------------------------------------------------------------

constexpr int16_t kPinBacklight = 21;  ///< Backlight on/off, driven with PWM for brightness.

/** Backlight PWM frequency, in Hz. High enough that it doesn't visibly flicker. */
constexpr uint32_t kBacklightPwmHz = 44100;

/** ESP32 LEDC (PWM) channel used for the backlight. Any free channel from 0 to 7 works. */
constexpr uint8_t kBacklightPwmChannel = 7;

/** Brightness at startup, from 0 (off) to 255 (full). */
constexpr uint8_t kBacklightBrightness = 255;

// ---------------------------------------------------------------------------------------------
// Touch controller: XPT2046 (resistive) on its own SPI bus
// ---------------------------------------------------------------------------------------------

constexpr int16_t kPinTouchSCLK = 25;  ///< Touch SPI clock.
constexpr int16_t kPinTouchMOSI = 32;  ///< Touch SPI data out.
constexpr int16_t kPinTouchMISO = 39;  ///< Touch SPI data in. GPIO 39 is input-only, which is fine for MISO.
constexpr int16_t kPinTouchCS = 33;    ///< Touch chip select.
constexpr int16_t kPinTouchIRQ = 36;   ///< Goes low while the screen is pressed. Input-only pin.

/** Touch SPI clock, in Hz. The XPT2046 is slow; 1 MHz keeps readings stable. */
constexpr uint32_t kTouchHz = 1000000;

/**
 * Raw touch readings at the screen edges, before rotation. The XPT2046 reports roughly
 * 0–4095 across the panel, but the usable range is narrower and varies a little per board.
 * If taps land in the wrong place, adjust these (or swap min and max to flip an axis).
 */
constexpr int16_t kTouchRawXMin = 300;
constexpr int16_t kTouchRawXMax = 3900;  ///< See kTouchRawXMin.
constexpr int16_t kTouchRawYMin = 200;   ///< See kTouchRawXMin.
constexpr int16_t kTouchRawYMax = 3700;  ///< See kTouchRawXMin.

// ---------------------------------------------------------------------------------------------
// Serial (USB via the CH340)
// ---------------------------------------------------------------------------------------------

/** Serial monitor speed, in baud. Must match monitor_speed in platformio.ini. */
constexpr uint32_t kSerialBaud = 115200;

// ---------------------------------------------------------------------------------------------
// Network: Wi-Fi, clock sync, HTTPS and the background fetch task
// ---------------------------------------------------------------------------------------------

/** How long to wait for Wi-Fi to connect before giving up on this attempt, in ms. */
constexpr uint32_t kWifiConnectTimeoutMs = 20000;

/** How often to check whether Wi-Fi has connected while waiting, in ms. */
constexpr uint32_t kWifiPollMs = 250;

/**
 * Time server for setting the clock. HTTPS certificates have validity dates, so the ESP32 (which
 * has no battery-backed clock) must know the real time before it can trust any server.
 */
constexpr const char* kNtpServer = "pool.ntp.org";

/** How long to wait for the time server's reply, in ms. */
constexpr uint32_t kNtpSyncTimeoutMs = 15000;

/**
 * Any clock reading earlier than this (Unix seconds; this is 14 Nov 2023) means the clock has
 * not been set yet: the ESP32 starts at 1970.
 */
constexpr int64_t kMinValidEpochS = 1700000000;

/** Connect and response timeout for one HTTPS request, in ms. */
constexpr uint16_t kHttpTimeoutMs = 15000;

/** Name sent as the HTTP User-Agent. Generic on purpose: it identifies the program, not you. */
constexpr const char* kHttpUserAgent = "cyd-flight-wall";

/**
 * Stack for the background fetch task, in bytes. A TLS handshake uses a lot of stack, so this
 * is much bigger than a typical task's.
 */
constexpr uint32_t kFetchTaskStackBytes = 16 * 1024;

/**
 * FreeRTOS priority of the fetch task. 0 is the same as the idle task's priority, on purpose.
 *
 * A TLS handshake keeps the CPU busy for seconds (certificate signatures are checked in
 * software). At any priority above 0 the idle task on that core never gets to run meanwhile,
 * and the ESP32's task watchdog, which needs the idle task to run at least every 5 seconds,
 * reboots the board. At priority 0 the two take turns, so the watchdog is fed. The Wi-Fi
 * and network tasks have higher priorities, so they still win over this one, and the UI runs
 * on the other core.
 */
constexpr uint8_t kFetchTaskPriority = 0;

/**
 * CPU core for the fetch task. The Arduino loop (and so the UI) runs on core 1; the Wi-Fi
 * stack lives on core 0. Putting the fetch task on core 0 keeps it out of the UI's way.
 */
constexpr int8_t kFetchTaskCore = 0;

/** Name of the fetch task, as shown in debuggers. */
constexpr const char* kFetchTaskName = "fetch";

// ---------------------------------------------------------------------------------------------
// Saved settings (NVS)
// ---------------------------------------------------------------------------------------------

constexpr const char* kNvsNamespace = "flightwall";  ///< Group the settings are saved in.
constexpr const char* kNvsKey = "prefs";             ///< Name of the saved choices.
constexpr const char* kNvsBookKey = "book";           ///< Name of the saved networks and locations.
constexpr const char* kNvsTouchKey = "touch";        ///< Name of the saved touch calibration.

/** Holding the screen this long while the board starts runs touch calibration again. */
constexpr uint32_t kRecalibrateHoldMs = 1500;

/** Size of the calibration arrows, in pixels. */
constexpr uint8_t kCalibrationMarkSize = 20;

}  // namespace platform_cfg
