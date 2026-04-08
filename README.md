# Solar Router — ESP32 Client

[![PlatformIO](https://img.shields.io/badge/PlatformIO-ESP32-orange)](https://platformio.org/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-teal)](https://docs.platformio.org/en/latest/frameworks/arduino.html)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

ESP32 firmware for a **solar router client**. The device connects to a solar router server over UDP, receives real-time power allocation messages, and drives a dimmer or triac to route surplus solar energy into a resistive load (water heater, boiler, etc.).

> **Related project:** [solar-router server](https://github.com/dleval/solar-router) — the server side that monitors solar production and dispatches allocation messages to clients.

---

## Features

- **Encrypted UDP communication** — AES-128-CBC + HMAC-SHA256 (shared key)
- **Wi-Fi STA** with automatic reconnection and reboot watchdog
- **Pluggable triac driver** — selected at compile-time via `config.h`:
  - `TRIAC_DRIVER_DIRECT` — direct GPIO zero-crossing + phase-angle firing
  - `TRIAC_DRIVER_I2C` — [RBDimmer DimmerLink](https://www.rbdimmer.com/docs/dimmerlink-I2CCommunication) I2C controller
- **NTC temperature monitoring** via ADC (up to 2 sensors) with Steinhart-Hart β formula
- **Safety watchdog** — trips load on over-temperature, server timeout, or ZC alarm
- **NVS runtime overrides** — key parameters (Wi-Fi, server IP, encryption key, max power) can be changed without reflashing
- **FreeRTOS** multi-task architecture (supervision, network, comm-rx, triac, temperature)

---

## Hardware Requirements

| Component | Details |
|---|---|
| MCU | ESP32 (tested on ESP32-WROOM-32) |
| Dimmer | [RBDimmer DimmerLink](https://www.rbdimmer.com) (I2C driver) **or** custom GPIO zero-crossing circuit (Direct driver) |
| NTC thermistors | 10 kΩ NTC + 10 kΩ series resistor on GPIO34 / GPIO35 (optional) |
| Power supply | 3.3 V regulated |

---

## Project Structure

```
solar_router_esp32/
├── include/
│   ├── config.h            # Your local config (⚠ not committed — copy from config_example.h)
│   └── config_example.h    # Template — copy to config.h and edit
├── src/
│   └── main.cpp            # Arduino setup()/loop(), FreeRTOS task creation
└── lib/
    ├── config_manager/     # NVS read/write + compile-time fallback
    ├── crypto/             # AES-128-CBC + HMAC-SHA256 (C, mbedTLS)
    ├── network/
    │   ├── network.cpp     # Wi-Fi STA singleton
    │   ├── communication.cpp  # UDP socket, encrypt/decrypt, alloc queue
    │   └── telemetry_client.cpp  # Thread-safe telemetry data store
    ├── power/              # Energy accumulation, max-power enforcement
    ├── sr_log/             # Lightweight logging macros (header-only)
    ├── temperature/        # ADC NTC sampling, sliding average, Steinhart-Hart
    └── triac_control/
        ├── triac_control.h     # C++ template + 2 explicit specialisations
        ├── triac_direct.cpp    # Direct GPIO driver (stub — TODO)
        └── triac_i2c.cpp       # DimmerLink I2C driver
```

---

## Getting Started

### 1. Prerequisites

- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- ESP32 Arduino core — installed automatically by PlatformIO

### 2. Configure

```bash
cp include/config_example.h include/config.h
```

Edit `include/config.h` — at minimum:

| Symbol | Description |
|---|---|
| `WIFI_SSID` / `WIFI_PASSWORD` | Your Wi-Fi network |
| `SERVER_IP` | IP address of the solar router server |
| `ENCRYPTION_KEY` | 64 hex chars — must match the server key |
| `MAX_POWER_W` | Maximum load power in watts |
| `TRIAC_DRIVER` | `0` = Direct GPIO, `1` = DimmerLink I2C |

### 3. Build & Flash

```bash
# Build
pio run

# Flash
pio run --target upload

# Monitor serial output
pio device monitor
```

---

## Triac Driver Selection

The driver backend is chosen at compile-time using a C++ explicit template specialisation:

```cpp
// include/config.h
#define TRIAC_DRIVER  TRIAC_DRIVER_I2C   // or TRIAC_DRIVER_DIRECT
```

Both drivers implement the same interface (`init`, `setTotalPowerW`, `reset`, `zcAlarmStatus`) through `TriacControlImpl`, which is a type alias resolved at compile time:

```cpp
using TriacControlImpl = TriacControl<TRIAC_DRIVER>;
```

### DimmerLink I2C driver

Tested with [RBDimmer DimmerLink](https://www.rbdimmer.com/docs/dimmerlink-I2CCommunication).

> **Important:** The DimmerLink ships with UART mode enabled. Send the `SWITCH_I2C` UART command once before using this driver.

Additional parameters in `config.h`:

```cpp
#define TRIAC_I2C_SDA    21      // GPIO SDA
#define TRIAC_I2C_SCL    22      // GPIO SCL
#define TRIAC_I2C_ADDR   0x50   // DimmerLink I2C address
#define TRIAC_I2C_CURVE  0      // 0=LINEAR  1=RMS  2=LOG
```

### Direct GPIO driver

Stub only — zero-crossing interrupt and phase-angle timer are **not yet implemented**. Contributions welcome.

---

## Communication Protocol

The client exchanges UDP messages with the server:

| Direction | Message | Description |
|---|---|---|
| Client → Server | `register` | Announces the client (ID, name, type, max power) |
| Client → Server | `telemetry` | Periodic power/energy/state report |
| Server → Client | `allocation` | Allowed power (W) + optional sleep signal |

All messages are JSON, encrypted with AES-128-CBC and authenticated with HMAC-SHA256.

---

## NVS Runtime Configuration

Key parameters can be overridden at runtime without reflashing by writing to the ESP32 NVS partition. The following keys are supported:

| NVS key | Default (config.h) |
|---|---|
| `wifi_ssid` | `WIFI_SSID` |
| `wifi_pass` | `WIFI_PASSWORD` |
| `server_ip` | `SERVER_IP` |
| `client_id` | `CLIENT_ID` |
| `client_name` | `CLIENT_NAME` |
| `enc_key` | `ENCRYPTION_KEY` |
| `max_power` | `MAX_POWER_W` |

---

## License

MIT — see [LICENSE](LICENSE).  
Copyright (c) 2026 David Leval
