# stm32f722_blinky

Minimal STM32F722 project (NUCLEO-F722ZE, LD1 on PB0) built on the `libs` submodule:
216 MHz from the 8 MHz HSE, `HAL_Delay()` blink, `SysTick_Handler` → `HAL_IncTick()`.
In Debug builds `USE_FULL_ASSERT` is on for the application *and* the HAL library
(`assert_failed()` is defined in `src/main.c`).

`libs` is a symlink to the repository root so the example can be built in place
(`make example` from the root, or `make compile` here). For a new project copy this directory
and add the libs repository as a real submodule:

```bash
cp -r example my_project && cd my_project && rm libs
git init && git submodule add https://github.com/7ingsong/stm32-f7-libs.git libs
git submodule update --init --recursive
make compile      # build/stm32f722_blinky.elf/.bin/.hex
make upload       # openocd + ST-Link
```

Set `HSE_BYPASS` in `src/main.c` when a clock generator drives OSC_IN instead of a crystal,
and `HSE_VALUE` in `inc/stm32f7xx_hal_conf.h` if it is not 8 MHz.
