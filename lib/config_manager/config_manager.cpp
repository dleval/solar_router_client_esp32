// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "config_manager.h"
#include "config.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "sr_log.h"
#include <cstring>

static const char* TAG           = "config_manager";
static const char* NVS_NAMESPACE = "power_client";

ConfigManager& ConfigManager::instance()
{
    static ConfigManager s_instance;
    return s_instance;
}

void ConfigManager::loadNvsString(void* handle, const char* key,
                                   char* buf, unsigned bufSize, const char* defaultVal)
{
    size_t required = bufSize;
    esp_err_t err = nvs_get_str(static_cast<nvs_handle_t>(reinterpret_cast<uintptr_t>(handle)),
                                 key, buf, &required);
    if (err == ESP_OK && required > 1) {
        buf[bufSize - 1] = '\0';
        SR_LOGI(TAG, "NVS override applied: %s", key);
    } else {
        strncpy(buf, defaultVal, bufSize - 1);
        buf[bufSize - 1] = '\0';
    }
}

void ConfigManager::applyDefaults()
{
    strncpy(_wifiSsid,      WIFI_SSID,      sizeof(_wifiSsid)      - 1);
    strncpy(_wifiPassword,  WIFI_PASSWORD,  sizeof(_wifiPassword)  - 1);
    strncpy(_serverIp,      SERVER_IP,      sizeof(_serverIp)      - 1);
    strncpy(_clientId,      CLIENT_ID,      sizeof(_clientId)      - 1);
    strncpy(_clientName,    CLIENT_NAME,    sizeof(_clientName)    - 1);
    strncpy(_encryptionKey, ENCRYPTION_KEY, sizeof(_encryptionKey) - 1);
    _maxPowerW = MAX_POWER_W;
}

void ConfigManager::init()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        SR_LOGW(TAG, "NVS partition corrupted or schema changed — erasing");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }

    applyDefaults();

    nvs_handle_t handle;
    err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        SR_LOGI(TAG, "NVS namespace '%s' not found — using config.h defaults", NVS_NAMESPACE);
        return;
    }

    void* h = reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
    loadNvsString(h, "wifi_ssid",   _wifiSsid,      sizeof(_wifiSsid),      WIFI_SSID);
    loadNvsString(h, "wifi_pass",   _wifiPassword,  sizeof(_wifiPassword),  WIFI_PASSWORD);
    loadNvsString(h, "server_ip",   _serverIp,      sizeof(_serverIp),      SERVER_IP);
    loadNvsString(h, "client_id",   _clientId,      sizeof(_clientId),      CLIENT_ID);
    loadNvsString(h, "client_name", _clientName,    sizeof(_clientName),    CLIENT_NAME);
    loadNvsString(h, "enc_key",     _encryptionKey, sizeof(_encryptionKey), ENCRYPTION_KEY);

    int32_t nvs_max_power = 0;
    if (nvs_get_i32(handle, "max_power", &nvs_max_power) == ESP_OK && nvs_max_power > 0) {
        _maxPowerW = static_cast<int>(nvs_max_power);
        SR_LOGI(TAG, "NVS override applied: max_power = %d W", _maxPowerW);
    }
    nvs_close(handle);
}

void ConfigManager::setMaxPower(int watts)
{
    if (watts <= 0) return;
    _maxPowerW = watts;
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        SR_LOGE(TAG, "Cannot open NVS for writing: err=%d", static_cast<int>(err));
        return;
    }
    nvs_set_i32(handle, "max_power", static_cast<int32_t>(watts));
    nvs_commit(handle);
    nvs_close(handle);
    SR_LOGI(TAG, "max_power persisted to NVS: %d W", watts);
}
