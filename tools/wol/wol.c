#include "wol.h"
#include <string.h>
#include "lwip/sockets.h"
#include "esp_log.h"
#include "sdkconfig.h"

static const char *TAG = "WOL";

esp_err_t sendWolPacket(void) {
	const char *mac_str = CONFIG_CUSTOM_TARGET_MAC_ADDR;
	uint8_t target_mac[6];

	if (sscanf(mac_str, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &target_mac[0], &target_mac[1], &target_mac[2], &target_mac[3], &target_mac[4], &target_mac[5]) != 6) {
		ESP_LOGE(TAG, "[ADDR] Failed to parse MAC address from Kconfig: %s", mac_str);
		return ESP_FAIL;
	}

	uint8_t packet[102];
	memset(packet, 0xFF, 6);
	for (int i = 0; i < 16; i++) {
		memcpy(&packet[6 + i*6], target_mac, 6);
	}

	int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
	if (sock < 0) {
		ESP_LOGE(TAG, "[SOCKET] Failed to create socket: errno %d", errno);
		return ESP_FAIL;
	}

	int broadcast_permission = 1;
	setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast_permission, sizeof(broadcast_permission));

	struct sockaddr_in dest_addr;
	dest_addr.sin_addr.s_addr = htonl(INADDR_BROADCAST);
	dest_addr.sin_family = AF_INET;
	dest_addr.sin_port = htons(9);

	int err = sendto(sock, packet, sizeof(packet), 0, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
	esp_err_t ret_val;
	if (err < 0) {
		ESP_LOGE(TAG, "[SEND] Faild to deliver Magic Packet: errno %d", errno);
		ret_val = ESP_FAIL;
	} else {
		ESP_LOGI(TAG, "[SEND] Magic Packet successfully broadcasted to %s", mac_str);
		ret_val = ESP_OK;
	}

	close(sock);
	return ret_val;
}
