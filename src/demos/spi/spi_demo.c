/*
 * @file spi_demo.c
 * @brief SPI 总线通信演示 —— 使用 MCXN947 的 LPSPI1（Low Power SPI 1）主机模式
 *        发送 JEDEC ID 查询命令（0x9F），尝试读取 SPI Flash 的制造商 ID。
 *
 * 【新手导读】
 * - SPI（Serial Peripheral Interface）是一种高速同步串行通信协议，
 *   广泛用于连接 Flash 存储器、显示器、ADC/DAC、传感器等外设。
 * - MCXN947 使用 LPSPI（Low Power SPI），支持主/从模式，最高速率可达数十 MHz。
 * - 本 demo 使用 NXP LPSPI FreeRTOS 封装层（fsl_lpspi_freertos.h）。
 * - 涉及的 NXP SDK 函数：
 *   ✅ LPSPI_MasterGetDefaultConfig() — 获取 LPSPI 主机默认配置
 *   ✅ LPSPI_RTOS_Init()              — 初始化 LPSPI（含 FreeRTOS 信号量）
 *   ✅ LPSPI_RTOS_Transfer()          — 执行 SPI 传输（线程安全）
 * - 涉及的 NXP SDK 类型：
 *   ✅ lpspi_master_config_t — LPSPI 主机配置结构体
 *   ✅ lpspi_transfer_t      — SPI 传输描述结构体
 *   ✅ lpspi_rtos_handle_t   — FreeRTOS 封装的 LPSPI 句柄
 *
 * 【SPI 通信基础】
 * - SPI 使用 4 根信号线：
 *     SCK  （Serial Clock）     — 时钟（由主机产生）
 *     MOSI （Master Out Slave In）— 主机发→从机收
 *     MISO （Master In Slave Out）— 从机发→主机收
 *     PCS  （Peripheral Chip Select）— 片选（低电平有效，选中从机）
 * - SPI 是全双工通信：每个时钟周期同时发送和接收一个比特
 * - 本 demo 发送 4 字节命令 {0x9F, 0x00, 0x00, 0x00}，
 *   同时接收 4 字节响应（通常为 Manufacturer ID + Memory Type + Capacity）
 *
 * 【LPSPI 驱动库 API 速查】
 *
 * 基础驱动层（fsl_lpspi.h）：
 *   LPSPI_MasterGetDefaultConfig(&config) — 获取默认主机配置
 *   LPSPI_MasterInit(base, &config, srcClkHz) — 初始化 LPSPI 主机
 *   LPSPI_MasterTransferBlocking(base, &transfer) — 阻塞式传输
 *   LPSPI_MasterTransferNonBlocking(base, &handle, &transfer) — 非阻塞式传输
 *   LPSPI_MasterTransferGetCount(base, &handle, &count) — 获取传输字节数
 *   LPSPI_MasterTransferAbort(base, &handle) — 中止传输
 *
 * FreeRTOS 封装层（fsl_lpspi_freertos.h）：
 *   LPSPI_RTOS_Init(&rtosHandle, base, &config, srcClkHz)
 *     — 初始化 LPSPI + 创建 FreeRTOS 互斥锁/信号量
 *   LPSPI_RTOS_Deinit(&rtosHandle)
 *     — 反初始化
 *   LPSPI_RTOS_Transfer(&rtosHandle, &transfer)
 *     — 线程安全的 SPI 传输
 *
 * 【lpspi_master_config_t 结构体主要字段】
 *   uint32_t baudRate;               — 时钟频率（Hz），如 500kHz、10MHz
 *   uint32_t bitsPerFrame;           — 每帧数据位数（通常 8 位）
 *   lpspi_clock_polarity_t cpol;     — 时钟极性（空闲时 SCK 的电平）
 *     kLPSPI_ClockPolarityActiveHigh — CPOL=0（空闲低电平）
 *     kLPSPI_ClockPolarityActiveLow  — CPOL=1（空闲高电平）
 *   lpspi_clock_phase_t cpha;        — 时钟相位（数据在哪个边沿采样）
 *     kLPSPI_ClockPhaseFirstEdge     — CPHA=0（第一个边沿采样）
 *     kLPSPI_ClockPhaseSecondEdge    — CPHA=1（第二个边沿采样）
 *   lpspi_shift_direction_t direction — 移位方向（MSB 或 LSB 优先）
 *   uint32_t whichPcs;               — 片选信号选择（如 kLPSPI_Pcs0）
 *   lpspi_pcs_polarity_config_t pcsActiveHighOrLow — 片选有效电平
 *     kLPSPI_PcsActiveLow  — 低电平有效（最常用）
 *     kLPSPI_PcsActiveHigh — 高电平有效
 *   uint32_t pcsToSckDelayInNanoSec        — PCS → SCK 延迟（纳秒）
 *   uint32_t lastSckToPcsDelayInNanoSec    — SCK → PCS 延迟（纳秒）
 *   uint32_t betweenTransferDelayInNanoSec — 两次传输间隔（纳秒）
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（SPI 实例、时钟频率等宏定义） */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_lpspi_freertos.h" /* NXP LPSPI FreeRTOS 封装驱动 */

