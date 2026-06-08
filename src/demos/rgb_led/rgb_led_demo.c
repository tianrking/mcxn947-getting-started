/*
 * @file rgb_led_demo.c
 * @brief RGB LED 演示 —— 使用 GPIO 直接控制 FRDM-MCXN947 开发板上 D2 RGB LED
 *        的红/绿/蓝三个通道，通过按键 SW2 切换 8 种预设颜色。
 *
 * 【新手导读】
 * - 与 rgb_pwm_led_demo 不同，本 demo 使用 GPIO 直接开/关每个 LED 通道，
 *   因此只能显示 8 种颜色（红/绿/蓝/黄/青/紫/白/灭），不支持亮度渐变。
 * - 涉及的 NXP SDK 函数：
 *   ✅ GPIO_PinInit()    — 初始化 GPIO 引脚
 *   ✅ GPIO_PinWrite()   — 设置引脚输出电平（开/关单个 LED）
 *   ✅ GPIO_PinRead()    — 读取按键输入电平
 * - 涉及的板级宏：
 *   ✅ BOARD_LED_RED_GPIO / BOARD_LED_RED_GPIO_PIN    — 红色 LED
 *   ✅ BOARD_LED_GREEN_GPIO / BOARD_LED_GREEN_GPIO_PIN — 绿色 LED
 *   ✅ BOARD_LED_BLUE_GPIO / BOARD_LED_BLUE_GPIO_PIN   — 蓝色 LED
 *   ✅ LOGIC_LED_ON / LOGIC_LED_OFF                     — LED 亮/灭的电平值
 *
 * 【GPIO_PinWrite() 详解】
 *
 *   void GPIO_PinWrite(GPIO_Type *base, uint32_t pin, uint8_t output)
 *
 *   功能：设置单个引脚的输出电平
 *   参数1：base   — GPIO 端口指针（如 GPIO0）
 *   参数2：pin    — 引脚编号（0~31）
 *   参数3：output — 输出电平值：0=低电平, 1=高电平
 *
 *   底层实现：
 *     output == 0 → 写入 PCOR（Port Clear Output Register）→ 引脚拉低
 *     output == 1 → 写入 PSOR（Port Set Output Register）   → 引脚拉高
 *
 *   与其他输出函数的区别：
 *     GPIO_PortSet(base, mask)    — 批量设高（按位掩码）
 *     GPIO_PortClear(base, mask)  — 批量设低（按位掩码）
 *     GPIO_PortToggle(base, mask) — 批量翻转（按位掩码）
 *     GPIO_PinWrite(base, pin, v) — 单引脚设置（按引脚号）
 *
 * 【LED 电平逻辑】
 *   FRDM-MCXN947 的 RGB LED 为"低电平有效"（Active Low）：
 *     LOGIC_LED_ON  = 0（GPIO 输出低电平 → LED 亮）
 *     LOGIC_LED_OFF = 1（GPIO 输出高电平 → LED 灭）
 *
 * 【硬件连接】
 *   红色 LED → P0_10 / GPIO0 pin 10
 *   绿色 LED → P0_27 / GPIO0 pin 27
 *   蓝色 LED → P1_2  / GPIO1 pin 2
 *   SW2 按键 → PIO0_23 / GPIO0 pin 23（低电平有效）
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（按键引脚、初始化函数等） */
#include "board.h"            /* 板级定义：LED GPIO、LOGIC_LED_ON/OFF 等 */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_gpio.h"         /* NXP GPIO 驱动库 */

#include <stdbool.h>

/* 按键消抖采样次数 */
#define BUTTON_DEBOUNCE_SAMPLES 3U
/* 颜色切换间隔（毫秒），按住 SW2 时每隔这么长时间切换一次颜色 */
#define RGB_LED_STEP_INTERVAL_MS 500U

/**
 * @brief RGB LED 颜色定义结构体
 *
 * 每种颜色由颜色名称和三个布尔值组成：
 *   red/green/blue = true  → 对应通道 LED 亮
 *   red/green/blue = false → 对应通道 LED 灭
 */
typedef struct _rgb_led_color
{
    const char *name;  /* 颜色名称（用于串口打印） */
    bool red;          /* 红色通道：true=亮, false=灭 */
    bool green;        /* 绿色通道：true=亮, false=灭 */
    bool blue;         /* 蓝色通道：true=亮, false=灭 */
} rgb_led_color_t;

/**
 * @brief 将 RGB 开关状态写入三个 LED 通道
 *
 * 【NXP SDK】GPIO_PinWrite(base, pin, output)
 *   根据布尔值选择 LOGIC_LED_ON 或 LOGIC_LED_OFF：
 *   - true  → LOGIC_LED_ON  (=0) → 引脚输出低电平 → LED 亮
 *   - false → LOGIC_LED_OFF (=1) → 引脚输出高电平 → LED 灭
 *
 * @param red   红色通道开关
 * @param green 绿色通道开关
 * @param blue  蓝色通道开关
 */
static void rgb_led_write(bool red, bool green, bool blue)
{
    GPIO_PinWrite(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN, red ? LOGIC_LED_ON : LOGIC_LED_OFF);
    GPIO_PinWrite(BOARD_LED_GREEN_GPIO, BOARD_LED_GREEN_GPIO_PIN, green ? LOGIC_LED_ON : LOGIC_LED_OFF);
    GPIO_PinWrite(BOARD_LED_BLUE_GPIO, BOARD_LED_BLUE_GPIO_PIN, blue ? LOGIC_LED_ON : LOGIC_LED_OFF);
}

/**
 * @brief 将按键电平转换为可读字符串
 */
