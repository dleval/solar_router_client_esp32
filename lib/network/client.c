#include "client.h"
#include "config_manager.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include <string.h>

static client_data_t     s_client_data   = { 0, 0, "idle" };
static int64_t           s_last_alloc_ms = 0;
static int               s_max_power_w   = 0;
static SemaphoreHandle_t s_mutex         = NULL;

void client_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    configASSERT(s_mutex);
    s_last_alloc_ms = 0;
    s_max_power_w   = config_get_max_power();
}

void client_set_data(int power_w, int energy_wh, const char *state)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_client_data.power_w   = power_w;
    s_client_data.energy_wh = energy_wh;
    strncpy(s_client_data.state, state, sizeof(s_client_data.state) - 1);
    s_client_data.state[sizeof(s_client_data.state) - 1] = '\0';
    xSemaphoreGive(s_mutex);
}

void client_get_data(client_data_t *out)
{
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    *out = s_client_data;
    xSemaphoreGive(s_mutex);
}

void client_update_last_alloc_time(void)
{
    s_last_alloc_ms = esp_timer_get_time() / 1000LL;
}

int64_t client_get_last_alloc_ms(void)
{
    return s_last_alloc_ms;
}

int client_get_max_power(void)
{
    return s_max_power_w;
}

void client_set_max_power(int watts)
{
    if (watts <= 0) return;
    s_max_power_w = watts;
    config_set_max_power(watts);
}
