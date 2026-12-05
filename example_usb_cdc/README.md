# stm32f722_cdc

STM32F722 USB CDC (virtual COM port) example for the NUCLEO-F722ZE (user USB connector CN13
= `USB_OTG_FS` on PA11/PA12): 216 MHz from the 8 MHz HSE (PLL Q = 9 gives the 48 MHz USB clock).
On the host it shows up as "STM32F722 CDC" (VID 0x0483 / PID 0x5740), `/dev/cu.usbmodem*`.

* sending: a `tick N` line every 500 ms (LD1 blinks with it), a banner when the port is opened
* receiving: a small console. Lines ending in CR and/or LF are answered:

```
> help
commands:
  help | ?             this text
  led [on|off|toggle]  LD1 (default: toggle)
  tick [on|off|<ms>]   periodic tick lines (default 500 ms)
  info                 clock and uptime
  stat                 bytes received / sent
> stat
rx 68 bytes, tx 1025 bytes, rx overruns 0, DTR 1
```

```bash
screen /dev/cu.usbmodem* 115200        # then type 'help'; exit with Ctrl-A K
```

## Data path (usbd_cdc_if.c)

| Direction | Mechanism |
|---|---|
| host -> application | USB interrupt -> `CDC_Receive_FS()` copies the packet into a 512-byte ring and re-arms the OUT endpoint; the main loop drains it with `CDC_Read_FS()` |
| application -> host | `CDC_Send_FS()` appends to a 1 KB ring; `CDC_TxFlush_FS()` (called by the main loop) sends one 64-byte packet per pass when the previous one has completed, so nothing is lost while a packet is in flight |
| port state | `CDC_DTR` is updated by the `SET_CONTROL_LINE_STATE` request (DTR = `wValue` bit 0, which the class passes as the setup packet: `pbuf[2]`). The host only reads the IN endpoint while the port is open, so the example sends the banner on the DTR rising edge, gates the periodic lines on DTR and drops queued bytes with `CDC_TxClear_FS()` when DTR falls |

Receiving binary data instead of text: read with `CDC_Read_FS()` the same way, the queue is
byte-transparent. Throughput of the example is limited by the one-packet-per-loop policy; for
streaming, call `CDC_TxFlush_FS()` from `CDC_TransmitCplt_FS()` as well.

Built on the `libs` submodule: `CMSIS`, `Startup`, `STM32F7xx_HAL_Driver` (PCD) and
`STM32_USB_Device_Library` (core + CDC class). The HAL and USB configurations are the library
defaults (`libs/conf/`) - the blinky in `../example` shows how to use a project-level
`stm32f7xx_hal_conf.h`; `usbd_conf.h` works the same way (`STM32F7_USB_CONF_DIR`).

## Application side of the USB stack (CubeMX layout, copy these into your project)

| File | Role |
|---|---|
| `src/usb_device.c`, `inc/usb_device.h` | stack handle, `MX_USB_Device_Init()`: descriptors, class registration, start |
| `src/usbd_desc.c`, `inc/usbd_desc.h` | device and string descriptors (VID/PID, strings) |
| `src/usbd_cdc_if.c`, `inc/usbd_cdc_if.h` | CDC class interface: RX/TX byte queues, `CDC_Read_FS()` / `CDC_Send_FS()` / `CDC_TxFlush_FS()`, `CDC_DTR`, line coding |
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

Tested on an STM32F722 board (Release build, 29 KB of code): enumerates as `/dev/cu.usbmodem*`,
banner on open, `tick` lines, console commands and line editing work. If the host does not
enumerate it, check the USB cable first (charge-only cables happen), then the 8 MHz HSE
assumption (`HSE_BYPASS` in `src/main.c`, `HSE_VALUE` in `libs/conf/stm32f7xx_hal_conf.h`).
