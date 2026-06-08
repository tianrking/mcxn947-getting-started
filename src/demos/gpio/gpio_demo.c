/*
 * @file gpio_demo.c
 * @brief GPIO 输出演示 —— 控制 FRDM-MCXN947 开发板上 D2 RGB LED 的红色通道闪烁
 *
 * 【新手导读】
 * - 本 demo 展示了 NXP GPIO 驱动库中最核心的输出功能。
 * - 涉及的 NXP SDK 函数：
 *   ✅ GPIO_PinInit()    — 初始化 GPIO 引脚为数字输出模式
 *   ✅ GPIO_PortToggle() — 翻转引脚电平（用于 LED 闪烁）
 *   ✅ APP_InitRedLedGpioPin() — 板级初始化（引脚复用配置）
 * - 涉及的 NXP SDK 类型：
 *   ✅ gpio_pin_config_t       — GPIO 引脚配置结构体
 *   ✅ kGPIO_DigitalOutput     — 数字输出模式枚举值
 * - 涉及的板级定义：
 *   ✅ BOARD_LED_RED_GPIO / BOARD_LED_RED_GPIO_PIN — 红色 LED 引脚定义（board.h）
 *
 * 【GPIO 输出 API 详解】
 *
 * GPIO_PinWrite(base, pin, output)：
 *   - 设置单个引脚的输出电平
 *   - output: 0=低电平, 1=高电平
 *   - 底层：写入 PSOR（置位）或 PCOR（清零）寄存器
 *
 * GPIO_PortSet(base, mask)：
 *   - 将 mask 位掩码对应的引脚全部设为高电平
 *   - 例如 GPIO_PortSet(GPIO0, (1<<10)|(1<<27)) 将 P0_10 和 P0_27 同时拉高
 *
 * GPIO_PortClear(base, mask)：
 *   - 将 mask 位掩码对应的引脚全部设为低电平
 *
 * GPIO_PortToggle(base, mask)：
 *   - 翻转 mask 位掩码对应引脚的电平（高→低，低→高）
 *   - 底层：写入 PTOR（翻转）寄存器
 *   - 本 demo 使用此函数实现 LED 闪烁
 *
 * 【硬件连接】
 *   红色 LED → P0_10 / GPIO0 pin 10
 *   LED 为"低电平有效"：GPIO 输出 0 时 LED 亮，输出 1 时 LED 灭
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（引脚初始化函数） */
#include "board.h"            /* 板级定义：BOARD_LED_RED_GPIO、BOARD_LED_RED_GPIO_PIN 等 */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_gpio.h"         /* NXP GPIO 驱动库 */

/**
 * @brief GPIO 输出演示的 FreeRTOS 任务入口函数
 *
 * 功能：初始化红色 LED 引脚为数字输出模式，然后在主循环中每 500ms 翻转一次
 * LED 状态，实现闪烁效果。
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void gpio_demo_task(void *pvParameters)
{
    (void)pvParameters;

    /* ---- 第1步：引脚复用初始化 ---- */
    /*
     * APP_InitRedLedGpioPin()
     * 功能：将红色 LED 对应的引脚（P0_10）配置为 GPIO 功能模式
     */
    APP_InitRedLedGpioPin();

    /* ---- 第2步：配置 GPIO 引脚为输出模式 ---- */
    /*
     * gpio_pin_config_t 结构体：
     *   pinDirection = kGPIO_DigitalOutput → 数字输出模式
     *   outputLogic  = 1U                 → 初始输出高电平
     *     因为 LED 是低电平有效的，初始设为 1（高电平）= LED 初始为灭
     */
    gpio_pin_config_t led_config = {
        kGPIO_DigitalOutput,  /* 方向：数字输出 */
        1U,                    /* 初始电平：高电平 = LED 灭（低电平有效） */
    };

    /*
     * 【NXP SDK】GPIO_PinInit(base, pin, &config)
     *
     * 功能：初始化 GPIO 引脚
     * 参数1：BOARD_LED_RED_GPIO    — 红色 LED 的 GPIO 端口（GPIO0）
     * 参数2：BOARD_LED_RED_GPIO_PIN — 红色 LED 的引脚号（10，即 P0_10）
     * 参数3：&led_config            — 指向配置结构体的指针
     *
     * BOARD_LED_xxx 宏定义在 board.h 中，方便移植到不同开发板
     */
    GPIO_PinInit(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN, &led_config);

    PRINTF("GPIO demo toggles the red LED on GPIO0 pin 10.\r\n");

    /* ---- 第3步：主循环 —— LED 闪烁 ---- */
    for (;;)
    {
        /*
         * 【NXP SDK】GPIO_PortToggle(base, mask)
         *
         * 功能：翻转指定引脚的电平
         * 参数1：base — GPIO 端口指针
         * 参数2：mask — 引脚位掩码（1 << pin_number）
         *
         * 本例：翻转 GPIO0 pin 10，即红色 LED 引脚
         * 每次调用后 LED 状态切换（亮→灭→亮→...）
         *
         * 底层实现：写入 PTOR（Port Toggle Output Register）
         *   PTOR 的特点：只翻转 mask 中为 1 的位对应的引脚，其他位不受影响
         *   这是一种原子操作，不会影响同一端口上其他引脚的状态
         */
        GPIO_PortToggle(BOARD_LED_RED_GPIO, 1UL << BOARD_LED_RED_GPIO_PIN);

        PRINTF("GPIO red LED toggled.\r\n");

        /* FreeRTOS 延时 500ms，控制闪烁频率 */
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
