// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "temperature.h"

#if NUM_TEMP_SENSORS > 0

#include "sr_log.h"
#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <cmath>
#include <cstring>

static const char* TAG = "temperature";

// Definition of the static GPIO pin array
const int Temperature::_adcPins[NUM_TEMP_SENSORS] = {
#if NUM_TEMP_SENSORS >= 1
    TEMP_ADC_PIN_0,
#endif
#if NUM_TEMP_SENSORS >= 2
    TEMP_ADC_PIN_1,
#endif
};

Temperature& Temperature::instance()
{
    static Temperature s_instance;
    return s_instance;
}

float Temperature::adcRawToCelsius(int raw) const
{
    if (raw <= 0 || raw >= ADC_MAX_VALUE) return -99.0f;

    float r_ntc = static_cast<float>(TEMP_SERIES_RESISTOR) * static_cast<float>(raw)
                  / (static_cast<float>(ADC_MAX_VALUE) - static_cast<float>(raw));

    float steinhart = logf(r_ntc / static_cast<float>(NTC_NOMINAL_RESISTANCE));
    steinhart /= static_cast<float>(NTC_BETA_VALUE);
    steinhart += 1.0f / NTC_NOMINAL_TEMP_K;

    return (1.0f / steinhart) - 273.15f;
}

float Temperature::updateAverageCelsius(int idx, int raw)
{
    _buf[idx][_head[idx]] = raw;
    _head[idx] = (_head[idx] + 1) % SAMPLE_BUF_SIZE;
    if (_head[idx] == 0) {
        _primed[idx] = true;
    }

    int count = _primed[idx] ? SAMPLE_BUF_SIZE : _head[idx];
    if (count == 0) return _tempCelsius[idx];

    int sum = 0;
    for (int j = 0; j < count; j++) {
        sum += _buf[idx][j];
    }
    return adcRawToCelsius(sum / count);
}

void Temperature::init()
{
    memset(_buf,    0,     sizeof(_buf));
    memset(_head,   0,     sizeof(_head));
    memset(_primed, false, sizeof(_primed));

    analogReadResolution(12);
    for (int i = 0; i < NUM_TEMP_SENSORS; i++) {
        analogSetPinAttenuation(_adcPins[i], ADC_11db);
        _tempCelsius[i] = 25.0f;
    }

    SR_LOGI(TAG, "Initialised %d NTC sensor(s)", NUM_TEMP_SENSORS);
}

float Temperature::maxCelsius() const
{
    float max = _tempCelsius[0];
    for (int i = 1; i < NUM_TEMP_SENSORS; i++) {
        if (_tempCelsius[i] > max) max = _tempCelsius[i];
    }
    return max;
}

void Temperature::task(void* pvParameters)
{
    Temperature& self = Temperature::instance();

    while (true) {
        for (int i = 0; i < NUM_TEMP_SENSORS; i++) {
            int raw = analogRead(_adcPins[i]);
            self._tempCelsius[i] = self.updateAverageCelsius(i, raw);
        }

        vTaskDelay(pdMS_TO_TICKS(TEMP_SAMPLE_PERIOD_MS));
    }
}

#else // NUM_TEMP_SENSORS == 0

Temperature& Temperature::instance()
{
    static Temperature s_instance;
    return s_instance;
}

void  Temperature::init()               {}
float Temperature::maxCelsius() const   { return 0.0f; }
void  Temperature::task(void*)          {}

float Temperature::adcRawToCelsius(int) const   { return 0.0f; }
float Temperature::updateAverageCelsius(int, int) { return 0.0f; }

#endif // NUM_TEMP_SENSORS > 0
