#pragma once
#define ESP_OK 0
#define WIFI_IF_STA 0
#define WIFI_STORAGE_RAM 0
struct wifi_config_t { struct { uint8_t ssid[32], password[64]; } sta; };
inline int esp_wifi_get_config(int, wifi_config_t *) { return 1; }
inline void esp_wifi_set_storage(int) {}
