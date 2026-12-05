/**
 * STM32F722 USB CDC (virtual COM port) example for the NUCLEO-F722ZE:
 *   - user USB connector (CN13) <-> USB_OTG_FS on PA11/PA12, 216 MHz from the 8 MHz HSE
 *   - "STM32F722 CDC" appears as a serial port; LD1 (PB0) blinks with the periodic "tick" lines
 *   - receiving: a small console. Lines ending in CR and/or LF are answered:
 *       help | ?             list commands
 *       led [on|off|toggle]  switch LD1 (default: toggle)
 *       tick [on|off|<ms>]   periodic "tick" lines (default interval 500 ms)
 *       info                 system clock and uptime
 *       stat                 bytes received / sent, RX queue overruns
 *
 * Stack (all from libs/): CMSIS + Startup + STM32F7xx_HAL_Driver (PCD) + STM32_USB_Device_Library.
 * Application side of the USB stack, as in a CubeMX project: usb_device.c (stack setup),
 * usbd_desc.c (descriptors), usbd_cdc_if.c (class interface + RX/TX byte queues),
 * usbd_conf.c (PCD glue, FIFO sizing), stm32f7xx_it.c (OTG_FS_IRQHandler).
 * The HAL and USB configurations are the library defaults (libs/conf/) - see libs/README.md.
 */
#include "main.h"
#include "usb_device.h"
#include "usbd_cdc_if.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* HSE: 8 MHz crystal on the Nucleo. Set to 1 when an external clock (clock generator,
 * Si5351 ...) drives OSC_IN: RCC_HSE_BYPASS is used instead of RCC_HSE_ON. */
#define HSE_BYPASS 0

#define LED_PIN        GPIO_PIN_0
#define LED_GPIO_PORT  GPIOB

#define CLI_LINE_MAX   96U

static void SystemClock_Config(void);
static void cli_feed(const uint8_t *buf, int32_t len);
static void cli_execute(char *line);

static char     cli_line[CLI_LINE_MAX];
static uint32_t cli_len;
static uint32_t tick_interval_ms = 500U;     /* 0 = periodic "tick" lines off */

int main(void)
{
    GPIO_InitTypeDef gpio = {0};
    uint8_t rx[CDC_OUT_DATA_SIZE];
    uint32_t last_tick = 0U;
    uint32_t n_ticks = 0U;
    uint8_t  dtr_was = 0U;
    char line[96];
    int32_t n;

    HAL_Init();

    /* Cortex-M7 caches. USB needs nothing special here (no DMA: the CPU moves the packets,
     * see usbd_cdc_if.c) - for your own DMA buffers see the note in example/src/main.c. */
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
        /* 0. port opened (DTR raised): greet. Port closed: drop what nobody will read.
         *    The host only polls the IN endpoint while the port is open. */
        if (CDC_DTR && !dtr_was)
        {
            static const char banner[] = "STM32F722 CDC - type 'help'\r\n";

            (void)CDC_Send_FS((const uint8_t *)banner, (uint16_t)strlen(banner));
        }
        else if (!CDC_DTR && dtr_was)
        {
            CDC_TxClear_FS();
        }
        dtr_was = CDC_DTR;

        /* 1. everything the host sent since the last pass */
        n = CDC_Read_FS(rx, sizeof(rx));
        if (n > 0)
        {
            cli_feed(rx, n);
        }

        /* 2. periodic work, non-blocking so the console stays responsive */
        uint32_t now = HAL_GetTick();

        if (CDC_DTR && (tick_interval_ms != 0U) && ((now - last_tick) >= tick_interval_ms))
        {
            last_tick = now;
            HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
            n = snprintf(line, sizeof(line), "tick %lu\r\n", (unsigned long)n_ticks++);
            if ((n > 0) && ((size_t)n < sizeof(line)))
            {
                (void)CDC_Send_FS((const uint8_t *)line, (uint16_t)n);   /* dropped if nobody reads */
            }
        }

        /* 3. one queued packet per pass at most */
        CDC_TxFlush_FS();
    }
}

/* ------------------------------------------------------------------ console -- */

static void cli_feed(const uint8_t *buf, int32_t len)
{
    int32_t i;

    for (i = 0; i < len; i++)
    {
        uint8_t c = buf[i];

        if ((c == '\r') || (c == '\n'))
        {
            if (cli_len > 0U)
            {
                cli_line[cli_len] = '\0';
                cli_execute(cli_line);
                cli_len = 0U;
            }
        }
        else if ((c == 0x08U) || (c == 0x7FU))          /* backspace / DEL */
        {
            if (cli_len > 0U)
            {
                cli_len--;
            }
        }
        else if ((c >= 0x20U) && (c < 0x7FU) && (cli_len < (CLI_LINE_MAX - 1U)))
        {
            cli_line[cli_len] = (char)c;
            cli_len++;
        }
        /* other control characters and bytes beyond the line length are ignored */
    }
}

