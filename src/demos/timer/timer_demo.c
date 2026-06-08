/*
 * @file timer_demo.c
 * @brief CTIMER 定时器演示 —— 使用 MCXN947 的 CTIMER0 作为自由运行计时器，
 *        读取计数值并换算为近似毫秒数，通过串口打印。
 *
 * 【新手导读】
 * - CTIMER（Standard Timer）是 NXP LPC/MCX 系列的通用定时器外设。
 * - 本 demo 使用 CTIMER 的基本计数功能（不涉及 PWM 或中断）。
 * - 涉及的 NXP SDK 函数：
 *   ✅ CTIMER_GetDefaultConfig() — 获取 CTIMER 默认配置
 *   ✅ CTIMER_Init()             — 初始化 CTIMER 外设
 *   ✅ CTIMER_Reset()            — 复位定时器计数器
 *   ✅ CTIMER_StartTimer()       — 启动定时器开始计数
 *   ✅ CTIMER_GetTimerCountValue() — 读取当前计数值
 *
 * 【CTIMER 驱动库（fsl_ctimer.h）完整 API 速查】
 *
 * 初始化/反初始化：
 *   CTIMER_GetDefaultConfig(&config)     — 获取默认配置（默认：定时器模式、无预分频）
 *   CTIMER_Init(base, &config)           — 初始化 CTIMER（使能时钟+写入配置）
 *   CTIMER_Deinit(base)                  — 反初始化（关闭时钟）
 *
 * 计数控制：
 *   CTIMER_StartTimer(base)              — 启动定时器（置位 TCR.CEN）
 *   CTIMER_StopTimer(base)               — 停止定时器（清零 TCR.CEN）
 *   CTIMER_Reset(base)                   — 复位计数器（TC 和 PC 清零）
 *   CTIMER_SetPrescale(base, prescale)   — 设置预分频值
 *   CTIMER_GetTimerCountValue(base)      — 读取 TC 寄存器（当前计数值）
 *
 * PWM 功能：
 *   CTIMER_SetupPwm(base, periodCh, matchCh, duty%, freqHz, srcClkHz, enInt)
 *     — 配置 PWM 信号（按频率和占空比百分比）
 *   CTIMER_SetupPwmPeriod(base, periodCh, matchCh, period, pulse, enInt)
 *     — 配置 PWM 信号（直接指定周期和脉宽计数值，更高精度）
 *   CTIMER_UpdatePwmDutycycle(base, periodCh, matchCh, duty%)
 *     — 动态更新 PWM 占空比
 *   CTIMER_UpdatePwmPulsePeriod(base, matchCh, pulsePeriod)
 *     — 动态更新 PWM 脉宽计数值
 *
 * 匹配功能：
 *   CTIMER_SetupMatch(base, matchCh, &matchConfig)  — 配置匹配通道
 *   CTIMER_GetOutputMatchStatus(base, matchCh)       — 获取匹配输出状态
 *
 * 捕获功能：
 *   CTIMER_SetupCapture(base, captureCh, edge, enableInt) — 配置捕获通道
 *   CTIMER_GetCaptureValue(base, captureCh)                — 获取捕获值
 *
 * 中断管理：
 *   CTIMER_EnableInterrupts(base, mask)   — 使能中断（匹配/捕获）
 *   CTIMER_DisableInterrupts(base, mask)  — 禁用中断
 *   CTIMER_GetStatusFlags(base)           — 获取中断标志
 *   CTIMER_ClearStatusFlags(base, mask)   — 清除中断标志
 *   CTIMER_RegisterCallBack(base, cb, type) — 注册回调函数
 *
 * 【ctimer_config_t 结构体】
 *   typedef struct {
 *       ctimer_timer_mode_t mode;       // 定时器模式
 *         可选值：
 *           kCTIMER_TimerMode         — 每个 APB 时钟上升沿计数（最常用）
 *           kCTIMER_IncreaseOnRiseEdge — 外部信号上升沿计数
 *           kCTIMER_IncreaseOnFallEdge — 外部信号下降沿计数
 *           kCTIMER_IncreaseOnBothEdge — 外部信号双边沿计数
 *       ctimer_capture_channel_t input;  // 外部输入通道（仅外部计数模式使用）
 *       uint32_t prescale;               // 预分频值（0 = 不分频，1 = 2分频，...）
 *   } ctimer_config_t;
 *
 * 【ctimer_match_t 匹配通道】
 *   kCTIMER_Match_0 ~ kCTIMER_Match_3：CTIMER 有 4 个匹配寄存器
 *   每个匹配通道可以独立产生中断、复位计数器、停止计数器、控制输出
 *
 * 【硬件连接】
 *   本 demo 使用 CTIMER0（APP_CTIMER），输入时钟频率由 APP_CTIMER_CLK_FREQ 定义
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（CTIMER 实例、时钟频率等宏定义） */
#include "fsl_ctimer.h"       /* NXP CTIMER 驱动库 */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */

