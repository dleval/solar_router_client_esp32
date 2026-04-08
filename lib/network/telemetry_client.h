// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once
#include <cstdint>

enum class ClientState { Idle, Charging, Error };

inline const char* toStr(ClientState s) {
    switch (s) {
        case ClientState::Idle:     return "idle";
        case ClientState::Charging: return "charging";
        case ClientState::Error:    return "error";
    }
    return "idle";
}

struct ClientData {
    int         powerW   = 0;
    int         energyWh = 0;
    ClientState state    = ClientState::Idle;
};

class TelemetryClient {
public:
    static TelemetryClient& instance();

    void    init();
    void    setData(int powerW, int energyWh, ClientState state);
    void    getData(ClientData& out);
    void    updateLastAllocTime();
    int64_t lastAllocMs()  const { return _lastAllocMs; }
    int     maxPower()     const { return _maxPowerW; }
    void    setMaxPower(int watts);

private:
    TelemetryClient() = default;

    ClientData _data{};
    int64_t    _lastAllocMs = 0;
    int        _maxPowerW   = 0;
    void*      _mutex       = nullptr;
};
