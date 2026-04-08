// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

#include <stdio.h>

#define SR_LOG_NONE    0
#define SR_LOG_ERROR   1
#define SR_LOG_WARN    2
#define SR_LOG_INFO    3
#define SR_LOG_DEBUG   4

// Global default — override in config.h with:
//   #define SR_LOG_LEVEL_DEFAULT SR_LOG_DEBUG
#ifndef SR_LOG_LEVEL_DEFAULT
#define SR_LOG_LEVEL_DEFAULT SR_LOG_INFO
#endif

// Per-module override — define SR_LOG_LEVEL in your .cpp BEFORE any #include:
//
//   #define SR_LOG_LEVEL SR_LOG_DEBUG
//   #include <Arduino.h>
//   #include "sr_log.h"
//   ...
//
// If not defined, falls back to SR_LOG_LEVEL_DEFAULT.
#ifndef SR_LOG_LEVEL
#define SR_LOG_LEVEL SR_LOG_LEVEL_DEFAULT
#endif

#define SR_LOGE(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_ERROR) printf("[E][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
#define SR_LOGW(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_WARN)  printf("[W][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
#define SR_LOGI(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_INFO)  printf("[I][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
#define SR_LOGD(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_DEBUG) printf("[D][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
