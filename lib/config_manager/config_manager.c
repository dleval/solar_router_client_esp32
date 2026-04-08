#include "config_manager.h"
#include "config.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "sr_log.h"
#include <string.h>

static const char *TAG           = "config_manager";
static const char *NVS_NAMESPACE = "power_client";

static char s_wifi_ssid[64];
static char s_wifi_password[64];
static char s_server_ip[32];
static char s_client_id[64];
static char s_client_name[64];
static char s_encryption_key[66];
static int  s_max_power_w;

static void load_nvs_string(nvs_handle_t handle, const char *key,
                             char *buf, size_t buf_size, const char *default_val)
{
    size_t required = buf_size;
    esp_err_t err   = nvs_get_str(handle, key, buf, &required);
    if (err == ESP_OK && required > 1) {
        buf[buf_size - 1] = '\0';
        SR_LOGI(TAG, "NVS override applied: %s", key);
    } else {
        strncpy(buf, default_val, buf_size - 1);
        buf[buf_size - 1] = '\0';
    }
}

static void apply_defaults(void)
{
    strncpy(s_wifi_ssid,      WIFI_SSID,      sizeof(s_wifi_ssid)      - 1);
    strncpy(s_wifi_password,  WIFI_PASSWORD,  sizeof(s_wifi_password)  - 1);
    strncpy(s_server_ip,      SERVER_IP,      sizeof(s_server_ip)      - 1);
    strncpy(s_client_id,      CLIENT_ID,      sizeof(s_client_id)      - 1);
    strncpy(s_client_name,    CLIENT_NAME,    sizeof(s_client_name)    - 1);
    strncpy(s_encryption_key, ENCRYPTION_KEY, sizeof(s_encryption_key) - 1);
    s_wifi_ssid[sizeof(s_wifi_ssid) - 1]           = '\0';
    s_wifi_password[sizeof(s_wifi_password) - 1]   = '\0';
    s_server_ip[sizeof(s_server_ip) - 1]           = '\0';
    s_client_id[sizeof(s_client_id) - 1]           = '\0';
    s_client_name[sizeof(s_client_name) - 1]       = '\0';
    s_encryption_key[sizeof(s_encryption_key) - 1] = '\0';
    s_max_power_w = MAX_POWER_W;
}

void config_manager_init(void)
{
    // Arduino framework may have already initialised NVS — handle gracefully.
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        SR_LOGW(TAG, "NVS partition corrupted or schema changed — erasing");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_ERROR_CHECK(err);
    }

    apply_defaults();

    nvs_handle_t handle;
    err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
    if (err != ESP_OK) {
        SR_LOGI(TAG, "NVS namespace '%s' not found — using config.h defaults", NVS_NAMESPACE);
        return;
    }

    load_nvs_string(handle, "wifi_ssid",   s_wifi_ssid,      sizeof(s_wifi_ssid),      WIFI_SSID);
    load_nvs_string(handle, "wifi_pass",   s_wifi_password,  sizeof(s_wifi_password),  WIFI_PASSWORD);
    load_nvs_string(handle, "server_ip",   s_server_ip,      sizeof(s_server_ip),      SERVER_IP);
    load_nvs_string(handle, "client_id",   s_client_id,      sizeof(s_client_id),      CLIENT_ID);
    load_nvs_string(handle, "client_name", s_client_name,    sizeof(s_client_name),    CLIENT_NAME);
    load_nvs_string(handle, "enc_key",     s_encryption_key, sizeof(s_encryption_key), ENCRYPTION_KEY);

    int32_t nvs_max_power = 0;
    if (nvs_get_i32(handle, "max_power", &nvs_max_power) == ESP_OK && nvs_max_power > 0) {
        s_max_power_w = (int)nvs_max_power;
        SR_LOGI(TAG, "NVS override applied: max_power = %d W", s_max_power_w);
    }
    nvs_close(handle);
}

const char *config_get_wifi_ssid(void)      { return s_wifi_ssid; }
const char *config_get_wifi_password(void)  { return s_wifi_password; }
const char *config_get_server_ip(void)      { return s_server_ip; }
const char *config_get_client_id(void)      { return s_client_id; }
const char *config_get_client_name(void)    { return s_client_name; }
const char *config_get_encryption_key(void) { return s_encryption_key; }
int         config_get_max_power(void)      { return s_max_power_w; }

void config_set_max_power(int watts)
{
    if (watts <= 0) return;
    s_max_power_w = watts;
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        SR_LOGE(TAG, "Cannot open NVS for writing: err=%d", (int)err);
        return;
    }
    nvs_set_i32(handle, "max_power", (int32_t)watts);
    nvs_commit(handle);
    nvs_close(handle);
    SR_LOGI(TAG, "max_power persisted to NVS: %d W", watts);
}
