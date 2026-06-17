#include "esp_log.h"
#include "system.h"
#include "networks.h"

static const char *TAG = "main_app";

void app_main(void) {
	ESP_LOGI(TAG, "=========================================");
    ESP_LOGI(TAG, "  Remote Boot Firmware Booting...        ");
    ESP_LOGI(TAG, "=========================================");

	if (initSystemCore() != ESP_OK) {
		ESP_LOGE(TAG, "System core initialization failed! Halted.");
		return;
	}

	if (initWifiNetwork() != ESP_OK) {
		ESP_LOGE(TAG, "Wi-Fi network initialization failed! Halted.");
		return;
	}

	ESP_LOGI(TAG, "Main initialization flow finished smotthly.");
}
