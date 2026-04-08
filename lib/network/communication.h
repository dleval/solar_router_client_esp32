#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"

typedef struct {
    int  allowed_power;
    bool sleep_signal;
} server_alloc_t;

/**
 * @brief Binary semaphore — given by triac_task after each power change to
 *        request an immediate telemetry send from network_task.
 */
extern SemaphoreHandle_t g_telemetry_now;

/**
 * @brief Queue handle for inbound server allocations (depth 1).
 *        Produced by communication_rx_task(), consumed by triac_task().
 */
extern QueueHandle_t g_alloc_queue;

bool communication_init(void);
void communication_send_register(void);
void communication_send_telemetry(void);
void communication_rx_task(void *pvParameters);

#ifdef __cplusplus
}
#endif
