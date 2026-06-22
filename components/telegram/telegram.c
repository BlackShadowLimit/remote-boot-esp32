#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h" 
#include "cJSON.h"
#include "telegram.h"
#include "esp_netif.h"

static const char *TAG = "Telegram";
static telegram_bot_config_t s_bot_config = {0};
static char responseBuffer[2048];
static int64_t g_last_update_id = 0;
static int responseLen = 0;

typedef struct {
	const char *cmd_str;
	tg_cmd_t cmd_enum;
} cmd_lookup_t;

static const cmd_lookup_t g_cmd_table[] = {
	{"/boot", TG_CMD_BOOT},
	{"/status", TG_CMD_STATUS},
	{"/alive", TG_CMD_ALIVE}
};


static esp_err_t httpClientEventHandler(esp_http_client_event_handle_t evt) {
	if (evt -> event_id == HTTP_EVENT_ON_DATA) {
		if (responseLen + evt -> data_len < sizeof(responseBuffer) - 1) {
			memcpy(responseBuffer + responseLen, evt -> data, evt -> data_len);
			responseLen += evt -> data_len;
			responseBuffer[responseLen] = '\0';
		}
	}
	return ESP_OK;
}

static tg_cmd_t matchCommand(const char *text) {
	if (text == NULL) {
		return TG_CMD_UNKNOWN;
	}
	
	size_t table_size = sizeof(g_cmd_table) / sizeof(g_cmd_table[0]);
	for (size_t i = 0; i < table_size; i++) {
		if (strcmp(text, g_cmd_table[i].cmd_str) == 0) {
			return g_cmd_table[i].cmd_enum;
		}
	}
	return TG_CMD_UNKNOWN;
}

static void parseTelegramJson(const char *jsonStr) {
	cJSON *root = cJSON_Parse(jsonStr);
	if (!root) {
		ESP_LOGE(TAG, "[Bot] JSON parse failed");
		return;
	}

	cJSON *ok = cJSON_GetObjectItem(root, "ok");
	if (!cJSON_IsTrue(ok)) {
		cJSON_Delete(root);
		return;
	}

	cJSON *result = cJSON_GetObjectItem(root, "result");
	if (cJSON_IsArray(result)) {
		int size = cJSON_GetArraySize(result);
		if (size > 0) {
			cJSON *item = cJSON_GetArrayItem(result, size - 1);
			cJSON *message = cJSON_GetObjectItem(item, "message");
			cJSON *updateIdItem = cJSON_GetObjectItem(item, "update_id");

			if (updateIdItem) {
				g_last_update_id = (int64_t)updateIdItem -> valuedouble;
			}

			if (message) {
				cJSON *from = cJSON_GetObjectItem(message, "from");
				cJSON *text = cJSON_GetObjectItem(message, "text");

				if (from && text && text -> valuestring) {
					cJSON *userId = cJSON_GetObjectItem(from, "id");
					
					if (userId) {
						uint64_t senderId = (uint64_t)userId -> valuedouble;

						if (senderId == s_bot_config.authenticated_user_id) {
							if (s_bot_config.on_msg) {
								tg_cmd_t cmd = matchCommand(text -> valuestring);
								s_bot_config.on_msg(cmd, NULL);
							}
						} else {
							ESP_LOGW(TAG, "Unauthorized ID: %llu", (unsigned long long)senderId);

							if (s_bot_config.on_msg) {
								char idStr[32];
                                snprintf(idStr, sizeof(idStr), "%llu", (unsigned long long)senderId);
                                s_bot_config.on_msg(TG_CMD_ALARM_STRANGER, idStr);
							}
						}
					}
				}
			}
		}
	}

	cJSON_Delete(root);
}

