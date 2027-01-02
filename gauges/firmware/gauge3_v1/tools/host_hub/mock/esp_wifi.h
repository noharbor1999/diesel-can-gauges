#pragma once
#include <stdint.h>
enum { WIFI_SECOND_CHAN_NONE, WIFI_IF_STA }; inline void esp_wifi_set_channel(int, int) {}
inline int8_t& mock_tx_q() { static int8_t q = 80; return q; }
inline int esp_wifi_set_max_tx_power(int8_t q) { mock_tx_q() = q; return 0; }
inline int esp_wifi_get_max_tx_power(int8_t* q) { *q = mock_tx_q(); return 0; }
