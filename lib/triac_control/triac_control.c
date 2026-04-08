// =============================================================================
//  triac_control.c — STUB
//
//  This module is intentionally left as an empty interface.
//  The phase-angle control implementation will be added in a future iteration.
//
//  Planned implementation notes:
//  - Zero-crossing detection via GPIO interrupt
//  - Phase-angle firing via hardware timer (esp_timer / LEDC / MCPWM / RMT)
//  - ZC alarm watchdog (no interrupt within 2× expected half-cycle period)
//  - Power distribution across multiple triacs (greedy fill)
// =============================================================================

#include "triac_control.h"
#include "sr_log.h"

static const char *TAG = "triac_control";

static int  s_target_power_w = 0;
static bool s_initialized    = false;

void triac_init(void)
{
    s_target_power_w = 0;
    s_initialized    = true;
    // TODO: initialise GPIO outputs for triac gates
    // TODO: configure zero-crossing interrupt
    SR_LOGI(TAG, "Triac control initialised (STUB)");
}

void triac_set_total_power_w(int watts)
{
    s_target_power_w = watts;
    // TODO: distribute 'watts' across triac channels (greedy fill)
    // TODO: compute phase-angle delay per channel
    // TODO: arm hardware timer for gate pulse
    SR_LOGI(TAG, "Set total power: %d W (STUB — hardware not active)", watts);
}

void triac_reset(void)
{
    s_target_power_w = 0;
    // TODO: set all GPIO gate outputs LOW immediately
    SR_LOGI(TAG, "Triac reset (STUB)");
}

bool triac_get_zc_alarm_status(void)
{
    // TODO: return true when no zero-crossing has been seen for > 100 ms
    return false;
}
