// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "supervision.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_system.h"

#include "sr_log.h"
#include "config.h"
#include "network.h"
#include "triac_control.h"
#include "temperature.h"
#include "telemetry_client.h"
#include "power.h"

static const char* TAG = "supervision";

// ── Singleton ─────────────────────────────────────────────────────────────────

Supervision& Supervision::instance()
{
    static Supervision s_instance;
    return s_instance;
}

// ── Private: triac safety checks (zero-crossing + over-temperature) ───────────

bool Supervision::checkTriacSafety()
{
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

    return fault;
}

// ── Private: allocation + network timeout watchdog ────────────────────────────
//  Returns: Ok              — no timeout detected
//           AllocationTimeout — server silent for too long
//           NetworkTimeout    — Wi-Fi lost for too long → reboot required

ConnectivityStatus Supervision::checkTimeouts()
{
    int64_t now_ms = esp_timer_get_time() / 1000LL;

    // ── Network watchdog ──────────────────────────────────────────────────────
    if (!Network::instance().isConnected()) {
        if (_disconnectedSince == 0) {
            _disconnectedSince = now_ms;
            SR_LOGW(TAG, "[safety] Wi-Fi disconnected, watchdog started");
        } else if ((now_ms - _disconnectedSince) >= (int64_t)NETWORK_DISCONNECT_REBOOT_MS) {
            SR_LOGE(TAG, "[safety] Wi-Fi lost for %lld ms — reboot required",
                     now_ms - _disconnectedSince);
            return ConnectivityStatus::NetworkTimeout;
        }
    } else {
        if (_disconnectedSince != 0) {
            SR_LOGI(TAG, "[safety] Wi-Fi reconnected");
            _disconnectedSince = 0;
        }
    }

    // ── Allocation timeout ────────────────────────────────────────────────────
    int64_t last_ms = TelemetryClient::instance().lastAllocMs();
    if (last_ms > 0) {
        int64_t elapsed = now_ms - last_ms;
        if (elapsed > (int64_t)ALLOCATION_TIMEOUT_MS) {
            SR_LOGW(TAG, "[safety] Server timeout (%lld ms since last allocation)", elapsed);
            return ConnectivityStatus::AllocationTimeout;
        }
    }

    return ConnectivityStatus::Ok;
}

// ── Task ──────────────────────────────────────────────────────────────────────

void Supervision::task(void* pvParameters)
{
    auto& self = instance();
    bool s_error_active = false;

    vTaskDelay(pdMS_TO_TICKS(5000));

    while (true) {
        bool triac_fault = self.checkTriacSafety();
        ConnectivityStatus status = self.checkTimeouts();

        bool fault = triac_fault || (status != ConnectivityStatus::Ok);

        if (fault && !s_error_active) {
            s_error_active = true;
            Power::instance().reset();
            TelemetryClient::instance().setData(0, Power::instance().getEnergyWh(), ClientState::Error);
            SR_LOGE(TAG, "[safety] Fault latched — load reset to 0 W");
        } else if (!fault && s_error_active) {
            s_error_active = false;
            SR_LOGI(TAG, "[safety] All faults cleared");
        }

        if (status == ConnectivityStatus::NetworkTimeout) {
            SR_LOGE(TAG, "[safety] Rebooting in 2 s…");
            vTaskDelay(pdMS_TO_TICKS(2000));
            esp_restart();
        }

        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

