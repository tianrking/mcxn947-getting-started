/*
 * @file button_gpio_demo.c
 * @brief 按键 GPIO 输入演示 —— 读取 FRDM-MCXN947 开发板上 SW2 按键的状态
 *        并通过串口打印按键按下/释放事件，带软件消抖处理。
 *
 * 【新手导读】
 * - 本 demo 展示了 NXP GPIO 驱动库（fsl_gpio.h）中最核心的输入功能。
 * - 涉及的 NXP SDK 函数：
 *   ✅ GPIO_PinInit()    — 初始化 GPIO 引脚（方向、初始电平）
 *   ✅ GPIO_PinRead()    — 读取 GPIO 引脚的当前电平
 *   ✅ APP_InitWakeupButtonGpioPin() — 板级初始化（引脚复用配置）
 * - 涉及的 NXP SDK 类型：
 *   ✅ gpio_pin_config_t — GPIO 引脚配置结构体
 *   ✅ kGPIO_DigitalInput — 数字输入模式枚举值
 *
 * 【GPIO 驱动库（fsl_gpio.h）完整 API 速查】
 *
 * 初始化：
 *   GPIO_PortInit(base)                          — 启用 GPIO 端口时钟
 *   GPIO_PinInit(base, pin, &config)             — 初始化单个引脚（输入/输出模式+初始电平）
 *
 * 输出操作（需配置为 kGPIO_DigitalOutput）：
 *   GPIO_PinWrite(base, pin, output)             — 设置单个引脚输出电平（0 或 1）
 *   GPIO_PortSet(base, mask)                     — 将 mask 对应的引脚设为高电平
 *   GPIO_PortClear(base, mask)                   — 将 mask 对应的引脚设为低电平
 *   GPIO_PortToggle(base, mask)                  — 翻转 mask 对应引脚的电平
 *
 * 输入操作（需配置为 kGPIO_DigitalInput）：
 *   GPIO_PinRead(base, pin)                      — 读取单个引脚的电平（返回 0 或 1）
 *
 * 中断配置（MCX 系列支持）：
 *   GPIO_SetPinInterruptConfig(base, pin, config) — 配置引脚中断触发方式
 *     可选触发方式：
 *       kGPIO_InterruptRisingEdge   — 上升沿触发
 *       kGPIO_InterruptFallingEdge  — 下降沿触发
 *       kGPIO_InterruptEitherEdge   — 双边沿触发
 *       kGPIO_InterruptLogicZero    — 低电平触发
 *       kGPIO_InterruptLogicOne     — 高电平触发
 *       kGPIO_DMARisingEdge         — 上升沿 DMA 请求
 *       kGPIO_DMAFallingEdge        — 下降沿 DMA 请求
 *   GPIO_PortGetInterruptFlags(base)             — 读取中断标志位
 *   GPIO_PortClearInterruptFlags(base, mask)     — 清除中断标志位
 *
 * 【gpio_pin_config_t 结构体】
 *   typedef struct {
 *       gpio_pin_direction_t pinDirection;  // 方向：kGPIO_DigitalInput 或 kGPIO_DigitalOutput
 *       uint8_t outputLogic;                // 输出初始电平（仅输出模式有效，输入模式忽略）
 *   } gpio_pin_config_t;
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（引脚映射宏定义） */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_gpio.h"         /* NXP GPIO 驱动库（PinInit / PinRead 等） */

/* 按键消抖采样次数 —— 连续读取到相同电平达到此次数才认为按键状态真正改变 */
#define BUTTON_DEBOUNCE_SAMPLES 3U

/**
 * @brief 将按键电平值转换为可读字符串
 *
 * @param level GPIO 读取到的电平值（0 或 1）
 * @return 按下或释放的英文字符串
 */
static const char *button_state_name(uint32_t level)
{
    /* APP_WAKEUP_BUTTON_PRESSED_LEVEL 在 app.h 中定义，表示 SW2 按下时的电平 */
    return (level == APP_WAKEUP_BUTTON_PRESSED_LEVEL) ? "pressed" : "released";
}

