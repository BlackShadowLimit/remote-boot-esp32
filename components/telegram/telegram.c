#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h" 
#include "sdkconfig.h"
#include "cJSON.h"
#include "telegram.h" 
#include "lwip/sockets.h"
#include "monitor.h"

static const char *TAG = "Telegram";

static char responseBuffer[2048];
static int64_t g_last_update_id = 0;
static int responseLen = 0;
static esp_err_t commandResult = ESP_ERR_NOT_FOUND;

typedef enum {
	CMD_NONE = 0,
	CMD_BOOT,
	CMD_STATUS
} TelegramCmd_t;

static TelegramCmd_t currentCommand = CMD_NONE;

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
			cJSON *updateIdItem = cJSON_GetObjectItem(item, "update_id");

			if (updateIdItem) {
				g_last_update_id = (int64_t)updateIdItem -> valuedouble;
			}

			if (message) {
				cJSON *from = cJSON_GetObjectItem(message, "from");
				cJSON *text = cJSON_GetObjectItem(message, "text");

				if (from && text && text -> valuestring) {
					cJSON *userId = cJSON_GetObjectItem(from, "id");

					if (userId && (uint64_t)(userId -> valuedouble) == CONFIG_CUSTOM_TELEGRAM_USER_ID) {
						if (strcmp(text -> valuestring, "/boot") == 0) {
							ESP_LOGI(TAG, "[Bot] Verified access. Received command: [/boot]");
							commandResult = ESP_OK;
							currentCommand = CMD_BOOT;
						} else if (strcmp(text -> valuestring, "/status") == 0) {
							ESP_LOGI(TAG, "[Bot] Verified access. Received command: [/status]");
							commandResult = ESP_OK;
							currentCommand = CMD_STATUS;
						}
					} else if (userId) {
						ESP_LOGE(TAG, "[Bot] Unauthorized access blocked. Stranger User ID: %lld", (long long)userId -> valuedouble);
					}
				}
			}
		}
	}

	cJSON_Delete(root);
}

static void send_wol_packet(void) {
	uint8_t target_mac[6] = {0x10, 0xFF, 0xE0, 0xC0, 0xDE, 0x97};
	uint8_t packet[102];

	memset(packet, 0xFF, 6);
	for(int i = 0; i < 16; i++) {
		memcpy(&packet[6 + i*6], target_mac, 6);
	}

	int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
	if (sock < 0) {
		ESP_LOGE(TAG, "[WoL] Failed to create socket: errno %d", errno);
		return;
	}

	int broadcast_permission = 1;
	setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast_permission, sizeof(broadcast_permission));
	struct sockaddr_in dest_addr;
	dest_addr.sin_addr.s_addr = htonl(INADDR_BROADCAST);
	dest_addr.sin_family = AF_INET;
	dest_addr.sin_port = htons(9);

	int err = sendto(sock, packet, sizeof(packet), 0, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
	if (err < 0) {
		ESP_LOGE(TAG, "[WoL] Failed to deliver Magic Packet: errno %d", errno);
	} else {
		ESP_LOGW(TAG, "[WoL] Magic Packet broadcasted successfully to local network.");
	}

	close(sock);
}

esp_err_t telegramCheckOnce(void) {
	char url[512];

	if (g_last_update_id > 0) {
        snprintf(url, sizeof(url), 
                 "https://api.telegram.org/bot%s/getUpdates?limit=1&timeout=50&offset=%lld&allowed_updates=[\"message\"]", 
                 CONFIG_CUSTOM_TELEGRAM_TOKEN, (long long)(g_last_update_id + 1));
    } else {
        snprintf(url, sizeof(url), 
                 "https://api.telegram.org/bot%s/getUpdates?limit=1&timeout=50&allowed_updates=[\"message\"]", 
                 CONFIG_CUSTOM_TELEGRAM_TOKEN);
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
	responseLen = 0;
	commandResult = ESP_ERR_NOT_FOUND;
	currentCommand = CMD_NONE;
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
	return commandResult;
}

void telegramLongPollingTask(void *pvParameters) {
	ESP_LOGI(TAG, "[Init] Telegram long polling task successfully started. Entering 50-second loop.");

	while(1) {
		esp_err_t result = telegramCheckOnce();

		if (result == ESP_OK) {
			if (currentCommand == CMD_BOOT) {
				ESP_LOGE(TAG, "[Bot] Detected [/boot] command from authenticated user.");
				telegramSendRawMessage("Wake-on-Lan Magic Packet sent.");
				send_wol_packet();
				monitorBootingSuccessfully();
			} else if (currentCommand == CMD_STATUS) {
				ESP_LOGE(TAG, "[Bot] Detected [/status] command from authenticated user.");
				char replyMsg[64];
				int rssi = monitorGetWifiRssi();
				snprintf(replyMsg, sizeof(replyMsg), "Bridge Wi-Fi RSSI: %d dBm", rssi);
				telegramSendRawMessage(replyMsg);
			}
		}
	}
}

void telegramSendRawMessage(const char *text) {
	if (text == NULL) return;

	char url[256];
	char *postData = malloc(strlen(text) + 128);
	if (postData == NULL) {
		ESP_LOGE(TAG, "[Bot] Memory allocation failed for sending Telegram message.");
		return;
	}

	snprintf(url, sizeof(url), "https://api.telegram.org/bot%s/sendMessage", CONFIG_CUSTOM_TELEGRAM_TOKEN);
	snprintf(postData, strlen(text) + 128, "{\"chat_id\": %lld, \"text\": \"%s\"}", CONFIG_CUSTOM_TELEGRAM_USER_ID, text);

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
			ESP_LOGE(TAG, "[Bot] Telegram API server rejected request. HTTP response code: %d", statusCode);
		}
	} else {
		ESP_LOGE(TAG, "[Bot] Failed to execute outbound HTTPS POST request: %s", esp_err_to_name(err));
	}

	esp_http_client_cleanup(client);
	free(postData);
}
