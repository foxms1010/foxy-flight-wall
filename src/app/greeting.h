// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file greeting.h
 * @brief The Christmas greeting shown while the board starts: a tree with blinking lights,
 *        falling snow and a plane with a red nose flying round the tree.
 *
 * Everything that moves is placed from the time since the greeting appeared, so tests can ask
 * for any moment.
 */
#pragma once

#include <lvgl.h>

#include <cstddef>  // size_t
#include <cstdint>  // uint32_t

#include "app/strings.h"

namespace greeting_cfg {

constexpr uint32_t kMinShowMs = 20000;    ///< Shown at least this long, to be read.
constexpr uint32_t kMaxShowMs = 180000;   ///< Given up on after this, even with no answer yet.
constexpr uint32_t kFrameMs = 40;         ///< Time between animation steps: 25 a second.
constexpr uint32_t kBlinkMs = 600;        ///< Time each set of lights stays lit.
constexpr uint32_t kOrbitMs = 10000;      ///< Time for one lap of the tree by the plane.
constexpr size_t kFlakes = 12;            ///< Few enough that LVGL redraws only small areas.
constexpr size_t kLights = 9;             ///< Lights on the tree.

}  // namespace greeting_cfg

/**
 * The wording a board may supply for itself, so people's names stay out of the repository.
 * The pointers must stay valid while the greeting is shown. The script font covers plain ASCII.
 */
struct GreetingText {
    const char* title;  ///< The message across the top.
    const char* from;   ///< The sign-off along the bottom; may hold a line break.
};

/** Wording with no names in it. */
constexpr GreetingText kDefaultGreetingText{strings::kGreetingTitle, strings::kGreetingFrom};

/** Where the plane is on its lap of the tree. */
struct OrbitPoint {
    int32_t x, y;       ///< Centre of the plane.
    float heading_rad;  ///< Way it is flying: 0 is right, growing clockwise on screen.
    float scale;        ///< Size: above 1 when near, below 1 when far.
    bool in_front;      ///< Whether it is on the near side of the tree.
};

/** Widgets of the greeting screen. */
struct GreetingHandles {
    lv_obj_t* screen;                        ///< The whole screen; not loaded by greeting_create().
    lv_obj_t* tree;                          ///< Trunk, branches and star.
    lv_obj_t* plane;                         ///< Plane and nose together.
    lv_obj_t* body;                          ///< The plane's outline.
    lv_obj_t* nose;                          ///< Its red nose.
    lv_obj_t* flakes[greeting_cfg::kFlakes];  ///< Snowflakes.
    lv_obj_t* lights[greeting_cfg::kLights];  ///< Tree lights.
};

/**
 * @brief Builds the greeting as a screen of its own, sized to the display.
 *
 * @param text  What it says.
 * @return Its widgets. Load .screen to show it; delete .screen when finished.
 */
GreetingHandles greeting_create(const GreetingText& text = kDefaultGreetingText);

/**
 * @brief Places the snow, lights and plane for a moment in time.
 *
 * @param greeting    From greeting_create().
 * @param elapsed_ms  Time since the greeting appeared.
 */
void greeting_animate(const GreetingHandles& greeting, uint32_t elapsed_ms);

/**
 * @brief The plane's lap: a long tilted oval round the tree, near side first.
 *
 * @param elapsed_ms  Time since the greeting appeared.
 * @param width       Display width.
 * @param height      Display height.
 * @return Where the plane is then.
 */
OrbitPoint greeting_orbit(uint32_t elapsed_ms, int32_t width, int32_t height);

/**
 * @brief Whether it is time to move on to the flights.
 *
 * @param elapsed_ms  Time since the greeting appeared.
 * @param answered    Whether the flight source has answered, well or badly.
 * @return True after the minimum time once there is an answer, or at the maximum time.
 */
bool greeting_done(uint32_t elapsed_ms, bool answered);
