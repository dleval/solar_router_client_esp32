// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once
#include "config.h"

// Driver type constants — set TRIAC_DRIVER to one of these in config.h
#define TRIAC_DRIVER_DIRECT  0   // Direct GPIO zero-crossing + phase-angle firing
#define TRIAC_DRIVER_I2C     1   // I2C-based power controller

// Primary template: intentionally left undefined.
// Using an unknown driver type produces a compile error.
template<int DriverType>
class TriacControl;

// ── Specialisation: Direct GPIO triac driver ──────────────────────────────────
template<>
class TriacControl<TRIAC_DRIVER_DIRECT> {
public:
    static TriacControl& instance();
    void init();
    void setTotalPowerW(int watts);
    void reset();
    bool zcAlarmStatus() const;

private:
    TriacControl() = default;
    int _targetPowerW = 0;
};

// ── Specialisation: I2C triac driver ─────────────────────────────────────────
template<>
class TriacControl<TRIAC_DRIVER_I2C> {
public:
    static TriacControl& instance();
    void init();
    void setTotalPowerW(int watts);
    void reset();
    bool zcAlarmStatus() const;

private:
    TriacControl() = default;
    int _targetPowerW = 0;
};

// ── Active driver, resolved at compile-time from config.h ─────────────────────
using TriacControlImpl = TriacControl<TRIAC_DRIVER>;
