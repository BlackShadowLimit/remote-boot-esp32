#include "system.h"
#include "storage.h"
#include "networks.h"
#include "telegram.h"
#include "wol.h"
#include "monitors.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "Main";

static void telegramDispatcher(tg_cmd_t cmd, const char *payload) {
	char reply[128];
	int rssi = 0;

	switch (cmd) {
		case TG_CMD_BOOT:
			telegramSendRawMessage("Command is recived. Sending packate... 🚀");
			if (sendWolPacket() == ESP_OK) {
				monitorBootingSuccessfully();
			}
			break;

		case TG_CMD_STATUS:
			rssi = monitorGetWifiRssi();
			snprintf(reply, sizeof(reply), "Wifi RSSI: %d dBm", rssi);
			telegramSendRawMessage(reply);
			break;
		
		case TG_CMD_ALIVE:
			if (monitorCheckTargetPcAlive()) {
				telegramSendRawMessage("PC Status: ONLINE 🟢");
			} else {
				telegramSendRawMessage("PC Status: OFFLINE 🔴");
			}
			break;

		case TG_CMD_ALARM_STRANGER:
			snprintf(reply, sizeof(reply), "Detect unauthorize control. Source ID: %s", payload);
			telegramSendRawMessage(reply);
			break;

		default:
			break;
	}
}

void app_main(void) {
	ESP_LOGI(TAG, "=========================================");
    ESP_LOGI(TAG, "   Initializing Remote Boot Firmware...   ");
    ESP_LOGI(TAG, "=========================================");

	if (initNvsStorage() != ESP_OK) {
		ESP_LOGE(TAG, "Nvs flash initialization failed! Aborting.");
		return;
	}

	if (initSystemCore() != ESP_OK) {
        ESP_LOGE(TAG, "System core initialization failed! Aborting.");
        return;
    }

	if (initWifiNetwork() != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi network initialization failed! Aborting");
        return;
    }

	ESP_LOGI(TAG, "System initialization completed successfully");

	telegram_bot_config_t bot_config = {
        .token = CONFIG_CUSTOM_TELEGRAM_TOKEN,
        .authenticated_user_id = CONFIG_CUSTOM_TELEGRAM_USER_ID,
        .on_msg = telegramDispatcher
    };

	initTelegramBot(&bot_config);
    ESP_LOGI(TAG, "Remote boot has successfully");
}
