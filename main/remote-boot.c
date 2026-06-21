#include "esp_log.h"
#include "system.h"
#include "networks.h"

static const char *TAG = "main_app";

void app_main(void) {
	ESP_LOGI(TAG, "=========================================");
    ESP_LOGI(TAG, "   Initializing Rmote Boot Firmware...   ");
    ESP_LOGI(TAG, "=========================================");

	if (initSystemCore() != ESP_OK) {
		ESP_LOGE(TAG, "System core initialization failed! Aborting.");
		return;
	}

	if (initWifiNetwork() != ESP_OK) {
		ESP_LOGE(TAG, "Wi-Fi network initialization failed! Aborting");
		return;
	}

	ESP_LOGI(TAG, "System initialization completed successfully");
}
