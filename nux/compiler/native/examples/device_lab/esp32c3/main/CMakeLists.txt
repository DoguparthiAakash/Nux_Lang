idf_component_register(SRCS "sensor.c" INCLUDE_DIRS "." REQUIRES esp_adc)
if(NOT IDF_TARGET STREQUAL "esp32c3")
    message(FATAL_ERROR "This sample requires ESP32-C3")
endif()
find_program(NUX_COMPILER NAMES nux REQUIRED)
set(model "${CMAKE_CURRENT_LIST_DIR}/../../classifier.nux")
set(obj "${CMAKE_CURRENT_BINARY_DIR}/classifier.o")
add_custom_command(OUTPUT "${obj}"
    COMMAND "${NUX_COMPILER}" object "${model}" "${obj}" --target esp32c3 --tiny
    DEPENDS "${model}" "${NUX_COMPILER}" VERBATIM)
set_source_files_properties("${obj}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
target_sources(${COMPONENT_LIB} PRIVATE "${obj}")
