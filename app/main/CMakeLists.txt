idf_component_register(
    SRCS "app_main.c" "escena.c" "copas.c" "lienzo.c" "letras.c"
    INCLUDE_DIRS "."
    REQUIRES kode kode_screen esp_pm
)
target_compile_options(${COMPONENT_LIB} PRIVATE -O3)
