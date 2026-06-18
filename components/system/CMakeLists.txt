idf_component_register(SRCS "system.c"
					INCLUDE_DIRS "."
					REQUIRES esp_event
					PRIV_REQUIRES storage)
