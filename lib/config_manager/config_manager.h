// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

class ConfigManager {
public:
    static ConfigManager& instance();

    /**
     * Initialise NVS and load runtime overrides on top of config.h defaults.
     * Must be called before any getter.
     *
     * NVS namespace "power_client" — keys (strings):
     *   "wifi_ssid", "wifi_pass", "server_ip", "client_id", "client_name", "enc_key"
     * NVS key (int32): "max_power"
     */
    void init();

    const char* wifiSsid()       const { return _wifiSsid; }
    const char* wifiPassword()   const { return _wifiPassword; }
    const char* serverIp()       const { return _serverIp; }
    const char* clientId()       const { return _clientId; }
    const char* clientName()     const { return _clientName; }
    const char* encryptionKey()  const { return _encryptionKey; }
    int         maxPower()       const { return _maxPowerW; }

    /** Persist a new max power value to NVS key "max_power". */
    void setMaxPower(int watts);

private:
    ConfigManager() = default;

    void loadNvsString(void* handle, const char* key,
                       char* buf, unsigned bufSize, const char* defaultVal);
    void applyDefaults();

    char _wifiSsid[64]      = {};
    char _wifiPassword[64]  = {};
    char _serverIp[32]      = {};
    char _clientId[64]      = {};
    char _clientName[64]    = {};
    char _encryptionKey[66] = {};
    int  _maxPowerW         = 0;
};
