#include "nvs_flash.h"
#include "nvs.h"
#include "esp_err.h"
#include "esp_log.h"
#include <stddef.h>
#include <stdio.h>
#include "storage.h"

static const char *TAG = "Storage";
static const char *NVS_NAMESPACE = "rt_boot_space";
static const char *WOL_LOG_KEY = "lastWolTime";

esp_err_t initNvsStorage(void) {
	ESP_LOGI(TAG, "[Init] Initializing NVS flash partitions for system data...");

	esp_err_t ret = nvs_flash_init();

	if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		ESP_LOGW(TAG, "[Init] NVS partition truncated or upgraded. Erasing and retrying...");
		ESP_ERROR_CHECK(nvs_flash_erase());
		ret = nvs_flash_init();
	}

	ESP_ERROR_CHECK(ret);
	ESP_LOGI(TAG, "[Init] NAS flash initialization completed successfully.");
	return ESP_OK;
}

esp_err_t storageWriteWolLog(const char *timestamp) {
	nvs_handle_t handle;
	esp_err_t err;

	err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
	if (err != ESP_OK) {
		ESP_LOGW(TAG, "[NVS] Failed to open NVS handle: %s", esp_err_to_name(err));
		return err;
	}

	err = nvs_set_str(handle, WOL_LOG_KEY, timestamp);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "[NVS] Failed to write WoL timestamp key to storage!");
		nvs_close(handle);
		return err;
	}

	err = nvs_commit(handle);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "[NVS] Nvs commit execution failed: %s", esp_err_to_name(err));
	}

	nvs_close(handle);
	return err;
}

esp_err_t storageReadLastWolLog(char *buf, size_t maxLen) {
	nvs_handle_t handle;
	esp_err_t err;

	err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
	if (err != ESP_OK)
		return err;

	size_t requiredSize = maxLen;
	err = nvs_get_str(handle, WOL_LOG_KEY, buf, &requiredSize);

	if (err == ESP_ERR_NVS_NOT_FOUND) {
		snprintf(buf, maxLen, "No record found.");
		err = ESP_OK;
	} else if (err != ESP_OK) {
		ESP_LOGE(TAG, "[NVS] Failed to read WoL timestamp from storage: %s", esp_err_to_name(err));
	}

	nvs_close(handle);
	return err;
}
