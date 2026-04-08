// SPDX-License-Identifier: MIT
// Copyright (c) 2026 David Leval

#pragma once

#include <stdio.h>

#define SR_LOG_NONE    0
#define SR_LOG_ERROR   1
#define SR_LOG_WARN    2
#define SR_LOG_INFO    3
#define SR_LOG_DEBUG   4

#ifndef SR_LOG_LEVEL_DEFAULT
#define SR_LOG_LEVEL_DEFAULT SR_LOG_INFO
#endif

#ifndef SR_LOG_LEVEL
#define SR_LOG_LEVEL SR_LOG_LEVEL_DEFAULT
#endif

#define SR_LOGE(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_ERROR) printf("[E][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
#define SR_LOGW(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_WARN)  printf("[W][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
#define SR_LOGI(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_INFO)  printf("[I][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
#define SR_LOGD(tag, fmt, ...) do { if ((SR_LOG_LEVEL) >= SR_LOG_DEBUG) printf("[D][%s] " fmt "\n", (tag), ##__VA_ARGS__); } while (0)
