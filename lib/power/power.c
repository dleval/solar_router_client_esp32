#include "power.h"
#include "client.h"
#include "triac_control.h"
#include "esp_timer.h"

static int64_t s_energy_mwh    = 0;
static int     s_last_power_w  = 0;
static int64_t s_last_flush_us = 0;

static void flush_energy(void)
{
    int64_t now_us = esp_timer_get_time();
    int64_t dt_ms  = (now_us - s_last_flush_us) / 1000LL;
    s_last_flush_us = now_us;
    s_energy_mwh += (int64_t)s_last_power_w * dt_ms / 3600LL;
}

void power_init(void)
{
    s_energy_mwh    = 0;
    s_last_power_w  = 0;
    s_last_flush_us = esp_timer_get_time();
}

void power_set_w(int watts)
{
    int max_w = client_get_max_power();
    if (max_w > 0 && watts > max_w) {
        watts = max_w;
    }
    flush_energy();
    s_last_power_w = watts;
    triac_set_total_power_w(watts);
}

void power_reset(void)
{
    flush_energy();
    s_last_power_w = 0;
    triac_reset();
}

int power_get_w(void)
{
    return s_last_power_w;
}

int power_get_energy_wh(void)
{
    flush_energy();
    return (int)(s_energy_mwh / 1000LL);
}
