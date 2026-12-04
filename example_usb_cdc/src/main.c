/**
 * STM32F722 USB CDC (virtual COM port) example for NUCLEO-F722ZE:
 *   - user USB connector (CN13) <-> USB_OTG_FS on PA11/PA12, 216 MHz from the 8 MHz HSE
 *   - "STM32F722 CDC" appears as a serial port; everything received is echoed back and
 *     a "tick" line is sent once per second; LD1 (PB0) blinks
 *
 * Stack (all from libs/): CMSIS + Startup + STM32F7xx_HAL_Driver (PCD) + STM32_USB_Device_Library.
 * Application side of the USB stack, as in a CubeMX project: usb_device.c (stack setup),
 * usbd_desc.c (descriptors), usbd_cdc_if.c (class interface), usbd_conf.c (PCD glue),
 * stm32f7xx_it.c (OTG_FS_IRQHandler). The HAL and USB configurations are the library
 * defaults (libs/conf/) - see libs/README.md for using your own.
 */
#include "main.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include <stdio.h>

/* HSE: 8 MHz crystal on the Nucleo. Set to 1 when an external clock (clock generator,
 * Si5351 ...) drives OSC_IN: RCC_HSE_BYPASS is used instead of RCC_HSE_ON. */
#define HSE_BYPASS 0

#define LED_PIN        GPIO_PIN_0
#define LED_GPIO_PORT  GPIOB

static void SystemClock_Config(void);

int main(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint32_t tick = 0;

    HAL_Init();

    /* Cortex-M7 caches. USB packets are copied through the maintained buffers in
     * usbd_cdc_if.c, so the USB core is fine with this - for your own DMA buffers see
     * the note in example/src/main.c. */
    SCB_EnableICache();
    SCB_EnableDCache();

    SystemClock_Config();

    __HAL_RCC_GPIOB_CLK_ENABLE();
    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);

    MX_USB_Device_Init();

    for (;;)
    {
        char line[32];
        int len;

        HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
        len = snprintf(line, sizeof(line), "tick %lu\r\n", (unsigned long)tick++);
        if (len > 0)
        {
            (void)CDC_Transmit_FS((uint8_t *)line, (uint16_t)len);
        }
        HAL_Delay(500);
    }
}

/* HSE 8 MHz -> PLL (M=8, N=432, P=2) -> SYSCLK 216 MHz; Q=9 -> 48 MHz for USB (CLK48),
 * SDMMC and RNG. HCLK 216 MHz, APB1 54 MHz, APB2 108 MHz.                             */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    /* Scale 1 (VOS) is needed for 216 MHz */
    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState       = HSE_BYPASS ? RCC_HSE_BYPASS : RCC_HSE_ON;
    osc.PLL.PLLState   = RCC_PLL_ON;
    osc.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM       = 8;                /* 8 MHz / 8  = 1 MHz    */
    osc.PLL.PLLN       = 432;              /* 1 MHz * 432 = 432 MHz */
    osc.PLL.PLLP       = RCC_PLLP_DIV2;    /* 432 / 2 = 216 MHz    */
    osc.PLL.PLLQ       = 9;                /* 432 / 9 = 48 MHz     */
    if (HAL_RCC_OscConfig(&osc) != HAL_OK)
    {
        Error_Handler();
    }

    clk.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV4;    /* 54 MHz  */
    clk.APB2CLKDivider = RCC_HCLK_DIV2;    /* 108 MHz */
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_7) != HAL_OK)    /* 216 MHz @ 3.3 V */
    {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    for (;;)
    {
    }
}

/* ------------------------------------------------------------------ CDC hooks -- */

/* Called from the USB interrupt with the received packet: echo it back
 * (dropped if a transmission is still in progress) */
int8_t CDC_Receive_Callback(uint8_t *Buf, uint32_t *Len)
{
    return (int8_t)CDC_Transmit_FS(Buf, (uint16_t)*Len);
}

int8_t CDC_TransmitCplt_Callback(uint8_t *Buf, uint32_t *Len, uint8_t epnum)
{
    (void)Buf;
    (void)Len;
    (void)epnum;
    return USBD_OK;
}

/* Called by assert_param() when USE_FULL_ASSERT is set */
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
    __BKPT(0);
    for (;;)
    {
    }
}
