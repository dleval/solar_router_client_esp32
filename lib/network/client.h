#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int  power_w;
    int  energy_wh;
    char state[16]; // "idle" | "charging" | "error"
} client_data_t;

void    client_init(void);
void    client_set_data(int power_w, int energy_wh, const char *state);
void    client_get_data(client_data_t *out);
void    client_update_last_alloc_time(void);
int64_t client_get_last_alloc_ms(void);
int     client_get_max_power(void);
void    client_set_max_power(int watts);

#ifdef __cplusplus
}
#endif
