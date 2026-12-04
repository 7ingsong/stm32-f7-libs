/**
 * Minimal STM32F722 blinky (NUCLEO-F722ZE: LD1 green = PB0), 216 MHz from an 8 MHz HSE.
 *
 * Built on the static libraries in libs/ (CMSIS, Startup, STM32F7xx_HAL_Driver).
 * Copy this directory to start a new project, then:   git submodule update --init --recursive
 */
#include "stm32f7xx_hal.h"

/* HSE: 8 MHz crystal on the Nucleo. Set to 1 when an external clock (clock generator,
 * Si5351 ...) drives OSC_IN: RCC_HSE_BYPASS is used instead of RCC_HSE_ON. */
#define HSE_BYPASS 0

#define LED_PIN        GPIO_PIN_0
#define LED_GPIO_PORT  GPIOB

static void SystemClock_Config(void);
static void Error_Handler(void);

int main(void)
{
    GPIO_InitTypeDef gpio = {0};

    HAL_Init();

    /* Cortex-M7 caches. With the D-cache enabled, buffers handed to DMA must be maintained
     * (SCB_CleanDCache_by_Addr / SCB_InvalidateDCache_by_Addr) or placed in non-cacheable
     * memory (MPU) - drop SCB_EnableDCache() if in doubt. */
    SCB_EnableICache();
    SCB_EnableDCache();

    SystemClock_Config();

    __HAL_RCC_GPIOB_CLK_ENABLE();
    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);

    for (;;)
    {
        HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
        HAL_Delay(500);
    }
}

/* HSE 8 MHz -> PLL (M=8, N=432, P=2) -> SYSCLK 216 MHz, 48 MHz for USB / SDMMC / RNG
 * HCLK 216 MHz, APB1 54 MHz (x2 timer clock), APB2 108 MHz (x2 timer clock)           */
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

static void Error_Handler(void)
{
    __disable_irq();
    for (;;)
    {
    }
}

/* ------------------------------------------------------------------ interrupts -- */

/* HAL_Delay() / HAL timeouts need the SysTick to call HAL_IncTick().
 * ST's startup provides weak defaults for every other handler. */
void SysTick_Handler(void)
{
    HAL_IncTick();
}

void HardFault_Handler(void)
{
    __BKPT(0);
    for (;;)
    {
    }
}

/* Called by assert_param() when USE_FULL_ASSERT is set (Debug builds here) */
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
    __BKPT(0);
    for (;;)
    {
    }
}
