idf_component_register(SRCS "telegram.c"
					INCLUDE_DIRS "."
					PRIV_REQUIRES esp_http_client espressif__cjson mbedtls esp_netif)
