#pragma once
#include <stdint.h>
#include <stddef.h>
#define ESP_OK 0
struct esp_now_peer_info_t { uint8_t peer_addr[6]; uint8_t channel; int ifidx; bool encrypt; };
inline int esp_now_init() { return 0; } inline void esp_now_add_peer(esp_now_peer_info_t*) {} void esp_now_send(const uint8_t*, const uint8_t* d, size_t n);
