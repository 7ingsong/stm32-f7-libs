# CMSIS-Core headers + CMSIS-Device STM32F7 (git submodule: 7ingsong/cmsis-device-f7)
# plus the ST startup code and system file of the selected device.
string(TOLOWER "${STM32F7_DEVICE}" STM32F7_DEVICE_LC)
set(STM32F7_CMSIS_DEVICE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Device/ST/STM32F7xx")
set(STM32F7_STARTUP "${STM32F7_CMSIS_DEVICE_DIR}/Source/Templates/gcc/startup_${STM32F7_DEVICE_LC}.s")

if(NOT EXISTS "${STM32F7_STARTUP}")
    if(NOT EXISTS "${STM32F7_CMSIS_DEVICE_DIR}/Include")
        message(FATAL_ERROR "CMSIS/Device/ST/STM32F7xx is empty - run: git submodule update --init --recursive")
    endif()
    message(FATAL_ERROR "No startup file for STM32F7_DEVICE=${STM32F7_DEVICE}: ${STM32F7_STARTUP}")
endif()

add_library(CMSIS STATIC
    "${STM32F7_STARTUP}"
    "${STM32F7_CMSIS_DEVICE_DIR}/Source/Templates/system_stm32f7xx.c")

target_include_directories(CMSIS PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/Include"          # CMSIS-Core (core_cm7.h, ...)
    "${STM32F7_CMSIS_DEVICE_DIR}/Include"          # stm32f7xx.h, stm32f722xx.h, system_stm32f7xx.h
)
target_compile_definitions(CMSIS PUBLIC "${STM32F7_DEVICE}")
# ST startup files may use the C preprocessor
# (two list elements: a single "-x assembler-with-cpp" argument would be mis-parsed by gcc)
target_compile_options(CMSIS PRIVATE "$<$<COMPILE_LANGUAGE:ASM>:-x;assembler-with-cpp>")
