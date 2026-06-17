#include "esp_event.h"
#include "esp_log.h"
#include "storage.h"
#include <esp_err.h>
#include "system.h"

static const char *TAG = "system_component";

esp_err_t initSystemCore(void) {
	ESP_LOGI(TAG, "Starting System Core Initialization...");

	esp_err_t err = initNvsStorage();
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Dependency failure: NVS Storage initialization faild!");
		return err;
	}

	err = esp_event_loop_create_default();
	if (err == ESP_ERR_INVALID_STATE) {
		ESP_LOGW(TAG, "Default event loop already initialized.");
		return  ESP_OK;
	} else if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to create default event loop: %s", esp_err_to_name(err));
		return err;
	}

	ESP_LOGI(TAG, "System Core and dependencies initialized successfully.");
	return ESP_OK;
}
