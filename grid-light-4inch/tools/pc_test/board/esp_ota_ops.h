#pragma once
struct esp_partition_t { char label[8]; };
enum esp_ota_img_states_t { ESP_OTA_IMG_VALID, ESP_OTA_IMG_PENDING_VERIFY };
inline esp_partition_t pcPart = {"app0"};
inline const esp_partition_t *esp_ota_get_running_partition() { return &pcPart; }
inline const esp_partition_t *esp_ota_get_last_invalid_partition() { return nullptr; }
inline int esp_ota_get_state_partition(const esp_partition_t *, esp_ota_img_states_t *s) { *s = ESP_OTA_IMG_VALID; return 0; }
inline void esp_ota_mark_app_valid_cancel_rollback() {}
inline void esp_ota_mark_app_invalid_rollback_and_reboot() {}
