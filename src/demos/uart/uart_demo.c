/*
 * @file uart_demo.c
 * @brief UART 串口收发演示 —— 使用 MCXN947 的 LPUART（Low Power UART）外设
 *        进行阻塞式发送和非阻塞式接收，实现串口回显功能。
 *
 * 【新手导读】
 * - UART（Universal Asynchronous Receiver/Transmitter）是最常见的串口通信协议。
 * - MCXN947 使用 LPUART（Low Power UART），支持低功耗模式下保持通信。
 * - 本 demo 使用调试串口（已由 FreeRTOS 初始化的 LPUART），额外演示底层 API 的直接调用。
 * - 涉及的 NXP SDK 函数：
 *   ✅ LPUART_WriteBlocking()     — 阻塞式发送数据（等待发送完成才返回）
 *   ✅ LPUART_GetStatusFlags()    — 获取 UART 状态标志位
 *   ✅ LPUART_ReadByte()          — 从接收寄存器读取一个字节
 *
 * 【LPUART 驱动库（fsl_lpuart.h）完整 API 速查】
 *
 * 初始化：
 *   LPUART_GetDefaultConfig(&config)     — 获取默认配置
 *     默认值：115200 bps、8 数据位、无校验、1 停止位
 *   LPUART_Init(base, &config, srcClkHz) — 初始化 LPUART
 *   LPUART_Deinit(base)                  — 反初始化
 *   LPUART_EnableTx(base, enable)        — 使能/禁用发送器
 *   LPUART_EnableRx(base, enable)        — 使能/禁用接收器
 *
 * 阻塞式传输（轮询模式，适用于简单场景）：
 *   LPUART_WriteBlocking(base, buf, len) — 阻塞发送 len 字节
 *   LPUART_ReadBlocking(base, buf, len)  — 阻塞接收 len 字节
 *   LPUART_WriteByte(base, byte)         — 发送单个字节
 *   LPUART_ReadByte(base)                — 读取单个字节
 *
 * 状态查询：
 *   LPUART_GetStatusFlags(base)          — 获取状态标志
 *     常用标志：
 *       kLPUART_TxDataRegEmptyFlag     — 发送数据寄存器空（可以写入新数据）
 *       kLPUART_RxDataRegFullFlag      — 接收数据寄存器满（有新数据可读）
 *       kLPUART_TransmissionCompleteFlag — 发送完成（所有数据已发出）
 *       kLPUART_IdleLineFlag           — 空闲线检测（可用于判断传输结束）
 *   LPUART_ClearStatusFlags(base, mask)  — 清除状态标志
 *
 * 非阻塞传输（中断模式）：
 *   LPUART_TransferCreateHandle(base, &handle, callback, userData)
 *   LPUART_TransferSendNonBlocking(base, &handle, &transfer)
 *   LPUART_TransferReceiveNonBlocking(base, &handle, &transfer)
 *   LPUART_TransferGetSendCount(base, &handle, &count)
 *   LPUART_TransferGetReceiveCount(base, &handle, &count)
 *   LPUART_TransferAbortSend(base, &handle)
 *   LPUART_TransferAbortReceive(base, &handle)
 *
 * 【lpuart_config_t 结构体主要字段】
 *   uint32_t baudRate_Bps;           — 波特率（如 115200、9600）
 *   lpuart_parity_mode_t parityMode; — 校验模式
 *     kLPUART_ParityDisabled — 无校验（最常用）
 *     kLPUART_ParityEven     — 偶校验
 *     kLPUART_ParityOdd      — 奇校验
 *   lpuart_data_bits_t dataBitsCount; — 数据位数
 *     kLPUART_EightDataBits — 8 位数据（最常用）
 *     kLPUART_SevenDataBits — 7 位数据
 *   lpuart_stop_bit_count_t stopBitCount; — 停止位数
 *     kLPUART_OneStopBit  — 1 停止位（最常用）
 *     kLPUART_TwoStopBit  — 2 停止位
 *   bool enableTx; / bool enableRx;  — 使能发送/接收
 *   ...（还有空闲检测、FIFO 水位线等高级配置）
 */

