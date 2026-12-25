// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/** @file update_gate.cpp @brief See update_gate.h. */
#include "app/update_gate.h"

#include <cstdio>   // snprintf
#include <cstring>  // strcmp

/** See update_gate.h. */
void UpdateGate::open(uint32_t random) {
    snprintf(code_, sizeof(code_), "%04u", static_cast<unsigned>(random % 10000));
    wrong_ = 0;
}

/** See update_gate.h. */
void UpdateGate::close() { code_[0] = '\0'; }

/** See update_gate.h. */
bool UpdateGate::allow(const char* given) {
    if (code_[0] == '\0' || locked()) {
        return false;
    }
    if (strcmp(given, code_) == 0) {
        return true;
    }
    ++wrong_;
    return false;
}
