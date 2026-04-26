// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

#include <cstdint>

enum class ConnectivityStatus {
    Ok,
    AllocationTimeout,
    NetworkTimeout,
};

class Supervision {
public:
    static Supervision& instance();
    static void task(void* pvParameters);

private:
    Supervision() = default;

    bool              checkTriacSafety();
    ConnectivityStatus checkTimeouts();

    int64_t _disconnectedSince = 0;
};