#include <string.h>

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "board.h"            /* 板级定义（调试串口已在 Board_Init 中初始化） */
#include "app.h"              /* 板级应用配置（UART 实例宏定义） */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_lpuart.h"       /* NXP LPUART 驱动库 */

/**
 * @brief UART 串口收发演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   - 每秒通过 LPUART 阻塞式发送一条消息
 *   - 检查接收缓冲区是否有数据，如有则读取并以十六进制格式回显
 *   - 同时使用 PRINTF（调试串口宏）打印状态
 *
 * 【通信参数】
 *   调试串口参数（已由 Board_Init 初始化）：
 *   - 波特率：115200 bps
 *   - 数据位：8 位
 *   - 校验：无（None）
 *   - 停止位：1 位
 *   即 "115200 8N1" 配置
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void uart_demo_task(void *pvParameters)
{
    (void)pvParameters;

    PRINTF("UART demo uses the already initialized debug UART at 115200 8N1.\r\n");
    PRINTF("Type characters in the serial terminal; received bytes are echoed as hex.\r\n");

    for (;;)
    {
        const char message[] = "UART TX via LPUART_WriteBlocking\r\n";

        /*
         * 【NXP SDK】LPUART_WriteBlocking(base, buf, len)
         *
         * 功能：阻塞式发送数据
         *   - 逐字节写入发送数据寄存器，等待发送完成
         *   - 函数在所有数据发送完毕后才返回
         *   - 适用于：发送量小、不需要并发的简单场景
         *   - 不适用于：高吞吐或需要实时响应的场景（会阻塞当前任务）
         *
         * 参数1：APP_UART_BASE — LPUART 实例基址（如 LPUART0 或 LPUART4）
         * 参数2：(const uint8_t *)message — 待发送数据缓冲区
         * 参数3：strlen(message) — 数据长度（字节数）
         *
         * 其他发送方式：
         *   LPUART_WriteByte(base, byte) — 发送单个字节
         *   LPUART_TransferSendNonBlocking(base, &handle, &xfer) — 非阻塞中断发送
         */
        (void)LPUART_WriteBlocking(APP_UART_BASE, (const uint8_t *)message, strlen(message));

        /*
         * 检查接收缓冲区是否有数据
         *
         * 【NXP SDK】LPUART_GetStatusFlags(base)
         *
         * 功能：获取 LPUART 所有状态标志
         * 返回值：状态标志位掩码（可用枚举值检查各标志）
         *
         * kLPUART_RxDataRegFullFlag：
         *   接收数据寄存器满标志 — 为 1 表示有新数据可读
         *   底层：检查 DATA 寄存器的 RXEMPT 位
         *
         * 其他常用标志：
         *   kLPUART_TxDataRegEmptyFlag       — 发送寄存器空（可写）
         *   kLPUART_TransmissionCompleteFlag — 发送完成
         *   kLPUART_IdleLineFlag             — 总线空闲
         *   kLPUART_RxOverrunFlag            — 接收溢出（数据丢失）
         *   kLPUART_NoiseErrorFlag           — 噪声错误
         *   kLPUART_FramingErrorFlag         — 帧错误
         *   kLPUART_ParityErrorFlag          — 校验错误
         */
        while ((LPUART_GetStatusFlags(APP_UART_BASE) & kLPUART_RxDataRegFullFlag) != 0U)
        {
            /*
             * 【NXP SDK】LPUART_ReadByte(base)
             *
             * 功能：从 LPUART 接收数据寄存器读取一个字节
             * 返回值：接收到的字节（uint8_t）
             * 注意：调用前应确保 kLPUART_RxDataRegFullFlag 已置位
             *
             * 底层：直接读取 DATA 寄存器
             * 读取后硬件自动清除 RxDataRegFullFlag
             */
            uint8_t ch = LPUART_ReadByte(APP_UART_BASE);

            /* 以十六进制和可打印字符形式打印接收到的字节 */
            PRINTF("UART RX: 0x%02x '%c'\r\n", ch, (ch >= 32U && ch <= 126U) ? ch : '.');
        }

        /* FreeRTOS 延时 1 秒 */
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
