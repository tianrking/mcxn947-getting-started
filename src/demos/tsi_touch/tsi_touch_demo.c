/*
 * @file tsi_touch_demo.c
 * @brief TSI 触摸传感器演示 —— 使用 MCXN947 的 TSI（Touch Sensing Interface）外设
 *        检测板载触摸焊盘的触摸事件，通过串口打印触摸状态。
 *
 * 【新手导读】
 * - TSI（Touch Sensing Interface）是 NXP MCU 内置的电容式触摸感应外设。
 * - 工作原理：测量触摸电极的自电容，当手指靠近时电容增大，计数器值变化。
 * - 本 demo 使用自电容模式（Self-Capacitance），最简单的触摸检测方式。
 * - 涉及的 NXP SDK 函数：
 *   ✅ TSI_GetSelfCapModeDefaultConfig()   — 获取自电容模式默认配置
 *   ✅ TSI_InitSelfCapMode()               — 初始化自电容模式
 *   ✅ TSI_EnableNoiseCancellation()        — 使能/禁用噪声消除
 *   ✅ TSI_EnableHardwareTriggerScan()      — 使能/禁用硬件触发扫描
 *   ✅ TSI_EnableModule()                   — 使能/禁用 TSI 模块
 *   ✅ TSI_SelfCapCalibrate()              — 自电容模式校准
 *   ✅ TSI_ClearStatusFlags()              — 清除状态标志
 *   ✅ TSI_SetSelfCapMeasuredChannel()      — 选择要测量的通道
 *   ✅ TSI_StartSoftwareTrigger()          — 软件触发一次扫描
 *   ✅ TSI_GetStatusFlags()                — 获取状态标志
 *   ✅ TSI_GetCounter()                     — 获取扫描计数器值
 *
 * 【TSI 工作原理（自电容模式）】
 *
 *   电极（触摸焊盘）本身有一定的寄生电容 C。
 *   TSI 外设通过向电极充放电来测量这个电容值。
 *   当手指靠近/接触电极时，人体电容并联到电极上，总电容增大 → 计数器值变化。
 *
 *   无触摸：  baseline 计数值（校准时测量的基准值）
 *   有触摸：  计数值偏离 baseline（增大或减小，取决于硬件配置）
 *   判定触摸：当 |count - baseline| >= delta_threshold 时判定为触摸
 *
 * 【TSI 驱动库（fsl_tsi_v6.h）API 速查】
 *
 * 初始化/配置：
 *   TSI_GetSelfCapModeDefaultConfig(&config)  — 获取自电容默认配置
 *   TSI_InitSelfCapMode(base, &config)        — 初始化自电容模式
 *   TSI_GetMutualCapModeDefaultConfig(&config) — 获取互电容默认配置
 *   TSI_InitMutualCapMode(base, &config)       — 初始化互电容模式
 *
 * 模块控制：
 *   TSI_EnableModule(base, enable)               — 使能/禁用 TSI 模块
 *   TSI_EnableNoiseCancellation(base, enable)    — 使能/禁用噪声消除
 *   TSI_EnableHardwareTriggerScan(base, enable)  — 使能/禁用硬件触发（禁用=软件触发模式）
 *
 * 通道选择与扫描：
 *   TSI_SetSelfCapMeasuredChannel(base, channel) — 选择测量通道
 *   TSI_StartSoftwareTrigger(base)               — 软件触发一次扫描
 *
 * 校准：
 *   TSI_SelfCapCalibrate(base, &calibData)  — 自电容校准（获取基准值）
 *   TSI_MutualCapCalibrate(base, &calibData) — 互电容校准
 *
 * 状态与数据：
 *   TSI_GetStatusFlags(base)              — 获取状态标志
 *     kTSI_EndOfScanFlag  — 扫描完成标志
 *     kTSI_OutOfRangeFlag — 超出范围标志
 *   TSI_ClearStatusFlags(base, flags)     — 清除状态标志
 *   TSI_GetCounter(base)                  — 获取当前扫描计数器值
 *
 * 中断：
 *   TSI_EnableInterrupts(base, mask)      — 使能中断
 *   TSI_DisableInterrupts(base, mask)     — 禁用中断
 *
 * 【tsi_selfCap_config_t 结构体主要字段】
 *   包含自电容模式的各种可配置参数：
 *   - DVOLT（比较器电压配置）
 *   - XDN（灵敏度调整）：1/16 ~ 8/1
 *   - CTRIM（电容微调）：2.5pF ~ 20pF
 *   - 充放电电流调整
 *   - 电极驱动强度等
 *   通常使用默认配置即可，微调参数可优化灵敏度和抗噪性能
 *
 * 【tsi_calibration_data_t 结构体】
 *   typedef struct {
 *       uint16_t calibratedData[TSI_CHANNEL_COUNT]; // 每个通道的校准基准值
 *   } tsi_calibration_data_t;
 *   校准时 TSI 自动测量每个通道的基准计数值，后续扫描与基准比较来检测触摸
 *
 * 【硬件连接】
 *   触摸焊盘 → PIO1_3 / TSI0_CH3（板载触摸焊盘）
 *   触摸判定：计数值偏离基准超过 APP_TSI_TOUCH_DELTA 时判定为触摸
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（TSI 实例、通道、阈值等宏定义） */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_tsi_v6.h"       /* NXP TSI v6 驱动库 */

