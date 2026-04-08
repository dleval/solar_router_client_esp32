#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void power_init(void);
void power_set_w(int watts);
void power_reset(void);
int  power_get_w(void);
int  power_get_energy_wh(void);

#ifdef __cplusplus
}
#endif
