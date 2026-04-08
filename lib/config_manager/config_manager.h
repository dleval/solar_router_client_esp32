#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise the config manager.
 *
 * Reads overridable parameters from NVS (namespace "power_client").
 * Falls back to the compile-time values in config.h when an NVS key is absent.
 * Must be called before any config_get_*() function.
 *
 * NVS keys (all stored as strings):
 *   "wifi_ssid"   — Wi-Fi SSID
 *   "wifi_pass"   — Wi-Fi password
 *   "server_ip"   — Server IPv4 address (dotted-decimal)
 *   "client_id"   — Client identifier string
 *   "client_name" — Human-readable client name
 *   "enc_key"     — 64-char hex encryption key
 *
 * NVS keys (stored as int32):
 *   "max_power"   — Maximum power in Watts (server-side override)
 */
void config_manager_init(void);

const char *config_get_wifi_ssid(void);
const char *config_get_wifi_password(void);
const char *config_get_server_ip(void);
const char *config_get_client_id(void);
const char *config_get_client_name(void);
const char *config_get_encryption_key(void);

/** @brief Return the max power in Watts (NVS override or MAX_POWER_W from config.h). */
int config_get_max_power(void);

/** @brief Persist a new max power value to NVS key "max_power". */
void config_set_max_power(int watts);

#ifdef __cplusplus
}
#endif
