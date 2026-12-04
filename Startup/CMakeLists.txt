# Newlib stubs (STM32CubeIDE syscalls.c / sysmem.c): _write, _read, _sbrk, ...
file(GLOB SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
)

add_library(Startup STATIC ${SOURCES})
