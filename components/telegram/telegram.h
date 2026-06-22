#pragma once
#include "esp_err.h"
#include <stdint.h>

typedef enum {
	TG_CMD_UNKNOWN = 0,
	TG_CMD_BOOT,
	TG_CMD_STATUS,
	TG_CMD_ALIVE,
	TG_CMD_ALARM_STRANGER
} tg_cmd_t;

typedef void (*telegram_msg_cb_t)(tg_cmd_t cmd, const char *payload);

typedef struct {
	const char *token;
	uint64_t authenticated_user_id;
	telegram_msg_cb_t on_msg;
} telegram_bot_config_t;

esp_err_t initTelegramBot(const telegram_bot_config_t *config);
void telegramSendRawMessage(const char *text);
