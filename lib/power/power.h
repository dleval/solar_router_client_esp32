// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

class Power {
public:
    static Power& instance();

    void init();
    void setW(int watts);
    void reset();
    int  getW()        const { return _lastPowerW; }
    int  getEnergyWh();

private:
    Power() = default;
    void flushEnergy();

    long long _energyMwh   = 0;
    int       _lastPowerW  = 0;
    long long _lastFlushUs = 0;
};
