# STM32F7 CMake libraries: CMSIS-Core/Device + startup + HAL/LL drivers + USB Device Library.
#
# Used from a project (this repository is the `libs` git submodule):
#
#     set(STM32F7_HAL_CONF_DIR ${CMAKE_CURRENT_SOURCE_DIR}/inc)   # optional
#     add_subdirectory(libs)
#     target_link_libraries(${PROJECT_NAME} PRIVATE CMSIS Startup STM32F7xx_HAL_Driver)
#
# Built standalone (libraries only, plus the blinky example):
#
#     make release            # or: cmake -S . -B build   (toolchain auto-detected on PATH)

# Settings a project may override with normal variables before add_subdirectory()
if(NOT DEFINED STM32F7_DEVICE)                       # CMSIS device header: STM32F722xx, STM32F723xx, ...
    set(STM32F7_DEVICE "STM32F722xx")
endif()
if(NOT DEFINED STM32F7_HAL_CONF_DIR)                 # directory holding stm32f7xx_hal_conf.h
    set(STM32F7_HAL_CONF_DIR "${CMAKE_CURRENT_SOURCE_DIR}/conf")
endif()
if(NOT DEFINED STM32F7_USE_LL_DRIVER)                 # LL drivers (stm32f7xx_ll_*.c) into the library
    set(STM32F7_USE_LL_DRIVER ON)
endif()
if(NOT DEFINED STM32F7_LIBS_USB)                      # build the USB Device Library
    set(STM32F7_LIBS_USB ON)
endif()
if(NOT DEFINED STM32F7_USB_CONF_DIR)                  # directory holding usbd_conf.h
    set(STM32F7_USB_CONF_DIR "${CMAKE_CURRENT_SOURCE_DIR}/conf")
endif()

# ---------------------------------------------------------------------------
# Standalone build: behave as a cross-compiling top-level project
# ---------------------------------------------------------------------------
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(STM32F7_LIBS_STANDALONE ON)

    if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND NOT DEFINED CMAKE_C_COMPILER)
        # Same defaults as cubeide-gcc.cmake (toolchain expected on PATH)
        set(CMAKE_SYSTEM_NAME Generic)
        set(CMAKE_SYSTEM_PROCESSOR arm)
        set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
        set(TOOLCHAIN_PREFIX "arm-none-eabi-")
        set(CMAKE_C_COMPILER   "${TOOLCHAIN_PREFIX}gcc")
        set(CMAKE_ASM_COMPILER "${TOOLCHAIN_PREFIX}gcc")
        set(CMAKE_CXX_COMPILER "${TOOLCHAIN_PREFIX}g++")
        set(CMAKE_AR           "${TOOLCHAIN_PREFIX}ar")
        set(CMAKE_RANLIB       "${TOOLCHAIN_PREFIX}ranlib")
        set(CMAKE_SIZE         "${TOOLCHAIN_PREFIX}size")
        set(CMAKE_OBJCOPY      "${TOOLCHAIN_PREFIX}objcopy")
    endif()

    cmake_minimum_required(VERSION 3.20)
    project(stm32f7_libs C ASM)

    if(NOT CMAKE_C_COMPILER MATCHES "arm-none-eabi")
        message(FATAL_ERROR "Not an ARM toolchain: ${CMAKE_C_COMPILER}. Configure with -DCMAKE_TOOLCHAIN_FILE=${CMAKE_CURRENT_SOURCE_DIR}/cubeide-gcc.cmake")
    endif()

    set(STM32F7_MCPU      "-mcpu=cortex-m7"  CACHE STRING "Core")
    set(STM32F7_MFPU      "-mfpu=fpv5-d16"   CACHE STRING "STM32F722 has a double-precision FPU")
    set(STM32F7_FLOAT_ABI "-mfloat-abi=hard" CACHE STRING "Float ABI")
    set(CMAKE_C_FLAGS "${STM32F7_MCPU} -std=gnu99 ${STM32F7_MFPU} ${STM32F7_FLOAT_ABI} --specs=nano.specs -mthumb -Wall")
    set(CMAKE_ASM_FLAGS "${CMAKE_C_FLAGS} -x assembler-with-cpp")
    if(NOT CMAKE_SIZE)
        set(CMAKE_SIZE arm-none-eabi-size)
    endif()
    if(NOT CMAKE_OBJCOPY)
        set(CMAKE_OBJCOPY arm-none-eabi-objcopy)
    endif()

    option(STM32F7_LIBS_EXAMPLE "Build the blinky example in example/" ON)
else()
    set(STM32F7_LIBS_STANDALONE OFF)
endif()

# ---------------------------------------------------------------------------
# Libraries
# ---------------------------------------------------------------------------
add_subdirectory(Startup)
add_subdirectory(CMSIS)

