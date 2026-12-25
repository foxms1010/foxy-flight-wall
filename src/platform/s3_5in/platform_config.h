// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file platform_config.h
 * @brief Hardware constants for the Freenove ESP32-S3 5.0" 800x480 board (FNK0115N/Q).
 *
 * Only src/platform/s3_5in/ includes this. Pins and timing are the values in Freenove's
 * FNK0115 example sketches (github.com/Freenove/Freenove_ESP32_S3_Display_FNK0115).
 * FLIGHTWALL_PANEL_TN (set by the s3_5in_tn environment) selects the TN model, FNK0115N;
 * otherwise this is the IPS model, FNK0115Q.
 */
#pragma once

#include <cstdint>  // int8_t, int16_t, int32_t, uint8_t, uint32_t

#ifndef FLIGHTWALL_PANEL_TN
#define FLIGHTWALL_PANEL_TN 0  // the IPS model unless the build says otherwise
#endif

namespace platform_cfg {

// ---------------------------------------------------------------------------------------------
// Screen
// ---------------------------------------------------------------------------------------------

constexpr int32_t kDisplayWidth = 800;   ///< Width in pixels. The panel is landscape already.
constexpr int32_t kDisplayHeight = 480;  ///< Height in pixels.

/** LovyanGFX rotation. 0 is the panel's own landscape; 2 turns it upside down. */
constexpr uint8_t kRotation = 0;

/** Display lines in LVGL's partial draw buffer, kept in fast internal RAM. */
constexpr int32_t kDrawBufLines = 40;

// ---------------------------------------------------------------------------------------------
// RGB panel: 16 data lines plus sync, streamed from a frame buffer in PSRAM
// ---------------------------------------------------------------------------------------------

/** Data pins, lowest bit first: B0-B4, G0-G5, R0-R4. */
constexpr int8_t kPinData[16] = {8, 3, 46, 9, 1, 5, 6, 7, 15, 16, 4, 45, 48, 47, 21, 14};
constexpr int8_t kPinDe = 40;     ///< Data enable.
constexpr int8_t kPinVsync = 41;  ///< Vertical sync.
constexpr int8_t kPinHsync = 39;  ///< Horizontal sync.
constexpr int8_t kPinPclk = 42;   ///< Pixel clock.

#if FLIGHTWALL_PANEL_TN
constexpr uint32_t kPclkHz = 9000000;     ///< Pixel clock speed.
constexpr int8_t kHsyncFrontPorch = 8;    ///< Pixel clocks after a line, before its sync pulse.
constexpr int8_t kHsyncPulseWidth = 4;    ///< Length of the horizontal sync pulse.
constexpr int8_t kHsyncBackPorch = 43;    ///< Pixel clocks after the sync pulse, before the line.
constexpr int8_t kVsyncFrontPorch = 8;    ///< Lines after a frame, before its sync pulse.
constexpr int8_t kVsyncPulseWidth = 4;    ///< Length of the vertical sync pulse, in lines.
constexpr int8_t kVsyncBackPorch = 12;    ///< Lines after the sync pulse, before the frame.
#else
constexpr uint32_t kPclkHz = 13000000;    ///< Pixel clock speed.
constexpr int8_t kHsyncFrontPorch = 4;    ///< Pixel clocks after a line, before its sync pulse.
constexpr int8_t kHsyncPulseWidth = 4;    ///< Length of the horizontal sync pulse.
constexpr int8_t kHsyncBackPorch = 8;     ///< Pixel clocks after the sync pulse, before the line.
constexpr int8_t kVsyncFrontPorch = 4;    ///< Lines after a frame, before its sync pulse.
constexpr int8_t kVsyncPulseWidth = 4;    ///< Length of the vertical sync pulse, in lines.
constexpr int8_t kVsyncBackPorch = 8;     ///< Lines after the sync pulse, before the frame.
#endif

// ---------------------------------------------------------------------------------------------
// Backlight
// ---------------------------------------------------------------------------------------------

constexpr int16_t kPinBacklight = 2;          ///< Backlight, driven with PWM (high = on).
constexpr uint32_t kBacklightPwmHz = 44100;   ///< PWM frequency, high enough not to flicker.
constexpr uint8_t kBacklightPwmChannel = 7;   ///< ESP32 LEDC channel used.
constexpr uint8_t kBacklightBrightness = 255; ///< Brightness at startup, 0 (off) to 255.

// ---------------------------------------------------------------------------------------------
// Touch
// ---------------------------------------------------------------------------------------------

#if FLIGHTWALL_PANEL_TN
// XPT2046 (resistive) on SPI, the same bus as the microSD slot (which we don't use).
constexpr int16_t kPinTouchSclk = 12;    ///< Touch SPI clock.
constexpr int16_t kPinTouchMosi = 11;    ///< Touch SPI data out.
constexpr int16_t kPinTouchMiso = 13;    ///< Touch SPI data in.
constexpr int16_t kPinTouchCs = 38;      ///< Touch chip select.
constexpr uint32_t kTouchHz = 1000000;   ///< SPI clock; the XPT2046 is slow.
// Raw readings at the screen edges, only used until calibration has run.
constexpr int16_t kTouchRawXMin = 3800;  ///< Raw x at the left edge (this axis runs backwards).
constexpr int16_t kTouchRawXMax = 170;   ///< Raw x at the right edge.
constexpr int16_t kTouchRawYMin = 250;   ///< Raw y at the top edge.
constexpr int16_t kTouchRawYMax = 3800;  ///< Raw y at the bottom edge.
#else
// GT911 (capacitive) on I2C. Its interrupt pin (GPIO 18) is shared with the speaker amplifier,
// so it is not used: the chip is polled instead.
constexpr int16_t kPinTouchSda = 19;     ///< I2C data.
constexpr int16_t kPinTouchScl = 20;     ///< I2C clock.
constexpr int16_t kPinTouchReset = 38;   ///< Touch chip reset.
constexpr uint8_t kTouchI2cPort = 0;     ///< ESP32 I2C peripheral.
constexpr uint8_t kTouchI2cAddr = 0x5D;  ///< First address tried; the driver also tries 0x14.
constexpr uint32_t kTouchHz = 400000;    ///< I2C clock.
/** Turns the touch coordinates relative to the picture. Use 2 if taps land point-mirrored. */
constexpr uint8_t kTouchOffsetRotation = 0;
#endif

}  // namespace platform_cfg
