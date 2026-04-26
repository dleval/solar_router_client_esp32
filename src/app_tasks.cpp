// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "app_tasks.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "esp_timer.h"

#include "sr_log.h"
#include "config.h"
#include "network.h"
#include "communication.h"
#include "telemetry_client.h"
#include "power.h"

static const char* TAG = "app_tasks";

// =============================================================================
//  network_task — Periodic register + telemetry sender
// =============================================================================

void network_task(void* pvParameters)
{
    int64_t last_register_ms  = 0;
    int64_t last_telemetry_ms = 0;

    while (true) {
        if (!Network::instance().isConnected()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        int64_t now_ms = esp_timer_get_time() / 1000LL;

        if ((now_ms - last_register_ms) >= (int64_t)REGISTER_INTERVAL_MS) {
            Communication::instance().sendRegister();
            last_register_ms = now_ms;
        }

        if ((now_ms - last_telemetry_ms) >= (int64_t)DATA_SEND_INTERVAL_MS ||
            xSemaphoreTake(Communication::instance().telemetryNow, 0) == pdTRUE) {
            Communication::instance().sendTelemetry();
            last_telemetry_ms = now_ms;
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// =============================================================================
//  power_alloc_task — Allocation consumer
// =============================================================================

void power_alloc_task(void* pvParameters)
{
    SR_LOGI(TAG, "Power alloc task started");

    ServerAlloc alloc;

    while (true) {
        if (xQueueReceive(Communication::instance().allocQueue, &alloc, pdMS_TO_TICKS(500)) != pdTRUE) {
            continue;
        }

        if (alloc.sleepSignal || alloc.allowedPower <= 0) {
            Power::instance().reset();
            TelemetryClient::instance().setData(0, Power::instance().getEnergyWh(), ClientState::Idle);
            SR_LOGI(TAG, "Load → idle (sleep=%s, allowed=%d W)",
                     alloc.sleepSignal ? "true" : "false", alloc.allowedPower);
        } else {
            Power::instance().setW(alloc.allowedPower);
            TelemetryClient::instance().setData(alloc.allowedPower, Power::instance().getEnergyWh(), ClientState::Charging);
            SR_LOGI(TAG, "Load → %d W", alloc.allowedPower);
        }

        xSemaphoreGive(Communication::instance().telemetryNow);
    }
}
