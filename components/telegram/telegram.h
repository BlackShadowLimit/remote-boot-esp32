#pragma once
#include "esp_err.h"
#include <stdint.h>

typedef void (*telegram_on_msg_callback_t)(const char *text);

typedef struct {
	const char *token;
	uint64_t authenticated_user_id;
	telegram_on_msg_callback_t on_msg;
} telegram_bot_config_t;

esp_err_t initTelegramBot(const telegram_bot_config_t *config);
void telegramSendRawMessage(const char *text);
