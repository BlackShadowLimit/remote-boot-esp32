#pragma once

#include "esp_err.h"

esp_err_t initNvsStorage(void);
esp_err_t storageWriteWolLog(const char *timestamp);
esp_err_t storageReadLastWolLog(char *buf, size_t maxLen);
