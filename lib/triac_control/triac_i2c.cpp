// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "triac_control.h"
#include "sr_log.h"

static const char* TAG = "triac_i2c";

using I2C = TriacControl<TRIAC_DRIVER_I2C>;

I2C& I2C::instance()
{
    static I2C s_instance;
    return s_instance;
}

void I2C::init()
{
    _targetPowerW = 0;
    // TODO: initialise I2C bus
    // TODO: detect and configure power controller
    SR_LOGI(TAG, "I2C triac driver initialised (STUB)");
}

void I2C::setTotalPowerW(int watts)
{
    _targetPowerW = watts;
    // TODO: send power command over I2C
    SR_LOGI(TAG, "setTotalPowerW: %d W (STUB)", watts);
}

void I2C::reset()
{
    _targetPowerW = 0;
    // TODO: send I2C reset/off command
    SR_LOGI(TAG, "reset (STUB)");
}

bool I2C::zcAlarmStatus() const
{
    // TODO: read alarm register from I2C device
    return false;
}
