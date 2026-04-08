// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

#include "simple_crypto.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/queue.h"
#include "lwip/sockets.h"

struct ServerAlloc {
    int  allowedPower = 0;
    bool sleepSignal  = false;
};

class Communication {
public:
    static Communication& instance();

    bool init();
    void sendRegister();
    void sendTelemetry();
    static void rxTask(void* pvParameters);

    SemaphoreHandle_t telemetryNow = nullptr;
    QueueHandle_t     allocQueue   = nullptr;

private:
    Communication() = default;
    bool sendEncrypted(const char* json);

    int                 _sock = -1;
    struct sockaddr_in  _serverAddr{};
    simple_crypto_ctx_t _cryptoCtx{};
};
