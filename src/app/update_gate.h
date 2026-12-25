// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file update_gate.h
 * @brief Decides whether an upload may proceed: only while open, and only with the code on screen.
 */
#pragma once

#include <cstdint>  // uint32_t

namespace update_cfg {
constexpr int kMaxWrongCodes = 5;  ///< Then nothing is accepted until reopened.
}  // namespace update_cfg

class UpdateGate {
public:
    /**
     * @brief Opens with a new code.
     *
     * @param random  Any random number; the code is taken from it.
     */
    void open(uint32_t random);

    /** @brief Refuses everything until opened again. */
    void close();

    /**
     * @param given  The code typed into the page.
     * @return Whether it is right. A wrong one counts towards the lock.
     */
    bool allow(const char* given);

    /** @return Whether too many wrong codes have been tried. */
    bool locked() const { return wrong_ >= update_cfg::kMaxWrongCodes; }

    /** @return The four digits, or "" when closed. */
    const char* code() const { return code_; }

private:
    char code_[5] = "";
    int wrong_ = 0;
};
