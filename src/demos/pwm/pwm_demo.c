/*
 * @file pwm_demo.c
 * @brief CTIMER PWM 演示 —— 使用 MCXN947 的 CTIMER0 Match 0 通道生成固定频率、
 *        固定占空比的 PWM 信号，驱动引脚 PIO0_10 输出方波。
 *
 * 【新手导读】
 * - PWM（脉宽调制）通过调节高电平占整个周期的比例（占空比）来控制输出。
 * - 本 demo 使用 CTIMER（标准定时器）生成 PWM，是 NXP MCU 产生 PWM 最常见的方式之一。
 * - 涉及的 NXP SDK 函数：
 *   ✅ CTIMER_GetDefaultConfig() — 获取 CTIMER 默认配置
 *   ✅ CTIMER_Init()             — 初始化 CTIMER
 *   ✅ CTIMER_SetupPwm()         — 配置 PWM 通道（频率、占空比）
 *   ✅ CTIMER_StartTimer()       — 启动定时器，PWM 信号开始输出
 *
 * 【CTIMER PWM 工作原理】
 *
 * CTIMER 内部有多个"匹配寄存器"（Match Register），当计数器 TC 值等于匹配值时触发动作：
 *
 *   ┌─── PWM 周期匹配通道（如 Match 3）：用于定义 PWM 周期
 *   │   当 TC == 周期值时：TC 复位为 0（重新开始一个周期），输出变为高电平
 *   │
 *   ├─── PWM 占空比匹配通道（如 Match 0）：用于定义高电平持续时间
 *   │   当 TC == 占空比值时：输出变为低电平
 *   │
 *   └─── 时序示意（50% 占空比）：
 *       高 ─────┐         ┌─────────┐
 *                │         │         │
 *       低       └─────────┘         └──
 *                ├──周期──┤
 *                TC: 0 → 占空比值(翻转) → 周期值(复位+翻转) → 0 ...
 *
 * 【CTIMER_SetupPwm() 函数详解】
 *
 *   status_t CTIMER_SetupPwm(
 *       CTIMER_Type *base,              // CTIMER 实例（CTIMER0/1/...）
 *       const ctimer_match_t pwmPeriodChannel,  // 周期匹配通道（如 kCTIMER_Match_3）
 *       ctimer_match_t matchChannel,     // 占空比匹配通道（如 kCTIMER_Match_0）
 *       uint8_t dutyCyclePercent,        // 占空比百分比（0~100）
 *       uint32_t pwmFreq_Hz,             // 目标 PWM 频率（Hz）
 *       uint32_t srcClock_Hz,            // 输入时钟频率（Hz）
 *       bool enableInt                   // 是否使能中断
 *   );
 *
 *   函数内部自动计算：
 *     周期匹配值 = srcClock_Hz / pwmFreq_Hz
 *     占空比匹配值 = 周期匹配值 * dutyCyclePercent / 100
 *
 *   如果需要更高精度，可使用 CTIMER_SetupPwmPeriod() 直接指定计数值。
 *
 * 【CTIMER PWM 相关 API】
 *   CTIMER_SetupPwm(...)              — 按频率/占空比配置 PWM
 *   CTIMER_SetupPwmPeriod(...)        — 按计数值配置 PWM（更高精度）
 *   CTIMER_UpdatePwmDutycycle(...)    — 运行时动态更新占空比
 *   CTIMER_UpdatePwmPulsePeriod(...)  — 运行时动态更新脉宽计数值
 *
 * 【硬件连接】
 *   CTIMER0_MAT0 → PIO0_10
 *   输出 2Hz、50% 占空比的方波（可用示波器或逻辑分析仪观察）
 *
 * 【可配置项】
 *   - PWM_DEMO_FREQ_HZ：PWM 频率（改大可达数十 kHz，用于电机驱动、LED 调光等）
 *   - PWM_DEMO_DUTY_PERCENT：占空比（0~100）
 *   - PWM_DEMO_PERIOD_MATCH：周期匹配通道（需与占空比通道不同）
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（CTIMER 实例、时钟频率等宏定义） */
#include "fsl_ctimer.h"       /* NXP CTIMER 驱动库 */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */

