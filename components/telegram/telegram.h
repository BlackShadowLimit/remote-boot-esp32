#pragma once
#include "esp_err.h"

esp_err_t telegramCheckOnce(void);
void telegram_long_polling_task(void *pvParameters);
