/*
 * @file i2c_demo.c
 * @brief I2C 总线扫描演示 —— 使用 MCXN947 的 LPI2C2（Low Power I2C 2）主机模式
 *        扫描 I2C 总线上地址范围 0x08~0x77 的所有设备，报告发现的外设。
 *
 * 【新手导读】
 * - I2C（Inter-Integrated Circuit）是一种两线制串行总线，广泛用于连接传感器、EEPROM 等低速外设。
 * - 本 demo 使用 NXP 的 LPI2C（Low Power I2C）外设，配合 FreeRTOS RTOS 封装层。
 * - 涉及的 NXP SDK 函数：
 *   ✅ LPI2C_MasterGetDefaultConfig() — 获取 LPI2C 主机默认配置
 *   ✅ LPI2C_RTOS_Init()              — 初始化 LPI2C（含 FreeRTOS 信号量）
 *   ✅ LPI2C_RTOS_Transfer()          — 执行 I2C 传输（线程安全，带互斥锁）
 * - 涉及的 NXP SDK 类型：
 *   ✅ lpi2c_master_config_t   — LPI2C 主机配置结构体
 *   ✅ lpi2c_master_transfer_t — LPI2C 传输描述结构体
 *   ✅ lpi2c_rtos_handle_t     — FreeRTOS 封装的 LPI2C 句柄
 *
 * 【LPI2C 驱动库 API 速查】
 *
 * 基础驱动层（fsl_lpi2c.h）：
 *   LPI2C_MasterGetDefaultConfig(&config) — 获取默认主机配置
 *   LPI2C_MasterInit(base, &config, srcClkHz) — 初始化 LPI2C 主机
 *   LPI2C_MasterDeinit(base) — 反初始化
 *
 *   阻塞传输：
 *   LPI2C_MasterStart(base, addr, dir) — 发送 START + 地址
 *   LPI2C_MasterStop(base)             — 发送 STOP
 *   LPI2C_MasterReceive(base, buf, sz) — 阻塞接收数据
 *   LPI2C_MasterSend(base, buf, sz)    — 阻塞发送数据
 *
 *   非阻塞传输（中断/DMA 驱动）：
 *   LPI2C_MasterTransferCreateHandle(base, &handle, callback, userData)
 *   LPI2C_MasterTransferNonBlocking(base, &handle, &transfer)
 *   LPI2C_MasterTransferGetCount(base, &handle, &count)
 *   LPI2C_MasterTransferAbort(base, &handle)
 *
 * FreeRTOS 封装层（fsl_lpi2c_freertos.h）：
 *   LPI2C_RTOS_Init(&rtosHandle, base, &config, srcClkHz)
 *     — 初始化 LPI2C + FreeRTOS 信号量/互斥锁
 *   LPI2C_RTOS_Deinit(&rtosHandle)
 *     — 反初始化
 *   LPI2C_RTOS_Transfer(&rtosHandle, &transfer)
 *     — 线程安全的 I2C 传输，内部使用互斥锁保护，传输完成后通过信号量通知
 *
 * 【lpi2c_master_config_t 结构体】
 *   typedef struct {
 *       bool enableMaster;                    // 是否使能主机模式（默认 true）
 *       bool enableDoze;                      // 低功耗模式下是否使能（默认 false）
 *       bool debugEnable;                     // 调试模式下是否继续传输（默认 false）
 *       bool ignoreAck;                       // 是否忽略 ACK/NACK（默认 false）
 *       lpi2c_master_pin_config_t pinConfig;  // 引脚配置（开漏/推挽等）
 *         可选值：
 *           kLPI2C_2PinOpenDrain  — 标准开漏模式（最常用）
 *           kLPI2C_2PinPushPull   — 推挽模式
 *           kLPI2C_4PinPushPull   — 4 线推挽
 *           kLPI2C_2PinOutputOnly — 超快模式
 *       uint32_t baudRate_Hz;                 // 波特率（标准 100kHz / 快速 400kHz / 高速 1MHz）
 *       uint32_t busIdleTimeout_ns;           // 总线空闲超时（纳秒，0=禁用）
 *       uint32_t pinLowTimeout_ns;            // 引脚低电平超时（纳秒，0=禁用）
 *       uint8_t sdaGlitchFilterWidth_ns;      // SDA 毛刺滤波器宽度（纳秒，0=禁用）
 *       uint8_t sclGlitchFilterWidth_ns;      // SCL 毛刺滤波器宽度（纳秒，0=禁用）
 *       struct { bool enable; source; polarity; } hostRequest; // 主机请求配置
 *   } lpi2c_master_config_t;
 *
 * 【lpi2c_master_transfer_t 结构体】
 *   typedef struct {
 *       uint32_t flags;              // 传输选项标志
 *         kLPI2C_TransferDefaultFlag  — 正常传输（发 START + STOP）
 *         kLPI2C_TransferNoStartFlag  — 不发 START（用于连续读写）
 *         kLPI2C_TransferNoStopFlag   — 不发 STOP（用于重复 START）
 *       uint16_t slaveAddress;       // 7 位从机地址
 *       lpi2c_direction_t direction; // 传输方向
 *         kLPI2C_Write — 写操作
 *         kLPI2C_Read  — 读操作
 *       uint32_t subaddress;         // 寄存器子地址（最大 4 字节，无子地址设为 0）
 *       size_t subaddressSize;       // 子地址长度（0~4 字节，0 = 不发送子地址）
 *       void *data;                  // 数据缓冲区指针
 *       size_t dataSize;             // 数据字节数
 *   } lpi2c_master_transfer_t;
 *
 * 【I2C 总线地址说明】
 *   - I2C 使用 7 位地址（0x00~0x7F）
 *   - 地址 0x00~0x07 和 0x78~0x7F 为保留地址
 *   - 本 demo 扫描 0x08~0x77（共 112 个地址）
 *   - 扫描方法：对每个地址发送一个空的写请求，收到 ACK = 设备存在
 */

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置（I2C 实例、时钟频率等宏定义） */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_lpi2c_freertos.h" /* NXP LPI2C FreeRTOS 封装驱动 */