/* SPI 通信波特率：500kHz
 * 可根据外设需求调整：
 *   500000U  — 500kHz（低速传感器、Flash 读取 ID 等）
 *   1000000U — 1MHz
 *   4000000U — 4MHz
 *   8000000U — 8MHz（部分 SPI Flash 支持更高）
 */
#define SPI_DEMO_BAUDRATE_HZ (500000U)

/* LPSPI FreeRTOS 句柄（含互斥锁 + 信号量） */
static lpspi_rtos_handle_t s_spi_handle;

/**
 * @brief 初始化 LPSPI1 主机模式（FreeRTOS 封装版）
 *
 * @return status_t 初始化状态（kStatus_Success = 成功）
 */
static status_t spi_demo_init(void)
{
    lpspi_master_config_t config; /* LPSPI 主机配置结构体 */

    /*
     * 【NXP SDK】LPSPI_MasterGetDefaultConfig(&config)
     *
     * 功能：获取 LPSPI 主机的默认配置参数
     * 默认值：
     *   baudRate           = 500000（500kHz）
     *   bitsPerFrame       = 8（每帧 8 位）
     *   cpol               = kLPSPI_ClockPolarityActiveHigh（CPOL=0）
     *   cpha               = kLPSPI_ClockPhaseFirstEdge（CPHA=0）
     *   direction          = kLPSPI_MsbFirst（MSB 优先）
     *   whichPcs           = kLPSPI_Pcs0（使用 PCS0 片选）
     *   pcsActiveHighOrLow = kLPSPI_PcsActiveLow（低电平有效）
     *   pcsToSckDelay      = 0
     *   lastSckToPcsDelay  = 0
     *   betweenTransferDelay = 0
     */
    LPSPI_MasterGetDefaultConfig(&config);

    /* 覆盖部分默认配置 */
    config.baudRate                      = SPI_DEMO_BAUDRATE_HZ;
    config.bitsPerFrame                  = 8U;       /* 每帧 8 位数据 */
    config.whichPcs                      = APP_SPI_PCS_FOR_INIT; /* 板级定义的片选信号 */
    config.pcsActiveHighOrLow            = kLPSPI_PcsActiveLow;  /* 片选低电平有效 */
    /* 时序延迟：设置为半个时钟周期（1μs @ 500kHz） */
    config.pcsToSckDelayInNanoSec        = 1000000000U / (SPI_DEMO_BAUDRATE_HZ * 2U);
    config.lastSckToPcsDelayInNanoSec    = 1000000000U / (SPI_DEMO_BAUDRATE_HZ * 2U);
    config.betweenTransferDelayInNanoSec = 1000000000U / (SPI_DEMO_BAUDRATE_HZ * 2U);

    /*
     * 【NXP SDK】LPSPI_RTOS_Init(&handle, base, &config, srcClkHz)
     *
     * 功能：初始化 LPSPI + FreeRTOS RTOS 封装
     *   - 初始化底层 LPSPI 外设
     *   - 创建互斥锁（保护并发访问）
     *   - 创建信号量（传输完成通知）
     *
     * 参数1：&s_spi_handle  — RTOS 句柄
     * 参数2：APP_SPI_BASE    — LPSPI 实例基址（如 LPSPI1）
     * 参数3：&config         — 主机配置
     * 参数4：APP_SPI_CLOCK_FREQ — 输入时钟频率
     */
    return LPSPI_RTOS_Init(&s_spi_handle, APP_SPI_BASE, &config, APP_SPI_CLOCK_FREQ);
}

