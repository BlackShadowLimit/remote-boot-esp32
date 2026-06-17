#include "nvs_flash.h"
#include "nvs.h"
#include "esp_err.h"
#include "esp_log.h"
#include <stddef.h>
#include <stdio.h>
#include "storage.h"

static const char *TAG = "storage_component";
static const char *NVS_NAMESPACE = "rt_boot_space";
static const char *WOL_LOG_KEY = "lastWolTime";

esp_err_t initNvsStorage(void) {
	ESP_LOGI(TAG, "Initializing NVS Flash for RF calibration data...");

	esp_err_t ret = nvs_flash_init();

	if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		ESP_LOGW(TAG, "NVS Flash damaged or upgraded! Erasing and retrying...");
		ESP_ERROR_CHECK(nvs_flash_erase());
		ret = nvs_flash_init();
	}

	ESP_ERROR_CHECK(ret);
	ESP_LOGI(TAG, "NAS Flash initialized successfully.");
	return ESP_OK;
}

esp_err_t storageWriteWolLog(const char *timestamp) {
	nvs_handle_t handle;
	esp_err_t err;

	err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
	if (err != ESP_OK) {
		ESP_LOGW(TAG, "ERROR (%s) opening NVS handle!", esp_err_to_name(err));
		return err;
	}

	err = nvs_set_str(handle, WOL_LOG_KEY, timestamp);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Failed to write Wol timestamp!");
		nvs_close(handle);
		return err;
	}

	err = nvs_commit(handle);
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "Nvs commit failed!");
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
		snprintf(buf, maxLen, "No log record found.");
		err = ESP_OK;
	} else if (err != ESP_OK) {
		ESP_LOGE(TAG, "Error (%s) reading WoL timestamp!", esp_err_to_name(err));
	}

	nvs_close(handle);
	return err;
}
