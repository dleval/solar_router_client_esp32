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

// Maximum disconnection duration before reboot (network_task)
#define NETWORK_DISCONNECT_REBOOT_MS  60000

// ─── Forward declarations ────────────────────────────────────────────────────
static void supervision_task(void *pvParameters);
static void network_task(void *pvParameters);
static void triac_task(void *pvParameters);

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

    xTaskCreatePinnedToCore(supervision_task, "supervision",
                            STACK_SUPERVISION, NULL, PRIO_SUPERVISION,
                            NULL, tskNO_AFFINITY);

    xTaskCreatePinnedToCore(network_task, "network",
                            STACK_NETWORK, NULL, PRIO_NETWORK,
                            NULL, 0);

    xTaskCreate(Communication::rxTask, "comm_rx",
                STACK_COMM_RX, NULL, PRIO_COMM_RX, NULL);

    xTaskCreatePinnedToCore(triac_task, "triac",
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

// =============================================================================
//  supervision_task — Safety watchdog
// =============================================================================

static void supervision_task(void *pvParameters)
{
    bool s_error_active = false;

    vTaskDelay(pdMS_TO_TICKS(5000));

    while (true) {
        bool fault = false;

        if (TriacControlImpl::instance().zcAlarmStatus()) {
            SR_LOGW(TAG, "[safety] Zero-crossing alarm active");
            fault = true;
        }

        float max_temp = Temperature::instance().maxCelsius();
        if (max_temp > (float)TRIAC_MAX_TEMP_C) {
            SR_LOGW(TAG, "[safety] Over-temperature: %.1f °C (limit %d °C)",
                     max_temp, TRIAC_MAX_TEMP_C);
            fault = true;
        }

        int64_t last_ms = TelemetryClient::instance().lastAllocMs();
        if (last_ms > 0) {
            int64_t now_ms  = esp_timer_get_time() / 1000LL;
            int64_t elapsed = now_ms - last_ms;
            if (elapsed > (int64_t)ALLOCATION_TIMEOUT_MS) {
                SR_LOGW(TAG, "[safety] Server timeout (%lld ms since last allocation)", elapsed);
                fault = true;
            }
        }

        if (fault && !s_error_active) {
            s_error_active = true;
            Power::instance().reset();
            TelemetryClient::instance().setData(0, Power::instance().getEnergyWh(), ClientState::Error);
            SR_LOGE(TAG, "[safety] Fault latched — load reset to 0 W");
        } else if (!fault && s_error_active) {
            s_error_active = false;
            SR_LOGI(TAG, "[safety] All faults cleared");
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// =============================================================================
//  network_task — Periodic register + telemetry sender
// =============================================================================

static void network_task(void *pvParameters)
{
    int64_t last_register_ms   = 0;
    int64_t last_telemetry_ms  = 0;
    int64_t disconnected_since = 0;

    while (true) {
        if (!Network::instance().isConnected()) {
            int64_t now_ms = esp_timer_get_time() / 1000LL;

            if (disconnected_since == 0) {
                disconnected_since = now_ms;
                SR_LOGW(TAG, "Wi-Fi disconnected, watchdog started");
            } else if ((now_ms - disconnected_since) >= (int64_t)NETWORK_DISCONNECT_REBOOT_MS) {
                SR_LOGE(TAG, "Wi-Fi lost for %lld ms — rebooting",
                         now_ms - disconnected_since);
                esp_restart();
            }

            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        if (disconnected_since != 0) {
            SR_LOGI(TAG, "Wi-Fi reconnected");
            disconnected_since = 0;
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
//  triac_task — Allocation consumer
// =============================================================================

static void triac_task(void *pvParameters)
{
    SR_LOGI(TAG, "Triac task started");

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