/**
 * @brief 执行一次 SPI 传输：发送 JEDEC ID 查询命令
 *
 * 发送数据：{0x9F, 0x00, 0x00, 0x00}
 *   0x9F = JEDEC ID 标准查询命令
 *   0x00 × 3 = 填充字节（产生时钟以接收响应）
 *
 * 如果总线上有 SPI Flash，接收数据通常为：
 *   rx[0] = 填充回显（无意义）
 *   rx[1] = Manufacturer ID（如 0xEF for Winbond, 0xC8 for GigaDevice）
 *   rx[2] = Memory Type
 *   rx[3] = Capacity
 *
 * 如果总线上无设备，接收数据全为 0x00 或 0xFF。
 */
static void spi_demo_transfer_once(void)
{
    /* 发送缓冲区：JEDEC ID 查询命令 + 3 个填充字节 */
    uint8_t tx_data[] = {0x9FU, 0x00U, 0x00U, 0x00U};
    /* 接收缓冲区：SPI 全双工，发送同时接收 */
    uint8_t rx_data[sizeof(tx_data)] = {0};

    /*
     * 【NXP SDK】lpspi_transfer_t 结构体
     *
     * txData      — 发送数据缓冲区指针
     * rxData      — 接收数据缓冲区指针（NULL = 不接收）
     * dataSize    — 传输数据字节数（发送和接收长度相同，因为全双工）
     * configFlags — 传输配置标志（如片选信号选择）
     */
    lpspi_transfer_t transfer = {
        .txData      = tx_data,
        .rxData      = rx_data,
        .dataSize    = sizeof(tx_data),
        .configFlags = APP_SPI_PCS_FOR_TRANSFER, /* 板级定义的传输片选配置 */
    };

    /*
     * 【NXP SDK】LPSPI_RTOS_Transfer(&handle, &transfer)
     *
     * 功能：执行 SPI 传输（线程安全）
     *   - 获取互斥锁
     *   - 执行全双工传输（同时发送 txData 和接收 rxData）
     *   - 等待传输完成
     *   - 释放互斥锁
     *
     * 返回值：kStatus_Success = 成功
     */
    status_t status = LPSPI_RTOS_Transfer(&s_spi_handle, &transfer);

    PRINTF("SPI LPSPI1 status=%d, rx=%02x %02x %02x %02x\r\n", status, rx_data[0], rx_data[1], rx_data[2],
           rx_data[3]);
}

/**
 * @brief SPI 演示的 FreeRTOS 任务入口函数
 *
 * 功能：初始化 LPSPI1 后，每 3 秒发送一次 JEDEC ID 查询命令并打印接收数据。
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void spi_demo_task(void *pvParameters)
{
    (void)pvParameters;

    status_t status = spi_demo_init();
    PRINTF("SPI demo init status=%d\r\n", status);

    for (;;)
    {
        if (status == kStatus_Success)
        {
            spi_demo_transfer_once();
        }

        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}