static void cli_execute(char *line)
{
    char out[160];
    char *cmd;
    char *arg;
    int n;

    /* show what was received */
    n = snprintf(out, sizeof(out), "> %s\r\n", line);
    if ((n > 0) && ((size_t)n < sizeof(out)))
    {
        (void)CDC_Send_FS((const uint8_t *)out, (uint16_t)n);
    }

    cmd = strtok(line, " \t");
    arg = strtok(NULL, " \t");

    if (cmd == NULL)
    {
        return;
    }

    if ((strcmp(cmd, "help") == 0) || (strcmp(cmd, "?") == 0))
    {
        static const char help[] =
            "commands:\r\n"
            "  help | ?             this text\r\n"
            "  led [on|off|toggle]  LD1 (default: toggle)\r\n"
            "  tick [on|off|<ms>]   periodic tick lines (default 500 ms)\r\n"
            "  info                 clock and uptime\r\n"
            "  stat                 bytes received / sent\r\n";

        (void)CDC_Send_FS((const uint8_t *)help, (uint16_t)strlen(help));
        n = 0;                                   /* nothing more to send below */
    }
    else if (strcmp(cmd, "led") == 0)
    {
        if ((arg == NULL) || (strcmp(arg, "toggle") == 0))
        {
            HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
            n = snprintf(out, sizeof(out), "led %s\r\n",
                         HAL_GPIO_ReadPin(LED_GPIO_PORT, LED_PIN) ? "on" : "off");
        }
        else if (strcmp(arg, "on") == 0)
        {
            HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET);
            n = snprintf(out, sizeof(out), "led on\r\n");
        }
        else if (strcmp(arg, "off") == 0)
        {
            HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_RESET);
            n = snprintf(out, sizeof(out), "led off\r\n");
        }
        else
        {
            n = snprintf(out, sizeof(out), "usage: led [on|off|toggle]\r\n");
        }
    }
    else if (strcmp(cmd, "tick") == 0)
    {
        if ((arg != NULL) && (strcmp(arg, "off") == 0))
        {
            tick_interval_ms = 0U;
            n = snprintf(out, sizeof(out), "tick off\r\n");
        }
        else if ((arg != NULL) && (strcmp(arg, "on") == 0))
        {
            tick_interval_ms = 500U;
            n = snprintf(out, sizeof(out), "tick every %lu ms\r\n", (unsigned long)tick_interval_ms);
        }
        else if (arg != NULL)
        {
            long ms = strtol(arg, NULL, 10);

            if (ms < 10)
            {
                n = snprintf(out, sizeof(out), "usage: tick [on|off|<ms >= 10>]\r\n");
            }
            else
            {
                tick_interval_ms = (uint32_t)ms;
                n = snprintf(out, sizeof(out), "tick every %lu ms\r\n", (unsigned long)tick_interval_ms);
            }
        }
        else
        {
            n = snprintf(out, sizeof(out), "tick %s\r\n",
                         tick_interval_ms ? "" : "off");
            if (tick_interval_ms != 0U)
            {
                n = snprintf(out, sizeof(out), "tick every %lu ms\r\n", (unsigned long)tick_interval_ms);
            }
        }
    }
    else if (strcmp(cmd, "info") == 0)
    {
        n = snprintf(out, sizeof(out), "SYSCLK %lu MHz, uptime %lu ms, HAL tick %lu Hz\r\n",
                     (unsigned long)(SystemCoreClock / 1000000U), (unsigned long)HAL_GetTick(),
                     (unsigned long)(1000U / uwTickFreq));
    }
    else if (strcmp(cmd, "stat") == 0)
    {
        n = snprintf(out, sizeof(out), "rx %lu bytes, tx %lu bytes, rx overruns %lu, DTR %u\r\n",
                     (unsigned long)CDC_RxBytes, (unsigned long)CDC_TxBytes, (unsigned long)CDC_RxOverruns,
                     (unsigned)CDC_DTR);
    }
    else
    {
        n = snprintf(out, sizeof(out), "unknown command \"%s\" - try 'help'\r\n", cmd);
    }

    if ((n > 0) && ((size_t)n < sizeof(out)))
    {
        (void)CDC_Send_FS((const uint8_t *)out, (uint16_t)n);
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