static esp_err_t telegramCheckOnce(void) {
	char url[512];

	if (g_last_update_id > 0) {
        snprintf(url, sizeof(url), 
                 "https://api.telegram.org/bot%s/getUpdates?limit=1&timeout=50&offset=%lld&allowed_updates=[\"message\"]", 
                 s_bot_config.token, (long long)(g_last_update_id + 1));
    } else {
        snprintf(url, sizeof(url), 
                 "https://api.telegram.org/bot%s/getUpdates?limit=1&timeout=50&allowed_updates=[\"message\"]", 
                 s_bot_config.token);
    }

	esp_http_client_config_t config = {
		.url = url,
		.method = HTTP_METHOD_GET,
		.event_handler = httpClientEventHandler,
		.timeout_ms = 55000,
		.skip_cert_common_name_check = true,
		.crt_bundle_attach = esp_crt_bundle_attach,
		.buffer_size = 2048,
	};

	esp_http_client_handle_t client = esp_http_client_init(&config);
	if (client == NULL) {
		ESP_LOGE(TAG, "[Bot] Failed to initialize HTTP client");
        return ESP_FAIL;
	}

	responseLen = 0;
	memset(responseBuffer, 0, sizeof(responseBuffer));

	esp_err_t err = esp_http_client_perform(client);

	if (err == ESP_OK) {
		int statusCode = esp_http_client_get_status_code(client);
		if (statusCode == 200 && responseLen > 0) {
			parseTelegramJson(responseBuffer);
		}
	} else {
		ESP_LOGE(TAG, "[Bot] HTTP long polling request failed: %s", esp_err_to_name(err));
		vTaskDelay(pdMS_TO_TICKS(5000));
	}

	esp_http_client_cleanup(client);
	return err;
}

static void telegramLongPollingTask(void *pvParameters) {
	ESP_LOGI(TAG, "[Init] Telegram long polling task successfully started. Entering 50-second loop.");

	esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
	while (sta_netif == NULL || !esp_netif_is_netif_up(sta_netif)) {
        vTaskDelay(pdMS_TO_TICKS(500));
        sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    }
	ESP_LOGI(TAG, "[Init] Internet connection verified successfully! Entering long polling loop.");

	while(1) {
		telegramCheckOnce();
	}
}

esp_err_t initTelegramBot(const telegram_bot_config_t *config) {
	if (config == NULL || config -> token == NULL || config -> on_msg == NULL) {
		return ESP_ERR_INVALID_ARG;
	}

	s_bot_config = *config;

	BaseType_t ret = xTaskCreate(telegramLongPollingTask, "tg_bot_task", 8192, NULL, 5, NULL);
	return (ret == pdPASS) ? ESP_OK : ESP_FAIL;
}

void telegramSendRawMessage(const char *text) {
	if (text == NULL) return;

	char url[256];
	char *postData = malloc(strlen(text) + 128);
	if (postData == NULL) {
		ESP_LOGE(TAG, "[Bot] Memory allocation failed for sending Telegram message.");
		return;
	}

	snprintf(url, sizeof(url), "https://api.telegram.org/bot%s/sendMessage", s_bot_config.token);
    snprintf(postData, strlen(text) + 128, "{\"chat_id\": %lld, \"text\": \"%s\"}", (long long)s_bot_config.authenticated_user_id, text);

	esp_http_client_config_t config = {
		.url = url,
		.method = HTTP_METHOD_POST,
		.transport_type = HTTP_TRANSPORT_OVER_SSL,
		.skip_cert_common_name_check = true,
		.crt_bundle_attach = esp_crt_bundle_attach,
	};

	esp_http_client_handle_t client = esp_http_client_init(&config);
	if (client == NULL) {
		ESP_LOGE(TAG, "[Bot] Failed to initialize HTTP client instance.");
		free(postData);
		return;
	}

	esp_http_client_set_header(client, "Content-Type", "application/json");
	esp_http_client_set_post_field(client, postData, strlen(postData));

	esp_err_t err = esp_http_client_perform(client);
	if (err == ESP_OK) {
		int statusCode = esp_http_client_get_status_code(client);
		if (statusCode == 200) {
			ESP_LOGI(TAG, "[Bot] Telegram message sent successfully. HTTP response code: %d", statusCode);
		} else {
			ESP_LOGI(TAG, "[Bot] Telegram API server rejected request. HTTP response code: %d", statusCode);
		}
	} else {
		ESP_LOGE(TAG, "[Bot] Failed to execute outbound HTTPS POST request: %s", esp_err_to_name(err));
	}

	esp_http_client_cleanup(client);
	free(postData);
}
