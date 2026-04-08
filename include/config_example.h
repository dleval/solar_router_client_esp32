// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

// =============================================================================
//  WiFi
//  (overridable at runtime via NVS keys: "wifi_ssid", "wifi_pass")
// =============================================================================
#define WIFI_SSID       "your_ssid"
#define WIFI_PASSWORD   "your_password"

// =============================================================================
//  Server
//  (overridable at runtime via NVS key: "server_ip")
// =============================================================================
#define SERVER_IP   "192.168.1.100"
// Port the server listens on for client messages (register / telemetry)
#define CLIENT_PORT 5005
// Port this device binds to for incoming allocation messages from the server
#define DIRECT_PORT 5006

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
    "0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20"

// =============================================================================
//  Temperature sensors  (NTC thermistors via ADC1)
//  Set NUM_TEMP_SENSORS to 0 to disable temperature monitoring entirely.
//
//  GPIO pin mapping (examples per variant):
//  ┌───────────┬───────────┬──────────────┐
//  │ Variant   │ PIN_0     │ PIN_1        │
//  ├───────────┼───────────┼──────────────┤
//  │ ESP32     │ GPIO34    │ GPIO35       │
//  │ ESP32-S3  │ GPIO1     │ GPIO2        │
//  │ ESP32-C3  │ GPIO0     │ GPIO1        │
//  │ ESP32-C6  │ GPIO0     │ GPIO1        │
//  └───────────┴───────────┴──────────────┘
// =============================================================================
#define NUM_TEMP_SENSORS  2
#define TEMP_ADC_PIN_0    34   // GPIO34 (ADC1_CH6) on ESP32
#define TEMP_ADC_PIN_1    35   // GPIO35 (ADC1_CH7) on ESP32

#define NTC_BETA_VALUE           3950       // Coefficient β of the NTC
#define NTC_NOMINAL_RESISTANCE   10000      // NTC resistance at 25 °C (Ω)
#define NTC_NOMINAL_TEMP_K       298.15f    // 25 °C in Kelvin
// Series resistor in the voltage-divider (NTC between ADC pin and GND,
// series resistor between VCC and ADC pin).
#define TEMP_SERIES_RESISTOR     10000      // Ω
#define TEMP_SAMPLE_PERIOD_MS    200        // Sampling interval (ms)

// =============================================================================
//  Triac driver backend
//  TRIAC_DRIVER_DIRECT (0) — GPIO zero-crossing + phase-angle firing
//  TRIAC_DRIVER_I2C    (1) — I2C-based power controller
//  See lib/triac_control/triac_control.h for driver constants.
// =============================================================================
#define TRIAC_DRIVER  1   // TRIAC_DRIVER_I2C

// =============================================================================
//  DimmerLink I2C configuration  (used when TRIAC_DRIVER == TRIAC_DRIVER_I2C)
//  Dimming curve: 0 = LINEAR (universal)
//                1 = RMS    (incandescent / halogen)
//                2 = LOG    (LED, matches eye perception)
// =============================================================================
#define TRIAC_I2C_SDA        21      // GPIO SDA (ESP32 default)
#define TRIAC_I2C_SCL        22      // GPIO SCL (ESP32 default)
#define TRIAC_I2C_ADDR       0x50    // DimmerLink default address
#define TRIAC_I2C_CURVE      0       // 0 = LINEAR

// =============================================================================
//  Safety thresholds
// =============================================================================
#define TRIAC_MAX_TEMP_C      80        // Over-temperature trip point (°C)
#define ALLOCATION_TIMEOUT_MS 30000     // Silence from server → fault (ms)

// =============================================================================
//  Timing
// =============================================================================
#define REGISTER_INTERVAL_MS  60000     // Re-register with server (ms)
#define DATA_SEND_INTERVAL_MS 5000      // Telemetry send interval (ms)

// =============================================================================
//  Power control
// =============================================================================
#define MIN_POWER_THRESHOLD   0         // Minimum meaningful power (W)
#define HYSTERESIS            50        // Dead-band to prevent rapid toggling (W)

// =============================================================================
//  Logging (sr_log)
//  Levels: SR_LOG_NONE=0  SR_LOG_ERROR=1  SR_LOG_WARN=2  SR_LOG_INFO=3  SR_LOG_DEBUG=4
// =============================================================================
#define SR_LOG_LEVEL_DEFAULT    SR_LOG_INFO   // Global default

// Per-module overrides (uncomment and adjust as needed):
// #define SR_LOG_LEVEL SR_LOG_DEBUG   // set in each .c before #include "sr_log.h"
