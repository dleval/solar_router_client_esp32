// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#define SR_LOG_LEVEL SR_LOG_ERROR

#include "triac_control.h"
#include "sr_log.h"

static const char* TAG = "triac_direct";

using DirectTriacControl = TriacControl<TRIAC_DRIVER_DIRECT>;

DirectTriacControl& DirectTriacControl::instance()
{
    static DirectTriacControl s_instance;
    return s_instance;
}

void DirectTriacControl::init()
{
    _targetPowerW = 0;
    // TODO: configure GPIO outputs for triac gates
    // TODO: configure zero-crossing interrupt
    SR_LOGI(TAG, "Direct triac driver initialised (STUB)");
}

void DirectTriacControl::setTotalPowerW(int watts)
{
    _targetPowerW = watts;
    // TODO: distribute watts across triac channels (greedy fill)
    // TODO: compute phase-angle delay per channel
    // TODO: arm hardware timer for gate pulse
    SR_LOGI(TAG, "setTotalPowerW: %d W (STUB)", watts);
}

void DirectTriacControl::reset()
{
    _targetPowerW = 0;
    // TODO: set all GPIO gate outputs LOW immediately
    SR_LOGI(TAG, "reset (STUB)");
}

bool DirectTriacControl::zcAlarmStatus() const
{
    // TODO: return true when no zero-crossing seen for > 100 ms
    return false;
}
