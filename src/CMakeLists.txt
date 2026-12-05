# Every .c/.cpp file in src/ is part of the app ("main" component).
FILE(GLOB_RECURSE app_sources ${CMAKE_SOURCE_DIR}/src/*.c ${CMAKE_SOURCE_DIR}/src/*.cpp)
idf_component_register(SRCS ${app_sources} INCLUDE_DIRS "." "../include" REQUIRES esp_adc)
