idf_component_register(
    SRCS "communications_handling.c"
    INCLUDE_DIRS "include"
    REQUIRES packet_handling health_monitor error_handler expression_parser
)