/**
 * @brief CTIMER 定时器演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   - 初始化 CTIMER0 为自由运行定时器模式
 *   - 启动定时器后，主循环每秒读取一次当前计数值
 *   - 将计数值换算为近似毫秒数并打印
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void timer_demo_task(void *pvParameters)
{
    (void)pvParameters;

    /* ---- 初始化 CTIMER ---- */
    ctimer_config_t config; /* CTIMER 配置结构体 */

    /*
     * 【NXP SDK】CTIMER_GetDefaultConfig(&config)
     *
     * 功能：获取 CTIMER 的默认配置参数
     * 默认值：
     *   config.mode     = kCTIMER_TimerMode  （每个 APB 时钟上升沿计数）
     *   config.input    = kCTIMER_Capture_0  （外部输入通道 0）
     *   config.prescale = 0                   （无预分频）
     *
     * 你可以在此之后修改 config 来改变配置，例如：
     *   config.prescale = 9;  // 10 分频（计数值 = prescale + 1）
     */
    CTIMER_GetDefaultConfig(&config);

    /*
     * 【NXP SDK】CTIMER_Init(base, &config)
     *
     * 功能：初始化 CTIMER 外设
     *   - 使能 CTIMER 时钟
     *   - 写入配置参数（模式、预分频等）
     *   - 初始化后定时器处于停止状态
     *
     * 参数1：APP_CTIMER — CTIMER 实例指针（如 CTIMER0），定义在 app.h
     * 参数2：&config    — 指向配置结构体的指针
     */
    CTIMER_Init(APP_CTIMER, &config);

    /*
     * 【NXP SDK】CTIMER_Reset(base)
     *
     * 功能：复位定时器计数器（TC）和预分频计数器（PC）
     *   - 写 TCR.CRST 位，在下一个 APB 时钟上升沿复位
     *   - 复位后自动清除 CRST 位
     *   - 建议在 StartTimer 之前调用，确保从 0 开始计数
     */
    CTIMER_Reset(APP_CTIMER);

    /*
     * 【NXP SDK】CTIMER_StartTimer(base)
     *
     * 功能：启动定时器开始计数
     *   - 置位 TCR.CEN（Counter Enable）位
     *   - 定时器开始从 0 递增计数
     *   - 计到 0xFFFFFFFF 后溢出回到 0（自由运行模式）
     *   - 32 位计数器，在 APP_CTIMER_CLK_FREQ (如 150MHz) 下约 28.6 秒溢出
     */
    CTIMER_StartTimer(APP_CTIMER);

    PRINTF("CTIMER demo started. CTIMER0 clock=%u Hz\r\n", (unsigned int)APP_CTIMER_CLK_FREQ);

    /* ---- 主循环：每秒读取并打印计数值 ---- */
    for (;;)
    {
        /*
         * 【NXP SDK】CTIMER_GetTimerCountValue(base)
         *
         * 功能：读取当前定时器计数值（TC 寄存器）
         * 返回值：32 位无符号整数（0 ~ 0xFFFFFFFF）
         * 底层实现：直接读取 base->TC 寄存器
         *
         * 注意：本函数不停止定时器，读取的是读取瞬间的计数值
         */
        uint32_t count = CTIMER_GetTimerCountValue(APP_CTIMER);

        /*
         * 将计数值换算为近似毫秒数
         * 公式：ms = count / (clock_freq / 1000)
         *
         * 例如：clock_freq = 150,000,000 Hz → clock_freq/1000 = 150,000
         *   count = 150,000 → ms = 1
         *   count = 150,000,000 → ms = 1000（1 秒）
         */
        uint32_t ms    = count / (APP_CTIMER_CLK_FREQ / 1000U);

        PRINTF("CTIMER0 count=%u, approx=%u ms\r\n", (unsigned int)count, (unsigned int)ms);

        /* FreeRTOS 延时 1 秒 */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
