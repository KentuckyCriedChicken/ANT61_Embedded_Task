idf_component_register(
    SRCS "error_handler.c"

    INCLUDE_DIRS "include"

    REQUIRES
        expression_parser
        packet_handling
)