/**
 * @brief 按键 GPIO 演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   - 初始化 SW2 按键引脚为 GPIO 数字输入模式
 *   - 主循环中持续读取按键电平，带软件消抖处理
 *   - 检测到按键状态变化时通过串口打印信息
 *
 * 【硬件连接】
 *   SW2 按键 → PIO0_23 / GPIO0 pin 23
 *   按键为"低电平有效"（Active Low）：释放时为高电平(1)，按下时为低电平(0)
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void button_gpio_demo_task(void *pvParameters)
{
    (void)pvParameters; /* 显式忽略未使用的参数，避免编译器警告 */

    /* ---- 第1步：引脚复用初始化 ---- */
    /*
     * APP_InitWakeupButtonGpioPin()
     * 功能：将 SW2 对应的引脚（PIO0_23）配置为 GPIO 功能模式
     * 在 NXP MCU 中，每个引脚有多种复用功能（GPIO、UART、I2C 等），
     * 需要先通过引脚复用寄存器选择 GPIO 模式，才能使用 GPIO 驱动。
     */
    APP_InitWakeupButtonGpioPin();

    /* ---- 第2步：配置 GPIO 引脚参数 ---- */
    /*
     * gpio_pin_config_t 结构体：NXP GPIO 引脚配置
     *   pinDirection = kGPIO_DigitalInput → 数字输入模式
     *   outputLogic  = 0U                → 输出初始值（输入模式下被忽略）
     *
     * 其他可选方向：
     *   kGPIO_DigitalOutput → 数字输出模式
     */
    gpio_pin_config_t input_config = {
        kGPIO_DigitalInput,  /* 方向：数字输入 */
        0U,                   /* 输出初始值（输入模式下此字段被忽略） */
    };

    /*
     * 【NXP SDK】GPIO_PinInit(base, pin, &config)
     *
     * 功能：初始化指定 GPIO 引脚
     * 参数1：base — GPIO 端口指针（如 GPIO0、GPIO1）
     *        在 MCXN947 上，GPIO0 对应 P0_x 引脚，GPIO1 对应 P1_x 引脚
     * 参数2：pin  — 引脚编号（0~31）
     * 参数3：config — 指向引脚配置结构体的指针
     *
     * APP_WAKEUP_BUTTON_GPIO 和 APP_WAKEUP_BUTTON_GPIO_PIN
     * 在 app.h 中定义为 GPIO0 和 23，即 SW2 按键对应的引脚
     */
    GPIO_PinInit(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN, &input_config);

    /* ---- 第3步：读取初始状态 ---- */
    /*
     * 【NXP SDK】GPIO_PinRead(base, pin)
     *
     * 功能：读取指定 GPIO 引脚的当前电平
     * 参数1：base — GPIO 端口指针
     * 参数2：pin  — 引脚编号
     * 返回值：0（低电平）或 1（高电平）
     *
     * 底层实现：读取端口数据输入寄存器（PDIR）的对应位
     */
    uint32_t stable_level = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);
    uint32_t last_sample  = stable_level;  /* 上一次采样值 */
    uint32_t same_count   = 0U;            /* 连续相同采样计数器 */

    /* 打印启动信息 */
    PRINTF("Wakeup button GPIO demo: SW2 / PIO0_23 / GPIO0 pin 23.\r\n");
    PRINTF("The board button is active-low: released=1, pressed=0.\r\n");
    PRINTF("Initial SW2 state: %s, level=%u\r\n", button_state_name(stable_level), (unsigned int)stable_level);

    /* ---- 第4步：主循环 —— 读取按键 + 软件消抖 ---- */
    for (;;)
    {
        /* 读取按键当前电平 */
        uint32_t sample = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);

        /*
         * 软件消抖逻辑：
         *
         * 机械按键在按下/释放瞬间会产生数毫秒的抖动（电平快速跳变），
         * 如果不做消抖处理，一次按键操作可能被误判为多次。
         *
         * 消抖策略：
         *   - 每次采样值与上一次相同 → same_count 递增（最多到 BUTTON_DEBOUNCE_SAMPLES）
         *   - 采样值发生变化 → same_count 归零，记录新采样值
         *   - 当 same_count >= BUTTON_DEBOUNCE_SAMPLES 且采样值不同于稳定状态 → 确认状态变化
         *
         * BUTTON_DEBOUNCE_SAMPLES=3，循环周期 20ms，即需要 60ms 确认状态变化。
         */
        if (sample == last_sample)
        {
            if (same_count < BUTTON_DEBOUNCE_SAMPLES)
            {
                same_count++;
            }
        }
        else
        {
            last_sample = sample;
            same_count  = 0U;
        }

        /* 确认按键状态确实发生了变化 */
        if ((same_count >= BUTTON_DEBOUNCE_SAMPLES) && (sample != stable_level))
        {
            stable_level = sample;
            PRINTF("SW2 %s, level=%u\r\n", button_state_name(stable_level), (unsigned int)stable_level);
        }

        /* FreeRTOS 延时 20ms —— 控制采样间隔 */
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
