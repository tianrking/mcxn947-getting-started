/*
 * @file rgb_pwm_led_demo.c
 * @brief RGB PWM LED 演示 —— 使用 NXP MCX N947 的 CTIMER 外设生成 PWM 信号，
 *        驱动 FRDM-MCXN947 开发板上 D2 RGB LED 的红/绿/蓝三个通道，
 *        通过按键 SW2 控制色轮旋转。
 *
 * 【新手导读】
 * - CTIMER（Standard Timer）是 NXP LPC/MCX 系列微控制器内置的通用定时器外设，
 *   它可以产生 PWM 输出。CTIMER0/CTIMER1 是两个独立的定时器实例。
 * - PWM（脉宽调制）通过改变高电平占整个周期的比例（占空比）来控制 LED 亮度。
 * - RGB LED 由红、绿、蓝三个 LED 组成，混合不同亮度即可显示各种颜色。
 * - 本文件中所有以 CTIMER_ / GPIO_ / APP_ 开头的函数均为 NXP SDK（fsl_ 驱动库）提供。
 */

#include "FreeRTOS.h"   /* FreeRTOS 内核头文件，提供任务管理、延时等 RTOS 功能 */
#include "task.h"        /* FreeRTOS 任务相关 API，如 vTaskDelay、pdMS_TO_TICKS */

#include "app.h"             /* 板级应用配置头文件，定义了引脚映射、定时器通道等宏（APP_ 前缀） */
#include "fsl_ctimer.h"      /* NXP CTIMER 驱动头文件，提供 CTIMER_Init / CTIMER_SetupPwm 等函数 */
#include "fsl_debug_console.h" /* NXP 调试串口头文件，提供 PRINTF 宏（通过串口输出调试信息） */
#include "fsl_gpio.h"        /* NXP GPIO 驱动头文件，提供 GPIO_PinInit / GPIO_PinRead 等函数 */

#include <stdbool.h>

/* 按键消抖采样次数 —— 连续读取到相同电平的次数达到此值才认为按键状态真正改变 */
#define BUTTON_DEBOUNCE_SAMPLES     3U

/* RGB LED 的 PWM 频率，单位 Hz。1000Hz 即每秒闪烁 1000 次，人眼无法察觉闪烁 */
#define RGB_PWM_FREQ_HZ             1000U

/* 每次色轮步进的时间间隔（毫秒），即 FreeRTOS 任务循环的延时时间 */
#define RGB_PWM_STEP_INTERVAL_MS    40U

/* 每隔多少个 PWM 步进周期打印一次当前颜色状态 */
#define RGB_PWM_STATUS_INTERVAL     25U

/**
 * @brief RGB 颜色结构体，存储红/绿/蓝三个通道的亮度百分比（0~100）
 */
typedef struct _rgb_pwm_color
{
    uint8_t red;    /* 红色亮度 0~100 */
    uint8_t green;  /* 绿色亮度 0~100 */
    uint8_t blue;   /* 蓝色亮度 0~100 */
} rgb_pwm_color_t;

/**
 * @brief 将按键电平转换为可读字符串
 *
 * @param level  GPIO 读取到的电平值（0 或 1）
 * @return 按下或释放的英文字符串
 */
static const char *button_state_name(uint32_t level)
{
    /* APP_WAKEUP_BUTTON_PRESSED_LEVEL 在 app.h 中定义，表示按键按下时的 GPIO 电平 */
    return (level == APP_WAKEUP_BUTTON_PRESSED_LEVEL) ? "pressed" : "released";
}

/**
 * @brief 将 LED 亮度值转换为 PWM 占空比
 *
 * 【重要概念】FRDM-MCXN947 的 RGB LED 是"低电平有效"（Active Low）的，
 * 即 GPIO 输出低电平时 LED 点亮，高电平时 LED 熄灭。
 * 因此亮度 100% 对应 PWM 占空比 0%（一直低电平 = 全亮），
 * 亮度 0% 对应 PWM 占空比 100%（一直高电平 = 全灭）。
 *
 * @param brightness LED 亮度百分比 0~100（0=灭，100=全亮）
 * @return PWM 占空比百分比 0~100
 */
