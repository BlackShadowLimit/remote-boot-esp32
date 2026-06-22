idf_component_register(
    SRCS "wol.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES lwip esp_log
)
