#include "esp_log.h"
#include "system.h"
#include "networks.h"

static const char *TAG = "main_app";

void app_main(void) {
	ESP_LOGI(TAG, "=========================================");
    ESP_LOGI(TAG, "   Initializing Rmote Boot Firmware...   ");
    ESP_LOGI(TAG, "=========================================");

	if (initSystemCore() != ESP_OK) {
		ESP_LOGE(TAG, "System core initialization failed! Aborting.");
		return;
	}

	if (initWifiNetwork() != ESP_OK) {
		ESP_LOGE(TAG, "Wi-Fi network initialization failed! Aborting");
		return;
	}

	ESP_LOGI(TAG, "System initialization completed successfully");

	/*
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
	*/
}
}