static uint8_t active_low_led_to_pwm_duty(uint8_t brightness)
{
    return (uint8_t)(100U - brightness);
}

/**
 * @brief 将 RGB 颜色值写入三个 PWM 通道，实际控制 LED 显示颜色
 *
 * 【NXP SDK 函数】CTIMER_UpdatePwmDutycycle()
 *   - 功能：动态修改已配置好的 CTIMER PWM 通道的占空比，无需重新初始化定时器。
 *   - 参数1：CTIMER 实例（如 CTIMER0 或 CTIMER1）
 *   - 参数2：周期匹配通道号（用于定义 PWM 周期）
 *   - 参数3：占空比匹配通道号（用于定义高/低电平切换点）
 *   - 参数4：新的占空比百分比（0~100）
 *   - 返回值：kStatus_Success 表示成功
 *
 * 引脚映射（在 app.h 中通过 APP_RGB_PWM_xxx 宏定义）：
 *   红色 LED → P0_10 / CT0_MAT0（CTIMER0 的 Match 0 通道）
 *   绿色 LED → P0_27 / CT0_MAT3（CTIMER0 的 Match 3 通道）
 *   蓝色 LED → P1_2  / CT1_MAT0（CTIMER1 的 Match 0 通道）
 *
 * @param color RGB 颜色值
 */
static void rgb_pwm_led_write(rgb_pwm_color_t color)
{
    /* 更新红色通道 PWM 占空比 —— 使用 CTIMER0 */
    CTIMER_UpdatePwmDutycycle(APP_RGB_PWM_RED_TIMER, APP_RGB_PWM_CTIMER0_PERIOD, APP_RGB_PWM_RED_MATCH,
                              active_low_led_to_pwm_duty(color.red));
    /* 更新绿色通道 PWM 占空比 —— 使用 CTIMER0 */
    CTIMER_UpdatePwmDutycycle(APP_RGB_PWM_GREEN_TIMER, APP_RGB_PWM_CTIMER0_PERIOD, APP_RGB_PWM_GREEN_MATCH,
                              active_low_led_to_pwm_duty(color.green));
    /* 更新蓝色通道 PWM 占空比 —— 使用 CTIMER1 */
    CTIMER_UpdatePwmDutycycle(APP_RGB_PWM_BLUE_TIMER, APP_RGB_PWM_CTIMER1_PERIOD, APP_RGB_PWM_BLUE_MATCH,
                              active_low_led_to_pwm_duty(color.blue));
}

/**
 * @brief 色轮算法 —— 将 0~599 的位置值转换为 RGB 颜色
 *
 * 色轮将 360° 色相均匀分为 600 个离散位置，每个位置对应一种颜色。
 * 算法把 600 个位置分为 6 段（每段 100 个位置），每段完成两种颜色通道的渐变：
 *   段0 (0~99):   红=100%, 绿 0→100%, 蓝=0%     （红→黄）
 *   段1 (100~199): 红 100→0%, 绿=100%, 蓝=0%     （黄→绿）
 *   段2 (200~299): 红=0%, 绿=100%, 蓝 0→100%     （绿→青）
 *   段3 (300~399): 红=0%, 绿 100→0%, 蓝=100%     （青→蓝）
 *   段4 (400~499): 红 0→100%, 绿=0%, 蓝=100%     （蓝→紫）
 *   段5 (500~599): 红=100%, 绿=0%, 蓝 100→0%     （紫→红）
 *
 * @param position 色轮位置 0~599
 * @return RGB 颜色结构体
 */
