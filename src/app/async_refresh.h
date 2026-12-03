// Copyright 2026 foxms1010
// SPDX-License-Identifier: Apache-2.0

/**
 * @file async_refresh.h
 * @brief The handoff between the UI thread and a background fetch, as a tiny state machine.
 *
 * A FlightSource that fetches in the background needs both threads to agree on whose turn it is
 * and when a result may be read. Keeping those rules here, apart from any operating-system
 * code, means they can be tested on the desktop; the device only adds the thread itself.
 *
 * Cycle: idle -> try_start() -> busy -> finish() -> ready -> take() -> idle.
 *
 * Data (the list of flights) is not passed through this class. The worker writes it into its
 * own buffer before calling finish(), and the UI thread reads that buffer only after take()
 * reports kUpdated and before the next try_start(). The atomics order those accesses.
 */
#pragma once

#include <atomic>

#include "app/flight_source.h"  // FetchStatus

/** Coordinates one refresh at a time between a UI thread and a worker thread. */
class AsyncRefresh {
public:
    /**
     * @brief UI thread: claims the worker for a new refresh, if it is free.
     *
     * @return True if the caller should now wake the worker. False if a refresh is already
     *         running, or its result hasn't been taken yet; the request is dropped, not queued.
     */
    bool try_start();

    /**
     * @brief Worker thread: reports that the refresh it was started for is over.
     *
     * Ignored if no refresh is running.
     *
     * @param status  kUpdated (the worker's buffer holds the new list) or kFailed.
     */
    void finish(FetchStatus status);

    /**
     * @brief UI thread: collects the finished refresh's status, once.
     *
     * @return kUpdated or kFailed for a finished refresh, then kNothingNew until the next one
     *         finishes. kNothingNew too while a refresh is still running. Never blocks.
     */
    FetchStatus take();

private:
    /** Which side's turn it is. */
    enum State : int { kIdle, kBusy, kReady };

    std::atomic<int> state_{kIdle};                ///< Current state; changes only as documented above.
    FetchStatus result_ = FetchStatus::kNothingNew;  ///< Status set by finish(), valid while kReady.
};

/**
 * @brief Claims the worker if it's idle (idle -> busy), atomically.
 *
 * compare_exchange_strong changes the state only if it still holds the expected value, so two
 * racing callers can't both win.
 */
inline bool AsyncRefresh::try_start() {
    int expected = kIdle;
    return state_.compare_exchange_strong(expected, kBusy, std::memory_order_acq_rel);
}

/**
 * @brief Publishes the worker's result (busy -> ready).
 *
 * The status is written before the state flips, and the flip uses release ordering, so a
 * thread that sees "ready" also sees the status and everything the worker wrote before it.
 */
inline void AsyncRefresh::finish(FetchStatus status) {
    if (state_.load(std::memory_order_relaxed) != kBusy) {
        return;  // nothing was started, so there's nothing to finish
    }
    result_ = status;
    state_.store(kReady, std::memory_order_release);
}

/**
 * @brief Collects the result (ready -> idle).
 *
 * The acquire load pairs with finish()'s release store, making the worker's writes visible
 * here before this returns.
 */
inline FetchStatus AsyncRefresh::take() {
    if (state_.load(std::memory_order_acquire) != kReady) {
        return FetchStatus::kNothingNew;
    }
    const FetchStatus status = result_;
    state_.store(kIdle, std::memory_order_release);  // free the worker for the next refresh
    return status;
}
