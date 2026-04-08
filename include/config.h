#pragma once

// =============================================================================
//  WiFi
//  (overridable at runtime via NVS keys: "wifi_ssid", "wifi_pass")
// =============================================================================
#define WIFI_SSID       "Minounoute"
#define WIFI_PASSWORD   "davmo8191"

// =============================================================================
//  Server
//  (overridable at runtime via NVS key: "server_ip")
// =============================================================================
#define SERVER_IP   "192.168.1.67"
// Port the server listens on for client messages (register / telemetry)
#define CLIENT_PORT 5556
// Port this device binds to for incoming allocation messages from the server
#define DIRECT_PORT 6543  // Set to 0 for auto-assignment, or specify a port (e.g., 6000)

// =============================================================================
//  Client identity
//  (overridable at runtime via NVS keys: "client_id", "client_name")
// =============================================================================
#define CLIENT_ID   "esp32_client_1"
#define CLIENT_NAME "ESP32 Power Client"
#define CLIENT_TYPE "charge_controller"
// Maximum instantaneous power this device can draw (Watts)
#define MAX_POWER_W 3000

// =============================================================================
//  Crypto
//  (overridable at runtime via NVS key: "enc_key")
//  Must be exactly 64 hex characters (32 bytes):
//    bytes  0-15 → AES-128 key
//    bytes 16-31 → HMAC-SHA256 key
// =============================================================================
#define ENCRYPTION_KEY \
    "e1888476f46e78ea1cda7ade580618d773926fb04e47bcd82dafe4f9351ef745"

// =============================================================================
//  Temperature sensors  (NTC thermistors via ADC1)
//  Set NUM_TEMP_SENSORS to 0 to disable temperature monitoring entirely.
//
//  ADC channel → GPIO mapping (examples per variant):
//  ┌───────────┬───────────┬──────────────┬──────────────┐
//  │ Variant   │ CH0 GPIO  │ CH1 GPIO     │ Notes        │
//  ├───────────┼───────────┼──────────────┼──────────────┤
//  │ ESP32     │ GPIO34    │ GPIO35       │ CH6, CH7     │
//  │ ESP32-S3  │ GPIO1     │ GPIO2        │ CH0, CH1     │
//  │ ESP32-C3  │ GPIO0     │ GPIO1        │ CH0, CH1     │
//  │ ESP32-C6  │ GPIO0     │ GPIO1        │ CH0, CH1     │
//  └───────────┴───────────┴──────────────┴──────────────┘
//  Use numeric channel IDs (0-9) — cast to adc_channel_t internally.
// =============================================================================
#define NUM_TEMP_SENSORS     1
#define TEMP_ADC_CHANNEL_0   6    // ADC1_CH6  (GPIO34 on ESP32)
#define TEMP_ADC_CHANNEL_1   7    // ADC1_CH7  (GPIO35 on ESP32)

#define NTC_BETA_VALUE           3950       // Coefficient β of the NTC
#define NTC_NOMINAL_RESISTANCE   10000      // NTC resistance at 25 °C (Ω)
#define NTC_NOMINAL_TEMP_K       298.15f    // 25 °C in Kelvin
// Series resistor in the voltage-divider (NTC between ADC pin and GND,
// series resistor between VCC and ADC pin).
#define TEMP_SERIES_RESISTOR     10000      // Ω
#define TEMP_SAMPLE_PERIOD_MS    200        // Sampling interval (ms)

// =============================================================================
//  Safety thresholds
// =============================================================================
#define TRIAC_MAX_TEMP_C      80        // Over-temperature trip point (°C)
#define ALLOCATION_TIMEOUT_MS 30000     // Silence from server → fault (ms)

// =============================================================================
//  Timing
// =============================================================================
#define REGISTER_INTERVAL_MS  20000     // Re-register with server (ms)
#define DATA_SEND_INTERVAL_MS 5000      // Telemetry send interval (ms)

// =============================================================================
//  Power control
// =============================================================================
#define MIN_POWER_THRESHOLD   0         // Minimum meaningful power (W)
#define HYSTERESIS            50        // Dead-band to prevent rapid toggling (W)