static const char *button_state_name(uint32_t level)
{
    return (level == APP_WAKEUP_BUTTON_PRESSED_LEVEL) ? "pressed" : "released";
}

/**
 * @brief RGB LED 演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   - 初始化 RGB LED 三个通道的引脚为 GPIO 输出模式
 *   - 初始化 SW2 按键引脚为 GPIO 输入模式
 *   - 按住 SW2 时自动循环切换 8 种预设颜色
 *   - 释放 SW2 时保持当前颜色
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void rgb_led_demo_task(void *pvParameters)
{
    (void)pvParameters;

    /* ---- 第1步：引脚复用初始化 ---- */
    /* 将 RGB LED 和 SW2 按键的引脚配置为 GPIO 功能模式 */
    APP_InitRgbLedPins();
    APP_InitWakeupButtonGpioPin();

    /* ---- 第2步：配置 LED 引脚为数字输出 ---- */
    /*
     * outputLogic = LOGIC_LED_OFF → 初始状态为灭（高电平）
     * LOGIC_LED_OFF 定义在 board.h 中，值为 1（因为 LED 低电平有效）
     */
    gpio_pin_config_t led_config = {
        kGPIO_DigitalOutput,  /* 数字输出模式 */
        LOGIC_LED_OFF,        /* 初始电平：LED 灭 */
    };

    /* 初始化 RGB LED 的三个 GPIO 引脚 */
    GPIO_PinInit(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN, &led_config);
    GPIO_PinInit(BOARD_LED_GREEN_GPIO, BOARD_LED_GREEN_GPIO_PIN, &led_config);
    GPIO_PinInit(BOARD_LED_BLUE_GPIO, BOARD_LED_BLUE_GPIO_PIN, &led_config);

    /* ---- 第3步：配置 SW2 按键引脚为数字输入 ---- */
    gpio_pin_config_t input_config = {
        kGPIO_DigitalInput,  /* 数字输入模式 */
        0U,                   /* 输出初始值（输入模式下忽略） */
    };

    GPIO_PinInit(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN, &input_config);

    /* ---- 第4步：定义 8 种预设颜色 ---- */
    /*
     * RGB 三通道各有 2 种状态（亮/灭），共 2³ = 8 种组合
     * 混色原理：
     *   红 + 绿 = 黄     红 + 蓝 = 紫
     *   绿 + 蓝 = 青     红 + 绿 + 蓝 = 白
     */
    const rgb_led_color_t colors[] = {
        {"red", true, false, false},     /* 红 */
        {"green", false, true, false},   /* 绿 */
        {"blue", false, false, true},    /* 蓝 */
        {"yellow", true, true, false},   /* 黄 = 红+绿 */
        {"cyan", false, true, true},     /* 青 = 绿+蓝 */
        {"magenta", true, false, true},  /* 紫 = 红+蓝 */
        {"white", true, true, true},     /* 白 = 红+绿+蓝 */
        {"off", false, false, false},    /* 全灭 */
    };
    const uint32_t color_count = sizeof(colors) / sizeof(colors[0]);

    /* ---- 第5步：读取初始状态 ---- */
    uint32_t color_index = 0U;
    uint32_t stable_level = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);
    uint32_t last_sample = stable_level;
    uint32_t same_count = 0U;
    uint32_t held_ticks = 0U; /* 按键持续按下的计数（用于定时切换颜色） */

    /* 设置初始颜色（红色） */
    rgb_led_write(colors[color_index].red, colors[color_index].green, colors[color_index].blue);

    /* 打印启动信息 */
    PRINTF("RGB LED demo: D2 red=P0_10, green=P0_27, blue=P1_2.\r\n");
    PRINTF("Board LEDs are active-low: GPIO 0=on, GPIO 1=off.\r\n");
    PRINTF("Hold SW2 / PIO0_23 to cycle colors; release SW2 to keep the current color.\r\n");
    PRINTF("Initial SW2 state: %s, level=%u\r\n", button_state_name(stable_level), (unsigned int)stable_level);
    PRINTF("RGB LED color: %s\r\n", colors[color_index].name);

    /* ---- 主循环 ---- */
    for (;;)
    {
        /* 读取按键当前电平 */
        uint32_t sample = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);

        /* 软件消抖（与 button_gpio_demo 相同的逻辑） */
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
            same_count = 0U;
        }

        /* 检测到按键状态变化 */
        if ((same_count >= BUTTON_DEBOUNCE_SAMPLES) && (sample != stable_level))
        {
            stable_level = sample;
            held_ticks = 0U; /* 状态变化时重置计时 */
            PRINTF("SW2 %s, level=%u\r\n", button_state_name(stable_level), (unsigned int)stable_level);
        }

        /* 按键按下时：累计计时，达到间隔后切换颜色 */
        if (stable_level == APP_WAKEUP_BUTTON_PRESSED_LEVEL)
        {
            held_ticks++;

            /*
             * 每隔 (RGB_LED_STEP_INTERVAL_MS / 20) 次循环切换一次颜色
             * 主循环周期 = 20ms，间隔 = 500ms → 每 25 次循环切换一次
             */
            if (held_ticks >= (RGB_LED_STEP_INTERVAL_MS / 20U))
            {
                held_ticks = 0U;
                /* 循环切换到下一种颜色（0→1→...→7→0→...） */
                color_index = (color_index + 1U) % color_count;
                rgb_led_write(colors[color_index].red, colors[color_index].green, colors[color_index].blue);
                PRINTF("RGB LED color: %s\r\n", colors[color_index].name);
            }
        }

        /* 主循环周期 20ms */
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
