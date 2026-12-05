# STM32 F7 CMake libs

CMake static libraries for STM32F7 projects (STM32F722 in mind), in the same style as
[stm32-f1-libs](https://github.com/7ingsong/stm32-f1-libs): the repository is added to a
project as the `libs` git submodule and built together with it.

| Library target        | Content |
|-----------------------|---------|
| `CMSIS`               | CMSIS-Core headers, CMSIS-Device headers, `startup_stm32f722xx.s` (selected by `STM32F7_DEVICE`), `system_stm32f7xx.c` (`SystemInit`, `SystemCoreClock`) |
| `Startup`             | newlib stubs `syscalls.c` / `sysmem.c` (`_write`, `_sbrk`, ...) |
| `STM32F7xx_HAL_Driver`| STM32F7xx HAL + LL drivers (all modules) |
| `STM32_USB_Device_Library` | USB Device Library core + every class (CDC, HID, CustomHID, MSC, DFU, Audio, MTP, Printer, Video, CCID, CDC-ECM, CDC-RNDIS, composite builder) |

Versions - the set ST pairs in STM32CubeF7 V1.18.0:

* STM32F7xx HAL drivers **V1.3.4** - git submodule `STM32F7xx_HAL_Driver` → [7ingsong/stm32f7xx-hal-driver](https://github.com/7ingsong/stm32f7xx-hal-driver)
* STM32F7xx CMSIS-Device **V1.2.11** - git submodule `CMSIS/Device/ST/STM32F7xx` → [7ingsong/cmsis-device-f7](https://github.com/7ingsong/cmsis-device-f7)
* CMSIS-Core **V5.4.0_cm7** - headers in `CMSIS/Include` (from `cmsis_core`, tag `v5.4.0_cm7_no_doc`)
* STM32 USB Device Library **V2.11.7** - git submodule `STM32_USB_Device_Library` → [7ingsong/stm32-mw-usb-device](https://github.com/7ingsong/stm32-mw-usb-device) (CubeF7 1.18.0 names V2.11.6)

```
CMakeLists.txt             library definitions (CMSIS, Startup, STM32F7xx_HAL_Driver, STM32_USB_Device_Library)
conf/                      default configurations: stm32f7xx_hal_conf.h, usbd_conf.h
CMSIS/                     CMakeLists.txt, Include/ (CMSIS-Core), Device/ST/STM32F7xx/ (submodule)
Startup/                   CMakeLists.txt, src/syscalls.c, src/sysmem.c
STM32F7xx_HAL_Driver/      git submodule (Inc/, Src/)
STM32_USB_Device_Library/  git submodule (Core/, Class/)
ldscripts/STM32F722xE_FLASH.ld
cubeide-gcc.cmake          toolchain file
example/                   minimal blinky project - a template for new projects
example_usb_cdc/           USB virtual COM port project (echo + periodic message) - USB template
```

## Using the libraries in a project

```bash
git submodule add https://github.com/7ingsong/stm32-f7-libs.git libs   # (this repository)
git submodule update --init --recursive     # the libs contain three submodules of their own
```

`CMakeLists.txt` of the project (see [example/CMakeLists.txt](example/CMakeLists.txt)):

```cmake
set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/libs/cubeide-gcc.cmake)   # before project()
project(my_project C ASM)

# library configuration - plain variables, set BEFORE add_subdirectory(libs)
set(STM32F7_DEVICE       "STM32F722xx")                      # CMSIS device header and startup file
set(STM32F7_HAL_CONF_DIR "${CMAKE_CURRENT_SOURCE_DIR}/inc")   # the project's stm32f7xx_hal_conf.h
set(STM32F7_USB_CONF_DIR "${CMAKE_CURRENT_SOURCE_DIR}/inc")   # the project's usbd_conf.h (optional)
set(STM32F7_USE_LL_DRIVER ON)                                  # LL drivers (default)
set(STM32F7_LIBS_USB     ON)                                   # build the USB Device Library (default)

# Cortex-M7 flags, e.g.
set(CMAKE_C_FLAGS "-mcpu=cortex-m7 -std=gnu99 -mfpu=fpv5-d16 -mfloat-abi=hard --specs=nano.specs -mthumb -Wall -Werror")
set(CMAKE_ASM_FLAGS "${CMAKE_C_FLAGS} -x assembler-with-cpp")

add_compile_definitions(USE_USB_FS)      # USB instance of the application's usbd_conf.c (USB stack)

add_subdirectory(libs)

target_link_libraries(${PROJECT_NAME} PRIVATE CMSIS Startup STM32F7xx_HAL_Driver)
target_link_libraries(${PROJECT_NAME} PRIVATE STM32_USB_Device_Library)   # USB Device Library
```

`STM32F7xx_HAL_Driver` links publicly to `CMSIS`, so `-DSTM32F722xx`, the device / core / HAL
include directories and `SystemCoreClock` come with it. Only the HAL objects that are actually
referenced end up in the `.elf` (the library is compiled with `-ffunction-sections
-fdata-sections`, the project should link with `-Wl,--gc-sections`): the blinky uses 5 of the 87
HAL objects, a program touching every peripheral of the F722 about 52 (~54 KB of code).

### HAL configuration (`stm32f7xx_hal_conf.h`)

Every HAL source file is wrapped in `#ifdef HAL_xxx_MODULE_ENABLED`, so the configuration that
is active **when the library is compiled** decides what goes into `libSTM32F7xx_HAL_Driver.a`.
It also contains the values compiled into the drivers (`HSE_VALUE`, `TICK_INT_PRIORITY`,
`USE_FULL_ASSERT`, `USE_HAL_xxx_REGISTER_CALLBACKS` ...).

* The default `conf/stm32f7xx_hal_conf.h` enables every module (HSE 8 MHz). It is on the public
  include path, so a project without its own conf gets this one and needs no configuration.
* A project with its own `inc/stm32f7xx_hal_conf.h` **must** set `STM32F7_HAL_CONF_DIR` to that
  directory, so that the library and the application are built with the same configuration
  (struct layouts depend on the `*_REGISTER_CALLBACKS` switches).
* `USE_FULL_LL_DRIVER` cannot come from the conf file (the LL sources test it before including
  anything): it is added as a compile definition by CMake (`STM32F7_USE_LL_DRIVER`).
* The `*_template.c` files of the HAL are not compiled: `stm32f7xx_hal.c` already provides the
  weak `HAL_MspInit` / `HAL_InitTick` / `HAL_IncTick`. The application has to define
  `SysTick_Handler()` calling `HAL_IncTick()` (and `assert_failed()` when `USE_FULL_ASSERT` is set).

### USB Device Library

The library contains the USB core and all classes; what CubeMX calls the *application* side of the
stack stays in the project (the `*_template.c` files of the library are the starting points):

| Project file | Role |
|---|---|
| `usbd_conf.c` | PCD glue: `USBD_LL_*` on top of `HAL_PCD_*`, `HAL_PCD_MspInit` (PA11/PA12, clock, NVIC), **FIFO sizing** (`HAL_PCDEx_SetRxFiFo/SetTxFiFo`) |
| `usbd_desc.c/.h` | device / string descriptors (`USBD_DescriptorsTypeDef`) |
| `usbd_<class>_if.c/.h` | class interface: endpoints, `USBD_<CLASS>_ItfTypeDef` callbacks, RX/TX queues to the application (`CDC_Read_FS()` / `CDC_Send_FS()`) |
| `usb_device.c/.h` | `USBD_HandleTypeDef`, `USBD_Init` + `USBD_RegisterClass` + `USBD_Start` |
| `stm32f7xx_it.c` | `OTG_FS_IRQHandler()` → `HAL_PCD_IRQHandler(&hpcd_USB_OTG_FS)` |

[example_usb_cdc/](example_usb_cdc/) has all of them for a CDC (virtual COM port) device - copy
them into your project and change VID/PID/strings in `usbd_desc.c`.

* `usbd_conf.h` is needed to build the library (array sizes, `USBD_malloc`, logging) - same
  mechanism as the HAL conf: default `conf/usbd_conf.h` (CubeMX values for a simple device,
  `USBD_malloc` = `malloc`), or the project's own file via `STM32F7_USB_CONF_DIR`.
* The library allocates with `malloc` (newlib heap): `_sbrk` comes from `Startup`'s `sysmem.c`
  and needs the `_end` / `_estack` / `_Min_Stack_Size` symbols of the linker script.
* `HAL_PCD_MODULE_ENABLED` (and `HAL_HCD_MODULE_ENABLED` for host) must be on in the HAL
  configuration - the default one has everything enabled.
* FIFO sizing is mandatory and belongs to `usbd_conf.c`: `USB_DevInit()` zeroes the TX FIFO
  sizes, and the OTG_FS core has only 320 x 32-bit words (1.25 KB). Without
  `HAL_PCDEx_SetRxFiFo/SetTxFiFo` the device still enumerates (EP0), but the first IN transfer
  has no FIFO memory and the FIFO-empty interrupt storms - the main loop starves and nothing is
  ever sent - the CPU then lives in `OTG_FS_IRQHandler`.
* With `dma_enable = 0` (always, for OTG_FS) the CPU moves every packet between the FIFO and
  RAM (`USB_ReadPacket` / `USB_WritePacket`), so no D-cache maintenance is needed - and
  *invalidating* the RX buffer throws away the freshly received bytes. Only OTG_HS with DMA
  requires cache-maintained or non-cacheable buffers.
* `USBD_DEBUG_LEVEL > 0` prints through `printf` - the project then needs `_write()`
  (`Startup/syscalls.c` provides a weak one calling `__io_putchar()`).
* Class requests without a data stage (e.g. `SET_CONTROL_LINE_STATE`, the DTR/RTS bits in
  `wValue`) are passed to the `Control()` callback as the setup packet itself: `wValue` is at
  `pbuf[2..3]`, not `pbuf[0]`.

## Building the libraries standalone

```bash
make release            # cmake + build: build/{CMSIS/libCMSIS.a, Startup/libStartup.a, libSTM32F7xx_HAL_Driver.a, libSTM32_USB_Device_Library.a}
make debug
make example            # the blinky in example/, built the way a project consumes the libs
make example_usb_cdc    # the USB CDC example, same way
```

`make` uses `cubeide-gcc.cmake` (GNU Arm Embedded / STM32CubeIDE toolchain on `PATH`). A plain
`cmake -S . -B build` also works: without a toolchain file the CMakeLists selects
`arm-none-eabi-gcc` and Cortex-M7 flags itself. Pass toolchain files with an **absolute** path
(`-DCMAKE_TOOLCHAIN_FILE=/abs/path/cubeide-gcc.cmake`), a relative one makes CMake warn on re-runs.

## Linker script

`ldscripts/STM32F722xE_FLASH.ld` follows the CubeIDE scripts (`_estack`, `_sdata`/`_edata`,
`_sbss`/`_ebss`, `_end`, `_Min_Stack_Size` are what `sysmem.c` and the HAL expect). Memory map
(RM0431):

| Region    | Address      | Size | Note |
|-----------|--------------|------|------|
| `ITCMRAM` | `0x00000000` | 16 K | CPU only |
| `DTCMRAM` | `0x20000000` | 64 K | CPU only, **not reachable by DMA** |
| `RAM`     | `0x20010000` | 192 K | SRAM1 (176 K) + SRAM2 (16 K), all masters; `.data`, `.bss`, heap, stack |
| `FLASH`    | `0x08000000` | 512 K | |

`.data`/`.bss`/stack therefore live in SRAM1 where DMA can access them; the TCM RAMs are
available for buffers you place explicitly (see the commented sections in the script).

## Updating

```bash
git -C STM32F7xx_HAL_Driver fetch origin && git -C STM32F7xx_HAL_Driver checkout v1.3.5
git -C CMSIS/Device/ST/STM32F7xx fetch origin && git -C CMSIS/Device/ST/STM32F7xx checkout v1.2.12
git -C STM32_USB_Device_Library fetch origin && git -C STM32_USB_Device_Library checkout v2.11.8
git add -A && git commit -m "HAL V1.3.5 / CMSIS-Device V1.2.12 / USB Device V2.11.8"
```

Keep the set consistent with the STM32CubeF7 release notes (HAL - CMSIS-Device - CMSIS-Core - USB Device).
The CMSIS-Core headers would be refreshed from the `Drivers/CMSIS/Include` folder of the matching
`cmsis_core` tag.

## Notes for F722 projects

* OpenOCD: `-f interface/stlink-v2.cfg -f target/stm32f7x.cfg`.
* 216 MHz needs `HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1)` and
  `FLASH_LATENCY_7`; the F722 has no over-drive.
* With `SCB_EnableDCache()`, DMA buffers need cache maintenance or a non-cacheable MPU region -
  or keep DMA buffers out of DTCM (the linker script already does).
