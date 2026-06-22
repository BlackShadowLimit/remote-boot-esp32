#include "monitors.h"
#include "sdkconfig.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/inet.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "telegram.h"

static const char *TAG = "Monitor";


int monitorGetWifiRssi(void) {
	wifi_ap_record_t apInfo;
	if (esp_wifi_sta_get_ap_info(&apInfo) != ESP_OK) {
		ESP_LOGE(TAG, "[RSSI] Failed to get Wi-Fi station AP info");
		return 0;
	}
	return apInfo.rssi;
	
}

bool monitorCheckTargetPcAlive(void) {
    struct sockaddr_in destAddr = {
        .sin_addr.s_addr = inet_addr(CONFIG_CUSTOM_TARGET_HOST_IP),
        .sin_family = AF_INET,
        .sin_port = htons(CONFIG_CUSTOM_TARGET_HOST_PORT)
    };

    for (int i = 1; i <= 5; i++) {
        int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
        if (sock < 0) {
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }

        struct timeval tv = { .tv_sec = 1, .tv_usec = 200000 };
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        int err = connect(sock, (struct sockaddr *)&destAddr, sizeof(destAddr));
        if (err == 0) {
            close(sock);
            return true;
        }
        close(sock);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
    return false;
}

static void sshPingTask(void *pvParameters) {
    ESP_LOGI(TAG, "[Probe] Host boot triggerd. Waiting 20 seconds for host server startup...");
    vTaskDelay(pdMS_TO_TICKS(20000));

	for (int round = 1; round <= 3; round++) {
        ESP_LOGI(TAG, "[Probe] Starting connection probe round %d...", round);
        
        if (monitorCheckTargetPcAlive()) {
            telegramSendRawMessage("BinaryPalace is online");
            goto taskCleanup;
        } else {
            if (round == 1) {
                telegramSendRawMessage("Round 1 no respond, starting round2");
            } else if (round == 2) {
                telegramSendRawMessage("Round 2 no respond, starting round3");
            }
        }
    }
    telegramSendRawMessage("[Error] send 50s, Binary is got missed");

taskCleanup:
    ESP_LOGI(TAG, "[Probe] Monitoring task finished. Releasing task resources.");
    vTaskDelete(NULL);
}

void monitorBootingSuccessfully(void) {
	xTaskCreate(sshPingTask, "ssh_pinger", 4096, NULL, 4, NULL);
}
