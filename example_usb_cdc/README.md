# stm32f722_cdc

STM32F722 USB CDC (virtual COM port) example for the NUCLEO-F722ZE (user USB connector CN13
= `USB_OTG_FS` on PA11/PA12): 216 MHz from the 8 MHz HSE (PLL Q = 9 gives the 48 MHz USB clock),
LD1 blinks, a `tick N` line is sent every 500 ms and everything received is echoed back.
On the host it shows up as "STM32F722 CDC" (VID 0x0483 / PID 0x5740).

Built on the `libs` submodule: `CMSIS`, `Startup`, `STM32F7xx_HAL_Driver` (PCD) and
`STM32_USB_Device_Library` (core + CDC class). The HAL and USB configurations are the library
defaults (`libs/conf/`) - the blinky in `../example` shows how to use a project-level
`stm32f7xx_hal_conf.h`; `usbd_conf.h` works the same way (`STM32F7_USB_CONF_DIR`).

## Application side of the USB stack (CubeMX layout, copy these into your project)

| File | Role |
|---|---|
| `src/usb_device.c`, `inc/usb_device.h` | stack handle, `MX_USB_Device_Init()`: descriptors, class registration, start |
| `src/usbd_desc.c`, `inc/usbd_desc.h` | device and string descriptors (VID/PID, strings) |
| `src/usbd_cdc_if.c`, `inc/usbd_cdc_if.h` | CDC class interface: `CDC_Transmit_FS()`, `CDC_Receive_Callback()`, line coding |
| `src/usbd_conf.c` | PCD glue (`USBD_LL_*` → `HAL_PCD_*`), pins / clock / NVIC in `HAL_PCD_MspInit()`, FIFO sizing (`HAL_PCDEx_SetRxFiFo/SetTxFiFo` - mandatory, the OTG_FS core has 320 words) |
| `src/stm32f7xx_it.c` | `SysTick_Handler` (→ `HAL_IncTick`), `OTG_FS_IRQHandler` (→ `HAL_PCD_IRQHandler`) |

`CMakeLists.txt` defines `USE_USB_FS` for the glue and links `STM32_USB_Device_Library`.
A different class = its `usbd_<class>_if.c` (from the library's `Class/<CLASS>/Src/*_template.c`)
registered instead of / next to `USBD_CDC_CLASS`.

```bash
cp -r example_usb_cdc my_project && cd my_project && rm libs
git init && git submodule add https://github.com/7ingsong/stm32-f7-libs.git libs
git submodule update --init --recursive
make compile      # build/stm32f722_cdc.elf/.bin/.hex
make upload       # openocd + ST-Link
```

Tested on an STM32F722 board (Release build, 23 KB of code): enumerates as `/dev/cu.usbmodem*`,
prints the `tick` lines and echoes. If the host does not enumerate it, check the USB cable first
(charge-only cables happen), then the 8 MHz HSE assumption (`HSE_BYPASS` in `src/main.c`,
`HSE_VALUE` in `libs/conf/stm32f7xx_hal_conf.h`).
