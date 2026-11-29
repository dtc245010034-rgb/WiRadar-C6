#pragma once
#include <cstdint>
typedef void *esp_ping_handle_t;
#define ESP_IPADDR_TYPE_V4 0
struct esp_ping_config_t { int count, interval_ms, task_stack_size, data_size; struct { struct { struct { uint32_t addr; } ip4; } u_addr; int type; } target_addr; };
struct esp_ping_callbacks_t { int unused; };
#define ESP_PING_DEFAULT_CONFIG() (esp_ping_config_t{})
static inline int esp_ping_new_session(esp_ping_config_t *, esp_ping_callbacks_t *, esp_ping_handle_t *) { return 0; }
static inline int esp_ping_start(esp_ping_handle_t) { return 0; }
static inline int esp_ping_stop(esp_ping_handle_t) { return 0; }
static inline int esp_ping_delete_session(esp_ping_handle_t) { return 0; }
