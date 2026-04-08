// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

#include "esp_event.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include <cstdint>

class Network {
public:
    static Network& instance();

    bool   init();
    bool   isConnected() const;
    bool   waitConnected(uint32_t timeoutMs);
    void   deinit();
    int8_t getRssi();

private:
    Network() = default;
    static void eventHandler(void* arg, esp_event_base_t base,
                              int32_t id, void* data);

    EventGroupHandle_t _eventGroup = nullptr;
    static constexpr EventBits_t CONNECTED_BIT = BIT0;
};
