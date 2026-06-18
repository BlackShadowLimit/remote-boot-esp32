#include <string.h>
#include "esp_err.h"
#include "esp_event_base.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi_types_generic.h"
#include "portmacro.h"
#include "sdkconfig.h"
#include "networks.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "telegram.h"
#include "system.h"

static const char *TAG = "networks_component";
static int s_retry_num = 0;
static TaskHandle_t s_tg_task_handle = NULL;

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "Wi-Fi driver started. Connecting to AP...");
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        esp_event_post(SYS_MONITOR_EVENT_BASE, SYS_MONITOR_NET_DOWN, NULL, 0, portMAX_DELAY);

		if (s_retry_num < MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGW(TAG, "Connect failed. Retrying to AP (%d/%d)...", s_retry_num, MAXIMUM_RETRY);
        } else {
            ESP_LOGE(TAG, "Failed to connect to AP after max retries.");
        }
    } 
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t*) event_data;

		esp_event_post(SYS_MONITOR_EVENT_BASE, SYS_MONITOR_NET_UP, NULL, 0, portMAX_DELAY);
        ESP_LOGI(TAG, "Successfully connected! Got IP:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;

		if (s_tg_task_handle == NULL) {
			ESP_LOGI(TAG, "Createing FreeRTOS Telegram Long Polling Task...");
			xTaskCreate(
				telegram_long_polling_task,
				"telegram_task",
				8192,
				NULL,
				5,
				&s_tg_task_handle
			);
		}
    }
}

esp_err_t initWifiNetwork(void) {
    ESP_LOGI(TAG, "Initializing Wi-Fi Station Mode...");

    ESP_ERROR_CHECK(esp_netif_init());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = CONFIG_CUSTOM_WIFI_SSID,
            .password = CONFIG_CUSTOM_WIFI_PASSWORD,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));

    ESP_ERROR_CHECK(esp_wifi_start());
    s_retry_num = 0;

    ESP_LOGI(TAG, "Wi-Fi Station configuration finished.");
    return ESP_OK;
}
