/*
 * @file idle_demo.c
 * @brief 空闲演示任务 —— 当用户未选择其他 demo 时运行的默认任务
 *
 * 【新手导读】
 * - 这是一个最简单的 FreeRTOS 任务示例，仅包含串口打印和延时。
 * - 如果你在 app_demo_config.h 中没有启用任何具体 demo，就会运行这个任务。
 * - 本文件没有使用任何 NXP 特有外设驱动，只用了 PRINTF 串口输出宏。
 *
 * 【FreeRTOS 关键概念】
 * - 任务函数原型：void task_name(void *pvParameters)
 * - 任务必须是无限循环（for(;;)），或在结束前调用 vTaskDelete(NULL) 删除自身
 * - vTaskDelay(pdMS_TO_TICKS(ms))：将任务挂起指定毫秒数，让出 CPU 给其他任务
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API：vTaskDelay、pdMS_TO_TICKS */

#include "fsl_debug_console.h" /* NXP 调试串口头文件，提供 PRINTF 宏 */

/**
 * @brief 空闲演示的 FreeRTOS 任务入口函数
 *
 * 功能：每隔 1 秒通过串口打印提示信息，告诉用户可以在 app_demo_config.h 中
 * 选择要运行的具体 demo。
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void idle_demo_task(void *pvParameters)
{
    (void)pvParameters; /* 显式忽略未使用的参数，避免编译器警告 */

    for (;;)
    {
        /* PRINTF：NXP 调试串口输出宏，功能等同于标准 printf，输出到 MCU 调试串口 */
        PRINTF("Idle demo. Select a demo in app_demo_config.h.\r\n");

        /*
         * 【FreeRTOS】vTaskDelay(pdMS_TO_TICKS(1000))
         *
         * vTaskDelay()  — FreeRTOS 任务延时函数
         *   功能：将当前任务置于阻塞态（Blocked），让出 CPU 给其他任务执行
         *   参数：延时 tick 数（1 tick = 1/FreeRTOS 时钟频率 秒）
         *
         * pdMS_TO_TICKS(ms) — 宏，将毫秒转换为 FreeRTOS tick 数
         *   例如：configTICK_RATE_HZ=1000 时，pdMS_TO_TICKS(1000) = 1000 ticks = 1 秒
         *
         * 其他 FreeRTOS 延时方式：
         *   - vTaskDelayUntil(&lastWakeTime, ticks)：绝对延时，适用于需要精确周期的任务
         *   - vTaskDelay(ticks)：相对延时，从调用时刻开始计时
         */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
