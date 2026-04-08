#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

bool    network_init(void);
bool    network_is_connected(void);
bool    network_wait_connected(uint32_t timeout_ms);
void    network_deinit(void);
int8_t  network_get_rssi(void);

#ifdef __cplusplus
}
#endif
