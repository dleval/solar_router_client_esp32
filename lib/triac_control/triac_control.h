#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void triac_init(void);
void triac_set_total_power_w(int watts);
void triac_reset(void);
bool triac_get_zc_alarm_status(void);

#ifdef __cplusplus
}
#endif