/* 触摸检测消抖次数 —— 连续检测到触摸/释放达到此次数才确认状态变化 */
#define TSI_TOUCH_DEBOUNCE_COUNT 2U

/**
 * @brief 执行一次 TSI 扫描并获取计数值
 *
 * 流程：
 *   1. 清除之前的状态标志
 *   2. 选择要测量的通道
 *   3. 软件触发扫描
 *   4. 等待扫描完成（或超时）
 *   5. 读取计数器值
 *
 * @param count 输出参数，存储扫描得到的计数值
 * @return true 扫描成功，false 超时
 */
static bool tsi_touch_scan(uint16_t *count)
{
    uint32_t timeout = APP_TSI_TOUCH_SCAN_TIMEOUT;

    /*
     * 【NXP SDK】TSI_ClearStatusFlags(base, flags)
     *
     * 功能：清除 TSI 状态标志
     * 参数 flags 可以是以下值的组合（OR）：
     *   kTSI_EndOfScanFlag  — 扫描完成标志（每次扫描完成后置位）
     *   kTSI_OutOfRangeFlag — 计数值超出范围标志
     * 必须在触发新扫描之前清除旧标志
     */
    TSI_ClearStatusFlags(APP_TSI_TOUCH_BASE, kTSI_EndOfScanFlag | kTSI_OutOfRangeFlag);

    /*
     * 【NXP SDK】TSI_SetSelfCapMeasuredChannel(base, channel)
     *
     * 功能：选择自电容模式下要测量的通道
     * 参数 channel：通道编号（0 ~ 最大通道数-1）
     *   本 demo 使用 APP_TSI_TOUCH_CHANNEL（通道 3）
     *   对应引脚 PIO1_3 / TSI0_CH3
     */
    TSI_SetSelfCapMeasuredChannel(APP_TSI_TOUCH_BASE, APP_TSI_TOUCH_CHANNEL);

    /*
     * 【NXP SDK】TSI_StartSoftwareTrigger(base)
     *
     * 功能：软件触发一次 TSI 扫描
     *   - 启动对所选通道的一次电容测量
     *   - 扫描完成后 kTSI_EndOfScanFlag 会被置位
     *   - 另一种触发方式：硬件触发（通过定时器等外部信号）
     *     需先调用 TSI_EnableHardwareTriggerScan(base, true)
     */
    TSI_StartSoftwareTrigger(APP_TSI_TOUCH_BASE);

    /* 等待扫描完成标志置位（带超时） */
    while ((TSI_GetStatusFlags(APP_TSI_TOUCH_BASE) & kTSI_EndOfScanFlag) == 0U)
    {
        if (timeout == 0U)
        {
            return false; /* 超时 */
        }
        timeout--;
    }

    /*
     * 【NXP SDK】TSI_GetCounter(base)
     *
     * 功能：获取最近一次扫描的计数器值
     * 返回值：16 位无符号整数
     *   计数值与电极电容成正比：
     *   - 电容越大 → 充放电周期越长 → 计数值越大
     *   - 手指触摸 → 电容增大 → 计数值偏离基准
     */
    *count = TSI_GetCounter(APP_TSI_TOUCH_BASE);
    return true;
}