/* I2C 通信波特率：100kHz（标准模式）
 * 其他常用速率：
 *   100000U  — 标准模式（Standard Mode, 100kHz）
 *   400000U  — 快速模式（Fast Mode, 400kHz）
 *   1000000U — 高速模式（Fast Mode Plus, 1MHz）
 */
#define I2C_DEMO_BAUDRATE_HZ (100000U)

/*
 * LPI2C FreeRTOS 句柄 —— 包含底层驱动句柄 + FreeRTOS 互斥锁/信号量
 * 多个任务可以通过同一个句柄安全地使用同一个 I2C 总线
 */
static lpi2c_rtos_handle_t s_i2c_handle;

/**
 * @brief 初始化 LPI2C2 主机模式（FreeRTOS 封装版）
 *
 * @return status_t 初始化状态（kStatus_Success = 成功）
 */
static status_t i2c_demo_init(void)
{
    lpi2c_master_config_t config; /* LPI2C 主机配置结构体 */

    /*
     * 【NXP SDK】LPI2C_MasterGetDefaultConfig(&config)
     *
     * 功能：获取 LPI2C 主机的默认配置参数
     * 默认值：
     *   enableMaster       = true
     *   enableDoze         = false
     *   debugEnable        = false
     *   ignoreAck          = false
     *   pinConfig          = kLPI2C_2PinOpenDrain
     *   baudRate_Hz        = 100000（100kHz）
     *   busIdleTimeout_ns  = 0（禁用）
     *   pinLowTimeout_ns   = 0（禁用）
     *   sdaGlitchFilterWidth_ns = 0（禁用）
     *   sclGlitchFilterWidth_ns = 0（禁用）
     *   hostRequest.enable = false
     */
    LPI2C_MasterGetDefaultConfig(&config);

    /* 覆盖默认波特率（100kHz 不变，但显式设置便于修改） */
    config.baudRate_Hz = I2C_DEMO_BAUDRATE_HZ;
    /* 使能调试模式下继续传输（方便调试时观察 I2C 波形） */
    config.debugEnable = true;

    /*
     * 【NXP SDK】LPI2C_RTOS_Init(&handle, base, &config, srcClkHz)
     *
     * 功能：初始化 LPI2C 主机 + FreeRTOS RTOS 封装层
     *   - 初始化底层 LPI2C 外设
     *   - 创建 FreeRTOS 互斥锁（Mutex）：保护多任务并发访问
     *   - 创建 FreeRTOS 信号量（Semaphore）：传输完成后通知等待任务
     *
     * 参数1：&s_i2c_handle  — RTOS 句柄（含底层句柄 + 互斥锁 + 信号量）
     * 参数2：APP_I2C_BASE    — LPI2C 实例基址（如 LPI2C2）
     * 参数3：&config         — 主机配置结构体
     * 参数4：APP_I2C_CLOCK_FREQ — 输入时钟频率（Hz）
     *
     * 返回值：kStatus_Success = 成功
     */
    return LPI2C_RTOS_Init(&s_i2c_handle, APP_I2C_BASE, &config, APP_I2C_CLOCK_FREQ);
}