static rgb_pwm_color_t color_wheel(uint16_t position)
{
    uint16_t segment = position / 100U;  /* 计算当前属于哪一段（0~5） */
    uint8_t offset = (uint8_t)(position % 100U); /* 段内偏移，用于线性渐变 */

    switch (segment)
    {
        case 0U:
            return (rgb_pwm_color_t){100U, offset, 0U};
        case 1U:
            return (rgb_pwm_color_t){(uint8_t)(100U - offset), 100U, 0U};
        case 2U:
            return (rgb_pwm_color_t){0U, 100U, offset};
        case 3U:
            return (rgb_pwm_color_t){0U, (uint8_t)(100U - offset), 100U};
        case 4U:
            return (rgb_pwm_color_t){offset, 0U, 100U};
        default:
            return (rgb_pwm_color_t){100U, 0U, (uint8_t)(100U - offset)};
    }
}

/**
 * @brief 初始化 RGB LED 的 PWM 硬件（CTIMER 外设配置）
 *
 * 本函数完成以下步骤：
 *   1. 配置引脚复用（Pin Mux），将 GPIO 引脚切换为 CTIMER Match 输出功能
 *   2. 获取 CTIMER 默认配置并初始化 CTIMER0 和 CTIMER1
 *   3. 在两个定时器上分别设置 PWM 通道（红/绿用 CTIMER0，蓝用 CTIMER1）
 *   4. 启动两个定时器，PWM 信号开始输出
 *
 * 【NXP SDK 函数说明】
 *
 * APP_InitRgbPwmLedPins():
 *   - 板级初始化函数（定义在 app.c / pin_mux.c 中）
 *   - 功能：将 RGB LED 对应的引脚配置为 CTIMER Match 输出模式（而非普通 GPIO 模式）
 *
 * CTIMER_GetDefaultConfig(&config):
 *   - 获取 CTIMER 的默认配置参数（如时钟分频等），存入 config 结构体
 *
 * CTIMER_Init(CTIMERx, &config):
 *   - 用 config 参数初始化指定的 CTIMER 实例（CTIMER0 或 CTIMER1）
 *   - 初始化后定时器处于停止状态，需手动调用 CTIMER_StartTimer 启动
 *
 * CTIMER_SetupPwm(timer, periodMatch, dutyMatch, dutyPercent, pwmFreqHz, srcClockHz, enableInt):
 *   - 在指定 CTIMER 上配置一个 PWM 通道
 *   - 参数1：CTIMER 实例指针（CTIMER0 / CTIMER1）
 *   - 参数2：周期匹配通道号（Match 通道），用于定义 PWM 周期
 *   - 参数3：占空比匹配通道号，用于定义翻转点（高→低 的时刻）
 *   - 参数4：初始占空比百分比（0~100）
 *   - 参数5：目标 PWM 频率（Hz）
 *   - 参数6：输入时钟频率（Hz），用于计算匹配寄存器的计数值
 *   - 参数7：是否启用定时器中断（此处 false = 不启用中断）
 *   - 返回值：kStatus_Success 表示成功
 *
 * CTIMER_StartTimer(CTIMERx):
 *   - 启动定时器开始计数，PWM 信号随即输出到引脚
 */
static void rgb_pwm_led_init(void)
{
    ctimer_config_t config; /* NXP CTIMER 配置结构体，存放时钟分频等参数 */

    /* 第1步：配置引脚复用，将 RGB LED 引脚设置为 CTIMER Match 输出功能 */
    APP_InitRgbPwmLedPins();

    /* 第2步：获取 CTIMER 默认配置（时钟不分频等默认值） */
    CTIMER_GetDefaultConfig(&config);
    /* 用默认配置初始化 CTIMER0（红、绿通道共用） */
    CTIMER_Init(CTIMER0, &config);
    /* 用相同的默认配置初始化 CTIMER1（蓝色通道） */
    CTIMER_Init(CTIMER1, &config);

    /* 第3步：在 CTIMER0 上设置红色通道 PWM
     * - 周期通道：APP_RGB_PWM_CTIMER0_PERIOD
     * - 占空比通道：APP_RGB_PWM_RED_MATCH
     * - 初始占空比：100%（即全灭，因为是低电平有效的 LED）
     * - PWM 频率：1000Hz
     * - 输入时钟频率：APP_RGB_PWM_CTIMER0_CLK_FREQ（在 app.h 中定义）
     */
    (void)CTIMER_SetupPwm(CTIMER0, APP_RGB_PWM_CTIMER0_PERIOD, APP_RGB_PWM_RED_MATCH, 100U, RGB_PWM_FREQ_HZ,
                          APP_RGB_PWM_CTIMER0_CLK_FREQ, false);
    /* 在同一个 CTIMER0 上设置绿色通道 PWM（共用同一个周期通道） */
    (void)CTIMER_SetupPwm(CTIMER0, APP_RGB_PWM_CTIMER0_PERIOD, APP_RGB_PWM_GREEN_MATCH, 100U, RGB_PWM_FREQ_HZ,
                          APP_RGB_PWM_CTIMER0_CLK_FREQ, false);
    /* 在 CTIMER1 上设置蓝色通道 PWM */
    (void)CTIMER_SetupPwm(CTIMER1, APP_RGB_PWM_CTIMER1_PERIOD, APP_RGB_PWM_BLUE_MATCH, 100U, RGB_PWM_FREQ_HZ,
                          APP_RGB_PWM_CTIMER1_CLK_FREQ, false);

    /* 第4步：启动两个定时器，PWM 信号开始输出 */
    CTIMER_StartTimer(CTIMER0);
    CTIMER_StartTimer(CTIMER1);
}

