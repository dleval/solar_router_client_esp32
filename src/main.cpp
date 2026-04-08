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
#include "client.h"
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

// Durée maximale de déconnexion avant redémarrage (network_task)
#define NETWORK_DISCONNECT_REBOOT_MS  60000

// ─── Forward declarations ────────────────────────────────────────────────────
static void supervision_task(void *pvParameters);
static void network_task(void *pvParameters);
static void triac_task(void *pvParameters);

// =============================================================================
//  setup() — point d'entrée Arduino (remplace app_main)
// =============================================================================

void setup()
{
    SR_LOGI(TAG, "=== ESP32 Power Meter Client ===");

    // ── Configuration ────────────────────────────────────────────────────────
    config_manager_init();

    // ── Hardware modules ─────────────────────────────────────────────────────
    triac_init();
    power_init();
    client_init();

#if NUM_TEMP_SENSORS > 0
    temperature_init();
#endif

    // ── Network ──────────────────────────────────────────────────────────────
    if (!network_init()) {
        SR_LOGE(TAG, "Network init failed — halting");
        return;
    }

    SR_LOGI(TAG, "Waiting for Wi-Fi (up to 30 s)…");
    if (!network_wait_connected(30000)) {
        SR_LOGE(TAG, "Wi-Fi not connected after 30 s — rebooting");
        esp_restart();
    }

    if (!communication_init()) {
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

    xTaskCreate(communication_rx_task, "comm_rx",
                STACK_COMM_RX, NULL, PRIO_COMM_RX, NULL);

    xTaskCreatePinnedToCore(triac_task, "triac",
                            STACK_TRIAC, NULL, PRIO_TRIAC,
                            NULL, triac_core);

#if NUM_TEMP_SENSORS > 0
    xTaskCreate(temperature_task, "temperature",
                STACK_TEMPERATURE, NULL, PRIO_TEMPERATURE, NULL);
#endif

    SR_LOGI(TAG, "All tasks started");
}

// loop() est vide : toute la logique s'exécute dans les tâches FreeRTOS.
void loop()
{
    vTaskDelay(pdMS_TO_TICKS(1000));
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

        if (triac_get_zc_alarm_status()) {
            SR_LOGW(TAG, "[safety] Zero-crossing alarm active");
            fault = true;
        }

        float max_temp = temperature_get_max_celsius();
        if (max_temp > (float)TRIAC_MAX_TEMP_C) {
            SR_LOGW(TAG, "[safety] Over-temperature: %.1f °C (limit %d °C)",
                     max_temp, TRIAC_MAX_TEMP_C);
            fault = true;
        }

        int64_t last_ms = client_get_last_alloc_ms();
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
            power_reset();
            client_set_data(0, power_get_energy_wh(), "error");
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
        if (!network_is_connected()) {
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
            communication_send_register();
            last_register_ms = now_ms;
        }

        if ((now_ms - last_telemetry_ms) >= (int64_t)DATA_SEND_INTERVAL_MS ||
            xSemaphoreTake(g_telemetry_now, 0) == pdTRUE) {
            communication_send_telemetry();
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

    server_alloc_t alloc;

    while (true) {
        if (xQueueReceive(g_alloc_queue, &alloc, pdMS_TO_TICKS(500)) != pdTRUE) {
            continue;
        }

        if (alloc.sleep_signal || alloc.allowed_power <= 0) {
            power_reset();
            client_set_data(0, power_get_energy_wh(), "idle");
            SR_LOGI(TAG, "Load → idle (sleep=%s, allowed=%d W)",
                     alloc.sleep_signal ? "true" : "false", alloc.allowed_power);
        } else {
            power_set_w(alloc.allowed_power);
            client_set_data(alloc.allowed_power, power_get_energy_wh(), "charging");
            SR_LOGI(TAG, "Load → %d W", alloc.allowed_power);
        }

        xSemaphoreGive(g_telemetry_now);
    }
}