# STM32F7xx HAL + LL drivers (git submodule: 7ingsong/stm32f7xx-hal-driver)
set(STM32F7XX_HAL_DRIVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/STM32F7xx_HAL_Driver")
if(NOT EXISTS "${STM32F7XX_HAL_DRIVER_DIR}/Inc/stm32f7xx_hal.h")
    message(FATAL_ERROR "STM32F7xx_HAL_Driver is empty - run: git submodule update --init --recursive")
endif()

# Every HAL/LL source goes into the archive; the linker only pulls what is used.
# The *_template.c files are not part of the library (the MSP / time base templates
# would clash with the weak defaults in stm32f7xx_hal.c).
file(GLOB STM32F7XX_HAL_SOURCES CONFIGURE_DEPENDS "${STM32F7XX_HAL_DRIVER_DIR}/Src/*.c")
list(FILTER STM32F7XX_HAL_SOURCES EXCLUDE REGEX "_template\\.c$")

add_library(STM32F7xx_HAL_Driver STATIC ${STM32F7XX_HAL_SOURCES})

target_compile_definitions(STM32F7xx_HAL_Driver PUBLIC "${STM32F7_DEVICE}")
# The LL sources check USE_FULL_LL_DRIVER before including anything, so it must come from
# the command line (PUBLIC: also makes the stm32f7xx_ll_*.h headers visible to the application)
if(STM32F7_USE_LL_DRIVER)
    target_compile_definitions(STM32F7xx_HAL_Driver PUBLIC USE_FULL_LL_DRIVER)
endif()
target_include_directories(STM32F7xx_HAL_Driver PUBLIC
    "${STM32F7XX_HAL_DRIVER_DIR}/Inc"      # HAL / LL headers
    "${STM32F7_HAL_CONF_DIR}"              # stm32f7xx_hal_conf.h - builds the library AND the application
)
# Core / device headers and SystemCoreClock come from CMSIS (PUBLIC: needed to build the HAL itself,
# and inherited by whatever links the HAL)
target_link_libraries(STM32F7xx_HAL_Driver PUBLIC CMSIS)
# One section per function / variable so that --gc-sections can drop unused HAL code
target_compile_options(STM32F7xx_HAL_Driver PRIVATE -ffunction-sections -fdata-sections)

# ---------------------------------------------------------------------------
# STM32 USB Device Library (git submodule: 7ingsong/stm32-mw-usb-device V2.11.7)
# Core + every class; the *_template.c files (descriptors, class interfaces, LL glue)
# belong to the application - see example_usb_cdc/.
# ---------------------------------------------------------------------------
if(STM32F7_LIBS_USB)
    set(STM32F7_USB_DEVICE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/STM32_USB_Device_Library")
    if(NOT EXISTS "${STM32F7_USB_DEVICE_DIR}/Core/Inc/usbd_core.h")
        message(FATAL_ERROR "STM32_USB_Device_Library is empty - run: git submodule update --init --recursive")
    endif()

    file(GLOB STM32F7_USB_CLASS_SOURCES CONFIGURE_DEPENDS "${STM32F7_USB_DEVICE_DIR}/Class/*/Src/*.c")
    list(FILTER STM32F7_USB_CLASS_SOURCES EXCLUDE REGEX "_template\\.c$")
    list(FILTER STM32F7_USB_CLASS_SOURCES EXCLUDE REGEX "/usbd_billboard\\.c$")   # needs the application's usbd_desc.h
    file(GLOB STM32F7_USB_CLASS_INCLUDES "${STM32F7_USB_DEVICE_DIR}/Class/*/Inc")

    add_library(STM32_USB_Device_Library STATIC
        "${STM32F7_USB_DEVICE_DIR}/Core/Src/usbd_core.c"
        "${STM32F7_USB_DEVICE_DIR}/Core/Src/usbd_ctlreq.c"
        "${STM32F7_USB_DEVICE_DIR}/Core/Src/usbd_ioreq.c"
        ${STM32F7_USB_CLASS_SOURCES})

    target_include_directories(STM32_USB_Device_Library PUBLIC
        "${STM32F7_USB_DEVICE_DIR}/Core/Inc"
        ${STM32F7_USB_CLASS_INCLUDES}
        "${STM32F7_USB_CONF_DIR}")                    # usbd_conf.h - builds the library AND the application
    # HAL (stm32f7xx_hal.h via usbd_conf.h, and the PCD driver used by the application's usbd_conf.c)
    target_link_libraries(STM32_USB_Device_Library PUBLIC STM32F7xx_HAL_Driver)
    target_compile_options(STM32_USB_Device_Library PRIVATE -ffunction-sections -fdata-sections)
endif()

if(STM32F7_LIBS_STANDALONE AND STM32F7_LIBS_EXAMPLE)
    add_subdirectory(example)
    if(STM32F7_LIBS_USB)
        add_subdirectory(example_usb_cdc)
    endif()
endif()