/**
 * @brief 执行一次 I2C 总线扫描
 *
 * 对地址 0x08~0x77 发送空写请求，收到 ACK 的地址即为存在的 I2C 设备。
 * 通过串口打印所有发现的设备地址。
 */
static void i2c_demo_scan_once(void)
{
    uint32_t found_count = 0U;

    PRINTF("I2C scan on LPI2C2: ");

    /* 扫描标准 7 位 I2C 地址范围（排除保留地址） */
    for (uint8_t address = 0x08U; address <= 0x77U; address++)
    {
        /* 构造一个空写传输（无数据），仅用于探测设备是否存在 */
        lpi2c_master_transfer_t transfer = {0};

        transfer.flags        = kLPI2C_TransferDefaultFlag; /* 正常传输（START + STOP） */
        transfer.slaveAddress = address;                     /* 当前扫描的从机地址 */
        transfer.direction    = kLPI2C_Write;                /* 写操作（不读取数据） */
        /* subaddress/subaddressSize/data/dataSize 均为 0 → 空写 */

        /*
         * 【NXP SDK】LPI2C_RTOS_Transfer(&handle, &transfer)
         *
         * 功能：执行 I2C 传输（线程安全）
         *   - 获取互斥锁（防止多任务同时使用总线）
         *   - 启动非阻塞传输
         *   - 等待信号量（传输完成通知）
         *   - 释放互斥锁
         *
         * 返回值：
         *   kStatus_Success — 设备响应了 ACK（设备存在）
         *   kStatus_LPI2C_Nak — 设备返回 NAK（设备不存在或地址错误）
         */
        if (LPI2C_RTOS_Transfer(&s_i2c_handle, &transfer) == kStatus_Success)
        {
            PRINTF("0x%02x ", address);
            found_count++;
        }
    }

    if (found_count == 0U)
    {
        PRINTF("no device");
    }

    PRINTF("\r\n");
}

/**
 * @brief I2C 扫描演示的 FreeRTOS 任务入口函数
 *
 * 功能：初始化 LPI2C2 后，每 3 秒执行一次总线扫描并打印结果。
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void i2c_demo_task(void *pvParameters)
{
    (void)pvParameters;

    /* 初始化 I2C */
    status_t status = i2c_demo_init();
    PRINTF("I2C demo init status=%d\r\n", status);

    for (;;)
    {
        /* 只有初始化成功才执行扫描 */
        if (status == kStatus_Success)
        {
            i2c_demo_scan_once();
        }

        /* 每 3 秒扫描一次 */
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}
