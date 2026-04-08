#include "communication.h"
#include "client.h"
#include "simple_crypto.h"
#include "config_manager.h"
#include "config.h"
#include "network.h"
#include "sr_log.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "communication";

static int                 s_sock = -1;
static struct sockaddr_in  s_server_addr;
static simple_crypto_ctx_t s_crypto_ctx;

QueueHandle_t     g_alloc_queue   = NULL;
SemaphoreHandle_t g_telemetry_now = NULL;

static bool send_encrypted(const char *json)
{
    if (s_sock < 0) return false;

    uint8_t enc_buf[SIMPLE_CRYPTO_MAX_OUTPUT];
    size_t  enc_len = 0;

    if (simple_crypto_encrypt(&s_crypto_ctx,
                               (const uint8_t *)json, strlen(json),
                               enc_buf, sizeof(enc_buf), &enc_len) != 0) {
        SR_LOGE(TAG, "Encryption failed");
        return false;
    }

    int sent = sendto(s_sock, enc_buf, (int)enc_len, 0,
                      (const struct sockaddr *)&s_server_addr,
                      sizeof(s_server_addr));
    if (sent != (int)enc_len) {
        SR_LOGW(TAG, "sendto: sent %d of %zu bytes", sent, enc_len);
        return false;
    }
    return true;
}

bool communication_init(void)
{
    g_alloc_queue = xQueueCreate(1, sizeof(server_alloc_t));
    if (!g_alloc_queue) {
        SR_LOGE(TAG, "Failed to create allocation queue");
        return false;
    }

    g_telemetry_now = xSemaphoreCreateBinary();
    if (!g_telemetry_now) {
        SR_LOGE(TAG, "Failed to create telemetry semaphore");
        return false;
    }

    if (!simple_crypto_init(&s_crypto_ctx, config_get_encryption_key())) {
        SR_LOGE(TAG, "Crypto init failed — check ENCRYPTION_KEY length (must be 64 hex chars)");
        return false;
    }

    s_sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_sock < 0) {
        SR_LOGE(TAG, "Failed to create UDP socket");
        return false;
    }

    struct sockaddr_in local_addr;
    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family      = AF_INET;
    local_addr.sin_port        = htons(DIRECT_PORT);
    local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s_sock, (const struct sockaddr *)&local_addr, sizeof(local_addr)) < 0) {
        SR_LOGE(TAG, "Bind to DIRECT_PORT %d failed", DIRECT_PORT);
        close(s_sock);
        s_sock = -1;
        return false;
    }

    memset(&s_server_addr, 0, sizeof(s_server_addr));
    s_server_addr.sin_family = AF_INET;
    s_server_addr.sin_port   = htons(CLIENT_PORT);
    inet_aton(config_get_server_ip(), &s_server_addr.sin_addr);

    SR_LOGI(TAG, "Communication initialised (server %s:%d, local :%d)",
             config_get_server_ip(), CLIENT_PORT, DIRECT_PORT);
    return true;
}

void communication_send_register(void)
{
    char json[256];
    int8_t rssi = network_get_rssi();
    snprintf(json, sizeof(json),
             "{\"type\":\"register\",\"client_id\":\"%s\",\"name\":\"%s\","
             "\"client_type\":\"%s\",\"max_power\":%d,\"rssi\":%d}",
             config_get_client_id(), config_get_client_name(),
             CLIENT_TYPE, client_get_max_power(), (int)rssi);

    if (send_encrypted(json)) {
        SR_LOGD(TAG, "Register sent (RSSI: %d dBm)", (int)rssi);
    }
}

void communication_send_telemetry(void)
{
    client_data_t data;
    client_get_data(&data);

    char json[256];
    snprintf(json, sizeof(json),
             "{\"type\":\"data\",\"client_id\":\"%s\","
             "\"current_power\":%d,\"current_energy\":%d,\"state\":\"%s\"}",
             config_get_client_id(),
             data.power_w, data.energy_wh, data.state);

    if (send_encrypted(json)) {
        SR_LOGD(TAG, "Telemetry sent: %dW, %dWh, state=%s",
                 data.power_w, data.energy_wh, data.state);
    }
}

void communication_rx_task(void *pvParameters)
{
    if (s_sock < 0) {
        SR_LOGE(TAG, "Socket not initialised — call communication_init() first");
        vTaskDelete(NULL);
        return;
    }

    struct timeval timeout = { .tv_sec = 2, .tv_usec = 0 };
    setsockopt(s_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    SR_LOGI(TAG, "Rx task listening on UDP port %d", DIRECT_PORT);

    uint8_t enc_buf[SIMPLE_CRYPTO_MAX_OUTPUT];
    uint8_t dec_buf[SIMPLE_CRYPTO_MAX_PAYLOAD];

    while (true) {
        struct sockaddr_in src_addr;
        socklen_t src_len = sizeof(src_addr);

        int len = recvfrom(s_sock, enc_buf, sizeof(enc_buf), 0,
                           (struct sockaddr *)&src_addr, &src_len);
        if (len <= 0) {
            continue;
        }

        size_t dec_len = 0;
        if (simple_crypto_decrypt(&s_crypto_ctx,
                                   enc_buf, (size_t)len,
                                   dec_buf, sizeof(dec_buf), &dec_len) != 0) {
            SR_LOGW(TAG, "Received unverifiable packet — discarded");
            continue;
        }

        if (strstr((char *)dec_buf, "\"allocation\"") == NULL) {
            SR_LOGD(TAG, "Received unknown message type — ignored");
            continue;
        }

        server_alloc_t alloc;
        alloc.allowed_power = 0;
        alloc.sleep_signal  = false;

        const char *p = strstr((char *)dec_buf, "\"allowed_power\":");
        if (p) {
            sscanf(p, "\"allowed_power\":%d", &alloc.allowed_power);
        }
        if (strstr((char *)dec_buf, "\"sleep_signal\":true") != NULL) {
            alloc.sleep_signal = true;
        }

        const char *mp = strstr((char *)dec_buf, "\"max_power\":");
        if (mp) {
            int server_max = 0;
            sscanf(mp, "\"max_power\":%d", &server_max);
            if (server_max > 0 && server_max != client_get_max_power()) {
                client_set_max_power(server_max);
                SR_LOGI(TAG, "max_power updated by server: %d W", server_max);
            }
        }

        client_update_last_alloc_time();
        xQueueOverwrite(g_alloc_queue, &alloc);

        SR_LOGI(TAG, "Allocation received: %d W, sleep=%s",
                 alloc.allowed_power, alloc.sleep_signal ? "true" : "false");
    }
}