/**
 * @brief RGB PWM LED 演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   - 初始化唤醒按键（SW2）和 RGB LED 的 PWM 输出
 *   - 主循环中读取按键状态（带消抖），按下 SW2 时色轮持续旋转，
 *     释放 SW2 时颜色冻结在当前位置
 *   - 定期通过串口打印当前颜色状态
 *
 * 【NXP SDK / FreeRTOS 函数说明】
 *
 * APP_InitWakeupButtonGpioPin():
 *   - 板级初始化函数（定义在 app.c / pin_mux.c 中）
 *   - 功能：将 SW2 按键对应的引脚配置为 GPIO 输入模式
 *
 * GPIO_PinInit(gpio, pin, &config):
 *   - NXP GPIO 驱动函数，初始化指定 GPIO 引脚
 *   - 参数1：GPIO 端口号（如 GPIO0，对应 P0_x 引脚）
 *   - 参数2：引脚号（如 23，对应 PIO0_23）
 *   - 参数3：引脚配置结构体指针（方向、初始电平等）
 *
 * gpio_pin_config_t / kGPIO_DigitalInput:
 *   - NXP GPIO 引脚配置结构体
 *   - kGPIO_DigitalInput = 配置为数字输入模式
 *   - kGPIO_DigitalOutput = 配置为数字输出模式
 *
 * GPIO_PinRead(gpio, pin):
 *   - NXP GPIO 驱动函数，读取指定引脚的当前电平
 *   - 返回值：0（低电平）或 1（高电平）
 *
 * PRINTF(...):
 *   - NXP 调试串口输出宏（来自 fsl_debug_console.h）
 *   - 功能与标准 C 的 printf 相同，但输出目标为 MCU 的调试串口（UART）
 *   - 需要在硬件上连接串口调试工具（如 USB-TTL 转换器）才能看到输出
 *
 * vTaskDelay(ticks):
 *   - FreeRTOS API，将当前任务挂起指定的 tick 数
 *   - pdMS_TO_TICKS(ms) 宏将毫秒转换为 FreeRTOS tick 数
 *   - 例如 pdMS_TO_TICKS(40) 在 1000Hz tick 下等于 40 个 tick
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void rgb_pwm_led_demo_task(void *pvParameters)
{
    (void)pvParameters; /* 显式忽略未使用的参数，避免编译器警告 */

    /* ---- 初始化阶段 ---- */

    /* 配置 SW2 按键引脚的引脚复用（Pin Mux）为 GPIO 功能 */
    APP_InitWakeupButtonGpioPin();

    /* 配置 SW2 按键的 GPIO 参数：数字输入模式，默认输出值 0（输入模式下无意义） */
    gpio_pin_config_t input_config = {
        kGPIO_DigitalInput,  /* 方向：数字输入 */
        0U,                   /* 输出初始值（输入模式下此字段被忽略） */
    };

    /* NXP GPIO 驱动：初始化 SW2 按键对应的 GPIO 引脚 */
    GPIO_PinInit(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN, &input_config);

    /* 初始化 RGB LED 的 CTIMER PWM 硬件 */
    rgb_pwm_led_init();

    /* ---- 初始状态读取 ---- */

    /* 读取 SW2 按键的初始电平，作为"稳定状态"的初始值 */
    uint32_t stable_level = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);
    uint32_t last_sample = stable_level;  /* 上一次采样值 */
    uint32_t same_count = 0U;    /* 连续相同采样的计数器（用于消抖） */
    uint32_t status_count = 0U;  /* 状态打印计数器 */
    uint16_t wheel_position = 0U; /* 色轮当前位置（0~599） */
    rgb_pwm_color_t color = color_wheel(wheel_position); /* 初始颜色 */

    /* 将初始颜色写入 RGB LED */
    rgb_pwm_led_write(color);

    /* ---- 打印启动信息 ---- */
    PRINTF("RGB PWM LED demo: D2 red=P0_10/CT0_MAT0, green=P0_27/CT0_MAT3, blue=P1_2/CT1_MAT0.\r\n");
    PRINTF("Hold SW2 / PIO0_23 to run the PWM color wheel; release SW2 to freeze the current color.\r\n");
    PRINTF("Initial SW2 state: %s, level=%u\r\n", button_state_name(stable_level), (unsigned int)stable_level);
    PRINTF("RGB PWM color: r=%u%%, g=%u%%, b=%u%%\r\n", (unsigned int)color.red, (unsigned int)color.green,
           (unsigned int)color.blue);

    /* ---- 主循环 ---- */
    for (;;)
    {
        /* 读取按键当前电平 */
        uint32_t sample = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);

        /* 消抖逻辑：如果连续采样值相同，则增加计数器；
         * 如果采样值变化，则重置计数器。
         * 只有连续 BUTTON_DEBOUNCE_SAMPLES 次采样值相同，才认为是真实的按键状态变化。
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
            same_count = 0U;
        }

        /* 检测到按键状态确实发生了变化（经过消抖确认） */
        if ((same_count >= BUTTON_DEBOUNCE_SAMPLES) && (sample != stable_level))
        {
            stable_level = sample;
            /* NXP 串口打印：通知用户按键状态变化 */
            PRINTF("SW2 %s, level=%u\r\n", button_state_name(stable_level), (unsigned int)stable_level);
        }

        /* 如果按键处于按下状态，则步进色轮 */
        if (stable_level == APP_WAKEUP_BUTTON_PRESSED_LEVEL)
        {
            /* 色轮位置前进一步，600 取模实现循环（0→599→0→...） */
            wheel_position = (uint16_t)((wheel_position + 2U) % 600U);
            /* 根据新位置计算 RGB 颜色 */
            color = color_wheel(wheel_position);
            /* 更新 PWM 输出以显示新颜色 */
            rgb_pwm_led_write(color);

            /* 累计步进次数，每隔 RGB_PWM_STATUS_INTERVAL 步打印一次颜色 */
            status_count++;
            if (status_count >= RGB_PWM_STATUS_INTERVAL)
            {
                status_count = 0U;
                /* NXP 串口打印：输出当前 RGB 颜色百分比 */
                PRINTF("RGB PWM color: r=%u%%, g=%u%%, b=%u%%\r\n", (unsigned int)color.red,
                       (unsigned int)color.green, (unsigned int)color.blue);
            }
        }
        else
        {
            /* 按键释放时重置打印计数器 */
            status_count = 0U;
        }

        /* FreeRTOS 延时：挂起当前任务 RGB_PWM_STEP_INTERVAL_MS 毫秒（40ms），
         * 让出 CPU 给其他 FreeRTOS 任务执行。
         * pdMS_TO_TICKS() 将毫秒转换为系统 tick 数。 */
        vTaskDelay(pdMS_TO_TICKS(RGB_PWM_STEP_INTERVAL_MS));
    }
}
