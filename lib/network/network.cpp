// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#include "network.h"
#include "config_manager.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "sr_log.h"
#include <cstring>

static const char* TAG = "network";

Network& Network::instance()
{
    static Network s_instance;
    return s_instance;
}

void Network::eventHandler(void* arg, esp_event_base_t base, int32_t id, void* data)
{
    Network& self = Network::instance();

    if (base == WIFI_EVENT) {
        switch (id) {
            case WIFI_EVENT_STA_START:
                esp_wifi_connect();
                break;

            case WIFI_EVENT_STA_DISCONNECTED: {
                xEventGroupClearBits(self._eventGroup, CONNECTED_BIT);
                const auto* evt = static_cast<wifi_event_sta_disconnected_t*>(data);
                SR_LOGW(TAG, "Wi-Fi disconnected (reason %d), retrying…", evt->reason);
                esp_wifi_connect();
                break;
            }

            default:
                break;
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const auto* evt = static_cast<ip_event_got_ip_t*>(data);
        SR_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&evt->ip_info.ip));
        xEventGroupSetBits(self._eventGroup, CONNECTED_BIT);
    }
}

bool Network::init()
{
    _eventGroup = xEventGroupCreate();
    if (!_eventGroup) return false;

    esp_err_t netif_err = esp_netif_init();
    if (netif_err != ESP_OK && netif_err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(netif_err);
    }
    esp_err_t loop_err = esp_event_loop_create_default();
    if (loop_err != ESP_OK && loop_err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(loop_err);
    }
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, eventHandler, nullptr, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, eventHandler, nullptr, nullptr));

    wifi_config_t wifi_cfg{};
    strncpy(reinterpret_cast<char*>(wifi_cfg.sta.ssid),
            ConfigManager::instance().wifiSsid(), sizeof(wifi_cfg.sta.ssid) - 1);
    strncpy(reinterpret_cast<char*>(wifi_cfg.sta.password),
            ConfigManager::instance().wifiPassword(), sizeof(wifi_cfg.sta.password) - 1);
    wifi_cfg.sta.threshold.authmode =
        (strlen(ConfigManager::instance().wifiPassword()) > 0) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    SR_LOGI(TAG, "Wi-Fi initialised, connecting to \"%s\"…", ConfigManager::instance().wifiSsid());
    return true;
}

bool Network::isConnected() const
{
    return (xEventGroupGetBits(_eventGroup) & CONNECTED_BIT) != 0;
}

bool Network::waitConnected(uint32_t timeoutMs)
{
    EventBits_t bits = xEventGroupWaitBits(
        _eventGroup, CONNECTED_BIT, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeoutMs));
    return (bits & CONNECTED_BIT) != 0;
}

void Network::deinit()
{
    esp_wifi_stop();
    esp_wifi_deinit();
    if (_eventGroup) {
        vEventGroupDelete(_eventGroup);
        _eventGroup = nullptr;
    }
}

int8_t Network::getRssi()
{
    wifi_ap_record_t ap_info;
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        return ap_info.rssi;
    }
    return 0;
}
