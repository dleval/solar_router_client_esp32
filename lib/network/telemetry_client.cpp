// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "telemetry_client.h"
#include "config_manager.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include <cstring>

TelemetryClient& TelemetryClient::instance()
{
    static TelemetryClient s_instance;
    return s_instance;
}

void TelemetryClient::init()
{
    _mutex = xSemaphoreCreateMutex();
    configASSERT(_mutex);
    _lastAllocMs = 0;
    _maxPowerW   = ConfigManager::instance().maxPower();
}

void TelemetryClient::setData(int powerW, int energyWh, ClientState state)
{
    xSemaphoreTake(static_cast<SemaphoreHandle_t>(_mutex), portMAX_DELAY);
    _data.powerW   = powerW;
    _data.energyWh = energyWh;
    _data.state    = state;
    xSemaphoreGive(static_cast<SemaphoreHandle_t>(_mutex));
}

void TelemetryClient::getData(ClientData& out)
{
    xSemaphoreTake(static_cast<SemaphoreHandle_t>(_mutex), portMAX_DELAY);
    out = _data;
    xSemaphoreGive(static_cast<SemaphoreHandle_t>(_mutex));
}

void TelemetryClient::updateLastAllocTime()
{
    _lastAllocMs = esp_timer_get_time() / 1000LL;
}

void TelemetryClient::setMaxPower(int watts)
{
    if (watts <= 0) return;
    _maxPowerW = watts;
    ConfigManager::instance().setMaxPower(watts);
}
