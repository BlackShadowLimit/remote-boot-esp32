#pragma once

#include "esp_err.h"
#include "esp_event.h"

ESP_EVENT_DECLARE_BASE(SYS_MONITOR_EVENT_BASE);
enum {
	SYS_MONITOR_NET_DOWN,
	SYS_MONITOR_NET_UP
};

esp_err_t initSystemCore(void);
