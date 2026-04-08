// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#define SR_LOG_LEVEL SR_LOG_ERROR

#include "communication.h"
#include "network.h"
#include "telemetry_client.h"
#include "config_manager.h"
#include "config.h"
#include "sr_log.h"
#include "lwip/netdb.h"
#include <cstring>
#include <cstdio>

static const char* TAG = "communication";

Communication& Communication::instance()
{
    static Communication s_instance;
    return s_instance;
}

bool Communication::sendEncrypted(const char* json)
{
    if (_sock < 0) return false;

    uint8_t enc_buf[SIMPLE_CRYPTO_MAX_OUTPUT];
    size_t  enc_len = 0;

    if (simple_crypto_encrypt(&_cryptoCtx,
                               reinterpret_cast<const uint8_t*>(json), strlen(json),
                               enc_buf, sizeof(enc_buf), &enc_len) != 0) {
        SR_LOGE(TAG, "Encryption failed");
        return false;
    }

    int sent = sendto(_sock, enc_buf, static_cast<int>(enc_len), 0,
                      reinterpret_cast<const struct sockaddr*>(&_serverAddr),
                      sizeof(_serverAddr));
    if (sent != static_cast<int>(enc_len)) {
        SR_LOGW(TAG, "sendto: sent %d of %zu bytes", sent, enc_len);
        return false;
    }
    return true;
}

bool Communication::init()
{
    allocQueue = xQueueCreate(1, sizeof(ServerAlloc));
    if (!allocQueue) {
        SR_LOGE(TAG, "Failed to create allocation queue");
        return false;
    }

    telemetryNow = xSemaphoreCreateBinary();
    if (!telemetryNow) {
        SR_LOGE(TAG, "Failed to create telemetry semaphore");
        return false;
    }

    if (!simple_crypto_init(&_cryptoCtx, ConfigManager::instance().encryptionKey())) {
        SR_LOGE(TAG, "Crypto init failed — check ENCRYPTION_KEY length (must be 64 hex chars)");
        return false;
    }

    _sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (_sock < 0) {
        SR_LOGE(TAG, "Failed to create UDP socket");
        return false;
    }

    struct sockaddr_in local_addr{};
    local_addr.sin_family      = AF_INET;
    local_addr.sin_port        = htons(DIRECT_PORT);
    local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(_sock, reinterpret_cast<const struct sockaddr*>(&local_addr),
             sizeof(local_addr)) < 0) {
        SR_LOGE(TAG, "Bind to DIRECT_PORT %d failed", DIRECT_PORT);
        close(_sock);
        _sock = -1;
        return false;
    }

    _serverAddr = {};
    _serverAddr.sin_family = AF_INET;
    _serverAddr.sin_port   = htons(CLIENT_PORT);
    inet_aton(ConfigManager::instance().serverIp(), &_serverAddr.sin_addr);

    SR_LOGI(TAG, "Communication initialised (server %s:%d, local :%d)",
             ConfigManager::instance().serverIp(), CLIENT_PORT, DIRECT_PORT);
    return true;
}

void Communication::sendRegister()
{
    char json[256];
    int8_t rssi = Network::instance().getRssi();
    snprintf(json, sizeof(json),
             "{\"type\":\"register\",\"client_id\":\"%s\",\"name\":\"%s\","
             "\"client_type\":\"%s\",\"max_power\":%d,\"rssi\":%d}",
             ConfigManager::instance().clientId(), ConfigManager::instance().clientName(),
             CLIENT_TYPE, TelemetryClient::instance().maxPower(), static_cast<int>(rssi));

    if (sendEncrypted(json)) {
        SR_LOGD(TAG, "Register sent (RSSI: %d dBm)", static_cast<int>(rssi));
    }
}

void Communication::sendTelemetry()
{
    ClientData data;
    TelemetryClient::instance().getData(data);

    char json[256];
    snprintf(json, sizeof(json),
             "{\"type\":\"data\",\"client_id\":\"%s\","
             "\"current_power\":%d,\"current_energy\":%d,\"state\":\"%s\"}",
             ConfigManager::instance().clientId(),
             data.powerW, data.energyWh, toStr(data.state));

    if (sendEncrypted(json)) {
        SR_LOGD(TAG, "Telemetry sent: %dW, %dWh, state=%s",
                 data.powerW, data.energyWh, toStr(data.state));
    }
}

void Communication::rxTask(void* pvParameters)
{
    Communication& self = Communication::instance();

    if (self._sock < 0) {
        SR_LOGE(TAG, "Socket not initialised — call init() first");
        vTaskDelete(nullptr);
        return;
    }

    struct timeval timeout = { .tv_sec = 2, .tv_usec = 0 };
    setsockopt(self._sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    SR_LOGI(TAG, "Rx task listening on UDP port %d", DIRECT_PORT);

    uint8_t enc_buf[SIMPLE_CRYPTO_MAX_OUTPUT];
    uint8_t dec_buf[SIMPLE_CRYPTO_MAX_PAYLOAD];

    while (true) {
        struct sockaddr_in src_addr{};
        socklen_t src_len = sizeof(src_addr);

        int len = recvfrom(self._sock, enc_buf, sizeof(enc_buf), 0,
                           reinterpret_cast<struct sockaddr*>(&src_addr), &src_len);
        if (len <= 0) {
            continue;
        }

        size_t dec_len = 0;
        if (simple_crypto_decrypt(&self._cryptoCtx,
                                   enc_buf, static_cast<size_t>(len),
                                   dec_buf, sizeof(dec_buf), &dec_len) != 0) {
            SR_LOGW(TAG, "Received unverifiable packet — discarded");
            continue;
        }

        if (strstr(reinterpret_cast<char*>(dec_buf), "\"allocation\"") == nullptr) {
            SR_LOGD(TAG, "Received unknown message type — ignored");
            continue;
        }

        ServerAlloc alloc{};

        const char* p = strstr(reinterpret_cast<char*>(dec_buf), "\"allowed_power\":");
        if (p) {
            sscanf(p, "\"allowed_power\":%d", &alloc.allowedPower);
        }
        if (strstr(reinterpret_cast<char*>(dec_buf), "\"sleep_signal\":true") != nullptr) {
            alloc.sleepSignal = true;
        }

        const char* mp = strstr(reinterpret_cast<char*>(dec_buf), "\"max_power\":");
        if (mp) {
            int server_max = 0;
            sscanf(mp, "\"max_power\":%d", &server_max);
            if (server_max > 0 && server_max != TelemetryClient::instance().maxPower()) {
                TelemetryClient::instance().setMaxPower(server_max);
                SR_LOGI(TAG, "max_power updated by server: %d W", server_max);
            }
        }

        TelemetryClient::instance().updateLastAllocTime();
        xQueueOverwrite(self.allocQueue, &alloc);

        SR_LOGI(TAG, "Allocation received: %d W, sleep=%s",
                 alloc.allowedPower, alloc.sleepSignal ? "true" : "false");
    }
}
