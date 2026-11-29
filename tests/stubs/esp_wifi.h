// Host stand-in for the few ESP-IDF Wi-Fi types csi_core.h touches.
#pragma once
#include <cstdint>
typedef struct { int8_t rssi; int rate; int8_t noise_floor; int channel; uint32_t timestamp; int sig_len; int cur_bb_format; } wifi_pkt_rx_ctrl_t;
typedef struct { wifi_pkt_rx_ctrl_t rx_ctrl; uint8_t mac[6]; int8_t *buf; uint16_t len; bool first_word_invalid; } wifi_csi_info_t;
typedef struct { bool enable, acquire_csi_legacy, acquire_csi_ht20, acquire_csi_ht40, acquire_csi_su; int acquire_csi_he_stbc; } wifi_csi_config_t;
typedef void (*wifi_csi_cb_t)(void *, wifi_csi_info_t *);
static inline int esp_wifi_set_csi_config(wifi_csi_config_t *) { return 0; }
static inline int esp_wifi_set_csi_rx_cb(wifi_csi_cb_t, void *) { return 0; }
static inline int esp_wifi_set_csi(bool) { return 0; }
