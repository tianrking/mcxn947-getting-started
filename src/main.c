/*
 * Minimal FRDM-MCXN947 FreeRTOS application template.
 *
 * Select one small peripheral demo in app_demo_config.h.
 */

#include "FreeRTOS.h"
#include "task.h"

#include "app_demo.h"
#include "app_demo_config.h"
#include "app.h"
#include "board.h"
#include "fsl_debug_console.h"

#define APP_DEMO_TASK_PRIORITY (configMAX_PRIORITIES - 1)
#define APP_DEMO_TASK_STACK    (configMINIMAL_STACK_SIZE + 700U)

static TaskFunction_t get_selected_demo_task(void);
static const char *get_selected_demo_name(void);

int main(void)
{
    BOARD_InitHardware();

    TaskFunction_t demo_task = get_selected_demo_task();

    PRINTF("\r\nnxp_base_01 selected demo: %s\r\n", get_selected_demo_name());

    if (xTaskCreate(demo_task, "demo", APP_DEMO_TASK_STACK, NULL, APP_DEMO_TASK_PRIORITY, NULL) != pdPASS)
    {
        PRINTF("Task creation failed.\r\n");
        for (;;)
        {
        }
    }

    vTaskStartScheduler();

    for (;;)
    {
    }
}

static TaskFunction_t get_selected_demo_task(void)
{
#if APP_DEMO_SELECT == APP_DEMO_I2C
    return i2c_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_SPI
    return spi_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_UART
    return uart_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_GPIO
    return gpio_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_TIMER
    return timer_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_PWM
    return pwm_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_BUTTON_GPIO
    return button_gpio_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_TSI_TOUCH
    return tsi_touch_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_RGB_LED
    return rgb_led_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_RGB_PWM_LED
    return rgb_pwm_led_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_I3C_P3T1755
    return i3c_p3t1755_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_I2C_P3T1755
    return i2c_p3t1755_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_FLEXSPI_W25Q64
    return flexspi_w25q64_demo_task;
#elif APP_DEMO_SELECT == APP_DEMO_UART_COMMAND
    return uart_command_demo_task;
#else
    return idle_demo_task;
#endif
}

static const char *get_selected_demo_name(void)
{
#if APP_DEMO_SELECT == APP_DEMO_I2C
    return "I2C scan";
#elif APP_DEMO_SELECT == APP_DEMO_SPI
    return "SPI transfer";
#elif APP_DEMO_SELECT == APP_DEMO_UART
    return "UART debug-console";
#elif APP_DEMO_SELECT == APP_DEMO_GPIO
    return "GPIO red LED";
#elif APP_DEMO_SELECT == APP_DEMO_TIMER
    return "CTIMER counter";
#elif APP_DEMO_SELECT == APP_DEMO_PWM
    return "CTIMER PWM";
#elif APP_DEMO_SELECT == APP_DEMO_BUTTON_GPIO
    return "WAKEUP SW2 PIO0_23 button input";
#elif APP_DEMO_SELECT == APP_DEMO_TSI_TOUCH
    return "TSI touch sensing on PIO1_3";
#elif APP_DEMO_SELECT == APP_DEMO_RGB_LED
    return "RGB LED D2 control";
#elif APP_DEMO_SELECT == APP_DEMO_RGB_PWM_LED
    return "RGB LED D2 PWM color control";
#elif APP_DEMO_SELECT == APP_DEMO_I3C_P3T1755
    return "I3C P3T1755 temperature sensor";
#elif APP_DEMO_SELECT == APP_DEMO_I2C_P3T1755
    return "I2C P3T1755 temperature sensor on LPI2C5";
#elif APP_DEMO_SELECT == APP_DEMO_FLEXSPI_W25Q64
    return "FlexSPI W25Q64 external QSPI flash";
#elif APP_DEMO_SELECT == APP_DEMO_UART_COMMAND
    return "UART command router";
#else
    return "idle";
#endif
}