/**
 * @brief TSI 触摸传感器演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   1. 初始化 TSI 为自电容模式
 *   2. 校准获取基准值（baseline）
 *   3. 计算触摸判定阈值窗口（baseline ± delta）
 *   4. 主循环中持续扫描，检测触摸事件（带消抖）
 *   5. 通过串口打印触摸状态和原始计数值
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void tsi_touch_demo_task(void *pvParameters)
{
    (void)pvParameters;

    tsi_selfCap_config_t config;        /* TSI 自电容模式配置 */
    tsi_calibration_data_t calibration; /* 校准数据（存储每个通道的基准值） */

    /* ---- 第1步：初始化 TSI ---- */

    /*
     * 【NXP SDK】TSI_GetSelfCapModeDefaultConfig(&config)
     *
     * 功能：获取自电容模式的默认配置参数
     * 默认配置已针对大多数触摸应用优化，通常无需手动修改
     * 如需微调，可调整以下参数：
     *   config.dvolt   — 比较器电压选项（影响灵敏度和功耗）
     *   config.xdn     — 灵敏度调整（1/16 ~ 8/1，值越大灵敏度越高）
     *   config.ctrim   — 电容微调（2.5pF ~ 20pF）
     *   config.inputCurrentMode — 输入电流模式
     *   config.chargeCurrentMode — 充放电电流模式
     */
    TSI_GetSelfCapModeDefaultConfig(&config);

    /*
     * 【NXP SDK】TSI_InitSelfCapMode(base, &config)
     *
     * 功能：用配置参数初始化 TSI 为自电容模式
     *   - 配置充放电参数、比较器电压、灵敏度等
     *   - 初始化后 TSI 模块处于禁用状态，需手动使能
     */
    TSI_InitSelfCapMode(APP_TSI_TOUCH_BASE, &config);

    /*
     * 【NXP SDK】TSI_EnableNoiseCancellation(base, enable)
     *
     * 功能：使能或禁用 TSI 噪声消除功能
     *   false = 禁用（本 demo 简化处理，实际应用中建议使能以提高抗噪性）
     *   true  = 使能（启用内部噪声消除算法）
     */
    TSI_EnableNoiseCancellation(APP_TSI_TOUCH_BASE, false);

    /*
     * 【NXP SDK】TSI_EnableHardwareTriggerScan(base, enable)
     *
     * 功能：选择触发方式
     *   false = 软件触发模式（通过 TSI_StartSoftwareTrigger 手动触发扫描）
     *   true  = 硬件触发模式（通过外部信号自动触发，如定时器输出）
     * 本 demo 使用软件触发，更简单直观
     */
    TSI_EnableHardwareTriggerScan(APP_TSI_TOUCH_BASE, false);

    /*
     * 【NXP SDK】TSI_EnableModule(base, enable)
     *
     * 功能：使能或禁用 TSI 模块
     *   true  = 使能（TSI 开始工作）
     *   false = 禁用（TSI 停止工作，省电）
     * 必须在初始化完成后调用
     */
    TSI_EnableModule(APP_TSI_TOUCH_BASE, true);

    /* ---- 第2步：校准 ---- */
    /*
     * 【NXP SDK】TSI_SelfCapCalibrate(base, &calibData)
     *
     * 功能：自电容模式校准
     *   - 对所有启用的通道执行多次扫描
     *   - 计算每个通道的平均计数值作为基准（baseline）
     *   - 校准结果存储在 calibration.calibratedData[] 数组中
     *   - 必须在无触摸的状态下执行校准！
     */
    TSI_SelfCapCalibrate(APP_TSI_TOUCH_BASE, &calibration);

    /* ---- 第3步：计算触摸判定阈值 ---- */
    /*
     * 基准值（baseline）：校准时测量的无触摸状态计数值
     * 阈值窗口：[baseline - delta, baseline + delta]
     * 当计数值超出此窗口时，判定为触摸
     *
     * APP_TSI_TOUCH_DELTA 定义在 app.h 中，表示触摸判定的变化量阈值
     */
    uint16_t baseline = calibration.calibratedData[APP_TSI_TOUCH_CHANNEL];
    uint16_t low_threshold = (baseline > APP_TSI_TOUCH_DELTA) ? (uint16_t)(baseline - APP_TSI_TOUCH_DELTA) : 0U;
    uint16_t high_threshold = (uint16_t)(baseline + APP_TSI_TOUCH_DELTA);
    bool last_touched = false;
    uint8_t active_samples = 0U;    /* 连续触摸采样计数 */
    uint8_t inactive_samples = 0U;  /* 连续无触摸采样计数 */

    /* 打印校准结果和阈值 */
    PRINTF("TSI touch demo: PIO1_3 / TSI0_CH3 / board touch pad.\r\n");
    PRINTF("Baseline=%u, low=%u, high=%u. Touch is detected when count moves outside this window.\r\n",
           (unsigned int)baseline, (unsigned int)low_threshold, (unsigned int)high_threshold);

    /* ---- 主循环：扫描 + 触摸检测 ---- */
    for (;;)
    {
        uint16_t count = 0U;

        if (tsi_touch_scan(&count))
        {
            /* 计算当前计数值与基准的偏差 */
            char delta_sign = (count >= baseline) ? '+' : '-';
            uint16_t delta_abs = (count >= baseline) ? (uint16_t)(count - baseline) : (uint16_t)(baseline - count);

            /* 原始触摸判定：偏差是否超过阈值 */
            bool raw_touched = (delta_abs >= APP_TSI_TOUCH_DELTA);
            bool touched = last_touched;

            /*
             * 消抖逻辑（与按键消抖类似）：
             *   - 连续 TSI_TOUCH_DEBOUNCE_COUNT 次检测到触摸 → 确认触摸
             *   - 连续 TSI_TOUCH_DEBOUNCE_COUNT 次未检测到触摸 → 确认释放
             *   - 避免噪声导致的误触发
             */
            if (raw_touched)
            {
                active_samples++;
                inactive_samples = 0U;
                if (active_samples >= TSI_TOUCH_DEBOUNCE_COUNT)
                {
                    touched = true;
                }
            }
            else
            {
                inactive_samples++;
                active_samples = 0U;
                if (inactive_samples >= TSI_TOUCH_DEBOUNCE_COUNT)
                {
                    touched = false;
                }
            }

            /* 触摸状态变化时打印通知 */
            if (touched != last_touched)
            {
                PRINTF("TSI touch %s, count=%u, delta=%c%u\r\n", touched ? "ON" : "OFF", (unsigned int)count,
                       delta_sign, (unsigned int)delta_abs);
                last_touched = touched;
            }

            /* 每次扫描都打印详细数据（方便调试观察计数值变化） */
            PRINTF("TSI count=%u, delta=%c%u, touched=%u\r\n", (unsigned int)count, delta_sign,
                   (unsigned int)delta_abs, (unsigned int)touched);
        }
        else
        {
            PRINTF("TSI scan timeout.\r\n");
        }

        /* 扫描间隔 250ms（可根据需要调整，更快 = 响应更灵敏，但更耗电） */
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}
