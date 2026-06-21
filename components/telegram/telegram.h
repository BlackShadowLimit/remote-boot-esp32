#pragma once
#include "esp_err.h"

esp_err_t telegramCheckOnce(void);
void telegramLongPollingTask(void *pvParameters);
void telegramSendRawMessage(const char *text);
