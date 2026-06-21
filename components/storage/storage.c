#include "nvs_flash.h"
#include "esp_err.h"
#include "esp_log.h"
#include <stddef.h>
#include "storage.h"

static const char *TAG = "Storage";

esp_err_t initNvsStorage(void) {
	ESP_LOGI(TAG, "[Init] Initializing NVS flash partitions for system data...");

	esp_err_t ret = nvs_flash_init();

	if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		ESP_LOGW(TAG, "[Init] NVS partition truncated or upgraded. Erasing and retrying...");
		ESP_ERROR_CHECK(nvs_flash_erase());
		ret = nvs_flash_init();
	}

	ESP_ERROR_CHECK(ret);
	ESP_LOGI(TAG, "[Init] NVS flash initialization completed successfully.");
	return ESP_OK;
}
