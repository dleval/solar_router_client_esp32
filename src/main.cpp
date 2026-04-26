// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_system.h"

#include "sr_log.h"
#include "config.h"
#include "config_manager.h"
#include "network.h"
#include "communication.h"
#include "telemetry_client.h"
#include "power.h"
#include "temperature.h"
#include "triac_control.h"
#include "app_tasks.h"
#include "supervision.h"

static const char *TAG = "main";

// ─── Task stack sizes (bytes) ────────────────────────────────────────────────
#define STACK_SUPERVISION   4096
#define STACK_NETWORK       8192
#define STACK_COMM_RX       8192
#define STACK_TRIAC         4096
#define STACK_TEMPERATURE   4096

// ─── Task priorities (higher = more urgent) ──────────────────────────────────
#define PRIO_TRIAC          6
#define PRIO_SUPERVISION    5
#define PRIO_NETWORK        4
#define PRIO_COMM_RX        4
#define PRIO_TEMPERATURE    2

// =============================================================================
//  Arduino program entry point
// =============================================================================

void setup()
{
    SR_LOGI(TAG, "=== ESP32 Power Meter Client ===");

    // ── Configuration ────────────────────────────────────────────────────────
    ConfigManager::instance().init();

    // ── Hardware modules ───────────────────────────────────────────────
    TriacControlImpl::instance().init();
    Power::instance().init();
    TelemetryClient::instance().init();

#if NUM_TEMP_SENSORS > 0
    Temperature::instance().init();
#endif

    // ── Network ──────────────────────────────────────────────────────────────
    if (!Network::instance().init()) {
        SR_LOGE(TAG, "Network init failed — halting");
        return;
    }

    SR_LOGI(TAG, "Waiting for Wi-Fi (up to 30 s)…");
    if (!Network::instance().waitConnected(30000)) {
        SR_LOGE(TAG, "Wi-Fi not connected after 30 s — rebooting");
        esp_restart();
    }

    if (!Communication::instance().init()) {
        SR_LOGE(TAG, "Communication init failed — halting");
        return;
    }

    // ── Task creation ─────────────────────────────────────────────────────────
#if CONFIG_FREERTOS_UNICORE
    const BaseType_t triac_core = 0;
#else
    const BaseType_t triac_core = 1;
#endif

    xTaskCreatePinnedToCore(Supervision::task, "supervision",
                            STACK_SUPERVISION, NULL, PRIO_SUPERVISION,
                            NULL, tskNO_AFFINITY);

    xTaskCreatePinnedToCore(network_task, "network",
                            STACK_NETWORK, NULL, PRIO_NETWORK,
                            NULL, 0);

    xTaskCreate(Communication::rxTask, "comm_rx",
                STACK_COMM_RX, NULL, PRIO_COMM_RX, NULL);

    xTaskCreatePinnedToCore(power_alloc_task, "power_alloc",
                            STACK_TRIAC, NULL, PRIO_TRIAC,
                            NULL, triac_core);

#if NUM_TEMP_SENSORS > 0
    xTaskCreate(Temperature::task, "temperature",
                STACK_TEMPERATURE, NULL, PRIO_TEMPERATURE, NULL);
#endif

    SR_LOGI(TAG, "All tasks started");
}

// loop() is not used since we have FreeRTOS tasks for everything, 
// but it must be defined to satisfy the Arduino framework.
void loop()
{
    vTaskDelay(pdMS_TO_TICKS(1000)); // Sleep to reduce CPU usage (tasks do the work)
}

