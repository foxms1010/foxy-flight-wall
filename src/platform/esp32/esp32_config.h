// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file esp32_config.h
 * @brief Constants every ESP32 board shares: serial speed, networking, the fetch task and the
 *        names settings are saved under. Screen, pins and touch are in each board's
 *        platform_config.h.
 */
#pragma once

#include <cstdint>  // int8_t, int64_t, uint8_t, uint16_t, uint32_t

namespace platform_cfg {

// ---------------------------------------------------------------------------------------------
// Serial (over the board's USB connector)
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

// ---------------------------------------------------------------------------------------------
// Touch calibration (resistive panels only)
// ---------------------------------------------------------------------------------------------

constexpr const char* kNvsTouchKey = "touch";        ///< Name of the saved touch calibration.

/** How often to read the touch panel while waiting on it at startup, in ms. */
constexpr uint32_t kTouchPollMs = 25;

/** Holding the screen this long while the board starts runs touch calibration again. */
constexpr uint32_t kRecalibrateHoldMs = 1500;

/** Size of the calibration arrows, in pixels. */
constexpr uint8_t kCalibrationMarkSize = 20;

// Update over Wi-Fi.
constexpr uint16_t kUpdatePort = 80;              ///< Plain web server, local network only.
constexpr uint32_t kUpdateTaskStack = 8192;       ///< Bytes for the server task.
constexpr uint32_t kUpdateServeMs = 2;            ///< Pause between looks for a request.
constexpr uint32_t kUpdateIdleMs = 200;           ///< Pause while the Update page is closed.
constexpr uint32_t kRestartDelayMs = 1500;        ///< Before restarting into a new program.
constexpr uint32_t kHealthyAfterMs = 30000;       ///< A new program running this long is kept.

}  // namespace platform_cfg
