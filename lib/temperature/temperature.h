// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once
#include "config.h"

class Temperature {
public:
    static Temperature& instance();

    void  init();
    float maxCelsius() const;
    static void task(void* pvParameters);

private:
    Temperature() = default;

    float adcRawToCelsius(int raw) const;
    float updateAverageCelsius(int idx, int raw);

#if NUM_TEMP_SENSORS > 0
    static constexpr int ADC_MAX_VALUE   = 4095;
    static constexpr int SAMPLE_BUF_SIZE = 8;

    static const int _adcPins[NUM_TEMP_SENSORS];

    volatile float _tempCelsius[NUM_TEMP_SENSORS] = {};
    int            _buf[NUM_TEMP_SENSORS][SAMPLE_BUF_SIZE] = {};
    int            _head[NUM_TEMP_SENSORS]    = {};
    bool           _primed[NUM_TEMP_SENSORS]  = {};
#endif
};
