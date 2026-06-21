#include "esp_event.h"
#include "esp_log.h"
#include "stdio.h"
#include "storage.h"
#include <esp_err.h>
#include <esp_event_base.h>
#include "esp_system.h"
#include "system.h"

static const char *TAG = "System";
static TaskHandle_t s_wd_task_handle = NULL;

ESP_EVENT_DEFINE_BASE(SYS_MONITOR_EVENT_BASE);

static void watchingDogTask (void *pvParameters) {
	ESP_LOGW(TAG, "[WDT] Network interface down detected. Starting 3-minute grace period...");
	vTaskDelay(pdMS_TO_TICKS(180000));

	ESP_LOGE(TAG, "[WDT] Watchdog timer expired. Initiating system reboot...");
	esp_restart();
}

static void sysMonitorEventHandler(void *handler_args, esp_event_base_t event_base, int32_t event_id, void *event_data) {
	if (event_base == SYS_MONITOR_EVENT_BASE) {
		if (event_id == SYS_MONITOR_NET_DOWN) {
			if (s_wd_task_handle == NULL) {
				xTaskCreate(watchingDogTask, "sys_net_wdt", 2048, NULL, 3, &s_wd_task_handle);			}
		} else if (event_id == SYS_MONITOR_NET_UP){
			if (s_wd_task_handle != NULL) {
				ESP_LOGI(TAG, "[WDT] Network connection recovered. Resetting watchdog timer.");
				vTaskDelete(s_wd_task_handle);
				s_wd_task_handle = NULL;
			}
		}
	}
}

esp_err_t initSystemCore(void) {
	ESP_LOGI(TAG, "[Init] Initializing system core modules...");

	esp_err_t err = initNvsStorage();
	if (err != ESP_OK) {
		ESP_LOGE(TAG, "[Init] Dependency failure: NVS storage initialization failed.");
		return err;
	}

	err = esp_event_loop_create_default();
	if (err == ESP_ERR_INVALID_STATE) {
		ESP_LOGW(TAG, "[Init] Default event loop already initialized.");
	} else if (err != ESP_OK) {
		ESP_LOGE(TAG, "[Init] Failed to create default event loop: %s", esp_err_to_name(err));
		return err;
	}

	ESP_ERROR_CHECK(esp_event_handler_instance_register(SYS_MONITOR_EVENT_BASE, ESP_EVENT_ANY_ID, &sysMonitorEventHandler, NULL, NULL));

	ESP_LOGI(TAG, "[Init] System core and dependencies initialization completed successfully.");
	return ESP_OK;
}
