// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "power.h"
#include "telemetry_client.h"
#include "triac_control.h"
#include "esp_timer.h"

Power& Power::instance()
{
    static Power s_instance;
    return s_instance;
}

void Power::flushEnergy()
{
    long long now_us    = esp_timer_get_time();
    long long dt_ms     = (now_us - _lastFlushUs) / 1000LL;
    _lastFlushUs        = now_us;
    _energyMwh         += static_cast<long long>(_lastPowerW) * dt_ms / 3600LL;
}

void Power::init()
{
    _energyMwh   = 0;
    _lastPowerW  = 0;
    _lastFlushUs = esp_timer_get_time();
}

void Power::setW(int watts)
{
    int maxW = TelemetryClient::instance().maxPower();
    if (maxW > 0 && watts > maxW) {
        watts = maxW;
    }
    flushEnergy();
    _lastPowerW = watts;
    TriacControlImpl::instance().setTotalPowerW(watts);
}

void Power::reset()
{
    flushEnergy();
    _lastPowerW = 0;
    TriacControlImpl::instance().reset();
}

int Power::getEnergyWh()
{
    flushEnergy();
    return static_cast<int>(_energyMwh / 1000LL);
}
