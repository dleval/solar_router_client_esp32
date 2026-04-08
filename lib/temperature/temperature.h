#pragma once
#include "config.h"

#ifdef __cplusplus
extern "C" {
#endif

#if NUM_TEMP_SENSORS > 0
void  temperature_init(void);
float temperature_get_max_celsius(void);
void  temperature_task(void *pvParameters);
#else
static inline void  temperature_init(void)            {}
static inline float temperature_get_max_celsius(void) { return 0.0f; }
#endif

#ifdef __cplusplus
}
#endif
