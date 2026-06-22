idf_component_register(SRCS "remote-boot.c"
                       INCLUDE_DIRS "."
                       REQUIRES networks storage system telegram monitors wol)
