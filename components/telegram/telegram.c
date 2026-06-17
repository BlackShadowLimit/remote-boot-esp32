#include <esp_err.h>
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "sdkconfig.h"
#include "telegram.h"

static const char *TAG = "telegram_component";

static char responseBuffer[2048];
static int responseLen = 0;
static esp_err_t commandResult = ESP_ERR_NOT_FOUND;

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

static void parseTelegramJson(const char *jsonStr) {
	cJSON *root = cJSON_Parse(jsonStr);
	if (!root) return;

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
			if (message) {
				cJSON *from = cJSON_GetObjectItem(message, "from");
				cJSON *text = cJSON_GetObjectItem(message, "text");

				if (from && text && text -> valuestring) {
					cJSON *userId = cJSON_GetObjectItem(from, "id");

					if (userId && (uint64_t)(userId -> valuedouble) == CONFIG_CUSTOM_TELEGRAM_USER_ID) {
						if (strcmp(text -> valuestring, "/boot") == 0) {
							ESP_LOGE(TAG, "Verified! Found secific command: [/boot]");
							commandResult = ESP_OK;
						}
					} else if (userId) {
						ESP_LOGE(TAG, "Unauthorized access blocker. Stranger's ID: %lld", (long long)userId -> valuedouble);
					}
				}
			}
		}
	}

	cJSON_Delete(root);
}

esp_err_t telegramCheckOnce(void) {
	char url[512];
	snprintf(url, sizeof(url), "https://api.telegram.org/bot%s/getUpdates?limit=1", CONFIG_CUSTOM_TELEGRAM_TOKEN);

	esp_http_client_config_t config = {
		.url = url,
		.method = HTTP_METHOD_GET,
		.event_handler = httpClientEventHandler,
		.timeout_ms = 6000,
		.skip_cert_common_name_check = true,
	};

	esp_http_client_handle_t client = esp_http_client_init(&config);
	responseLen = 0;
	commandResult = ESP_ERR_NOT_FOUND;
	memset(responseBuffer, 0, sizeof(responseBuffer));

	esp_err_t err = esp_http_client_perform(client);

	if (err == ESP_OK) {
		int statusCode = esp_http_client_get_status_code(client);
		if (statusCode == 200 && responseLen > 0) {
			parseTelegramJson(responseBuffer);
		}
	}

	esp_http_client_cleanup(client);
	return commandResult;
}
