// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#define SR_LOG_LEVEL SR_LOG_ERROR

#include "triac_control.h"
#include "config.h"
#include "sr_log.h"
#include <Wire.h>

static const char* TAG = "triac_i2c";

// ── DimmerLink register map ───────────────────────────────────────────────────
static constexpr uint8_t REG_STATUS      = 0x00;
static constexpr uint8_t REG_COMMAND     = 0x01;
static constexpr uint8_t REG_ERROR       = 0x02;
static constexpr uint8_t REG_DIM0_LEVEL  = 0x10;
static constexpr uint8_t REG_DIM0_CURVE  = 0x11;
static constexpr uint8_t REG_AC_FREQ     = 0x20;
static constexpr uint8_t REG_CALIBRATION = 0x23;

// ── COMMAND values ────────────────────────────────────────────────────────────
static constexpr uint8_t CMD_RESET       = 0x01;

// ── STATUS bits ───────────────────────────────────────────────────────────────
static constexpr uint8_t STATUS_READY    = 0x01;
static constexpr uint8_t STATUS_ERROR    = 0x02;

using I2CTriacControl = TriacControl<TRIAC_DRIVER_I2C>;

// ── Helpers ───────────────────────────────────────────────────────────────────

static bool writeReg(uint8_t reg, uint8_t value)
{
    Wire.beginTransmission(TRIAC_I2C_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

static int readReg(uint8_t reg)
{
    Wire.beginTransmission(TRIAC_I2C_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return -1;
    Wire.requestFrom(static_cast<uint8_t>(TRIAC_I2C_ADDR), static_cast<uint8_t>(1));
    return Wire.available() ? Wire.read() : -1;
}

// ── Singleton ─────────────────────────────────────────────────────────────────

I2CTriacControl& I2CTriacControl::instance()
{
    static I2CTriacControl s_instance;
    return s_instance;
}

// ── Public API ────────────────────────────────────────────────────────────────

void I2CTriacControl::init()
{
    _targetPowerW = 0;

    Wire.begin(TRIAC_I2C_SDA, TRIAC_I2C_SCL);

    // Wait for device ready (max 500 ms)
    int status = -1;
    for (int i = 0; i < 10; i++) {
        status = readReg(REG_STATUS);
        if (status >= 0 && (status & STATUS_READY)) break;
        delay(50);
    }

    if (status < 0) {
        SR_LOGE(TAG, "DimmerLink not found at 0x%02X", TRIAC_I2C_ADDR);
        return;
    }
    if (!(status & STATUS_READY)) {
        SR_LOGW(TAG, "DimmerLink not ready (status=0x%02X)", status);
    }

    int freq = readReg(REG_AC_FREQ);
    SR_LOGI(TAG, "DimmerLink ready — mains %d Hz", freq);

    writeReg(REG_DIM0_CURVE, TRIAC_I2C_CURVE);
    writeReg(REG_DIM0_LEVEL, 0);
}

void I2CTriacControl::setTotalPowerW(int watts)
{
    _targetPowerW = watts;

    // Convert watts to 0-100 % based on MAX_POWER_W
    int percent = 0;
    if (watts > 0 && MAX_POWER_W > 0) {
        percent = (watts * 100) / MAX_POWER_W;
        if (percent > 100) percent = 100;
    }

    if (!writeReg(REG_DIM0_LEVEL, static_cast<uint8_t>(percent))) {
        SR_LOGW(TAG, "I2C write failed (setTotalPowerW %d W → %d%%)", watts, percent);
    } else {
        SR_LOGD(TAG, "Power set: %d W → %d%%", watts, percent);
    }
}

void I2CTriacControl::reset()
{
    _targetPowerW = 0;
    if (!writeReg(REG_DIM0_LEVEL, 0)) {
        SR_LOGW(TAG, "I2C write failed (reset)");
    }
}

bool I2CTriacControl::zcAlarmStatus() const
{
    // CALIBRATION = 0 means calibration in progress (ZC not yet locked)
    int cal = readReg(REG_CALIBRATION);
    if (cal < 0) return true;   // communication error → treat as alarm
    return cal == 0;            // 0 = calibration in progress = ZC not locked
}