/* PWM 参数配置 */
#define PWM_DEMO_FREQ_HZ       (2U)                    /* PWM 频率：2Hz（方便用肉眼观察闪烁） */
#define PWM_DEMO_DUTY_PERCENT  (50U)                   /* 占空比：50%（高电平占周期的一半） */
#define PWM_DEMO_PERIOD_MATCH  kCTIMER_Match_3         /* 使用 Match 3 通道控制 PWM 周期 */

/**
 * @brief PWM 演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   1. 配置引脚复用，将 PIO0_10 切换为 CTIMER0 Match 0 输出
 *   2. 初始化 CTIMER0 并设置 PWM 参数
 *   3. 启动定时器，PWM 信号持续输出
 *   4. 主循环定期打印状态信息
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void pwm_demo_task(void *pvParameters)
{
    (void)pvParameters;

    ctimer_config_t config; /* CTIMER 配置结构体 */

    /* ---- 第1步：引脚复用 ---- */
    /*
     * APP_InitCtimer0Match0Pin()
     * 功能：将 PIO0_10 配置为 CTIMER0 Match 0 输出模式
     * 使引脚电平由 CTIMER 的匹配逻辑控制，而非普通 GPIO
     */
    APP_InitCtimer0Match0Pin();

    /* ---- 第2步：初始化 CTIMER ---- */
    /* 获取默认配置：定时器模式、无预分频 */
    CTIMER_GetDefaultConfig(&config);
    /* 初始化 CTIMER（使能时钟 + 写入配置） */
    CTIMER_Init(APP_CTIMER, &config);

    /* ---- 第3步：配置 PWM ---- */
    /*
     * 【NXP SDK】CTIMER_SetupPwm(base, periodCh, matchCh, duty%, freqHz, srcClkHz, enInt)
     *
     * 参数说明：
     *   base             = APP_CTIMER              → CTIMER0 实例
     *   pwmPeriodChannel = PWM_DEMO_PERIOD_MATCH   → kCTIMER_Match_3（周期通道）
     *   matchChannel     = APP_CTIMER_MAT_OUT      → Match 0（占空比通道，同时是输出引脚）
     *   dutyCyclePercent = PWM_DEMO_DUTY_PERCENT   → 50% 占空比
     *   pwmFreq_Hz       = PWM_DEMO_FREQ_HZ        → 2Hz
     *   srcClock_Hz      = APP_CTIMER_CLK_FREQ     → CTIMER0 输入时钟频率
     *   enableInt        = false                    → 不使用中断
     *
     * 返回值：kStatus_Success（成功）或 kStatus_Fail（失败，如通道冲突）
     */
    status_t status = CTIMER_SetupPwm(APP_CTIMER, PWM_DEMO_PERIOD_MATCH, APP_CTIMER_MAT_OUT, PWM_DEMO_DUTY_PERCENT,
                                      PWM_DEMO_FREQ_HZ, APP_CTIMER_CLK_FREQ, false);

    /* ---- 第4步：启动定时器 ---- */
    if (status == kStatus_Success)
    {
        /* 只有 PWM 配置成功才启动定时器 */
        CTIMER_StartTimer(APP_CTIMER);
    }

    PRINTF("PWM demo status=%d. CTIMER0_MAT0 on PIO0_10, %u Hz, %u%% duty.\r\n", status,
           (unsigned int)PWM_DEMO_FREQ_HZ, (unsigned int)PWM_DEMO_DUTY_PERCENT);

    /* ---- 主循环 ---- */
    for (;;)
    {
        PRINTF("PWM is running on CTIMER0_MAT0.\r\n");
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}
