/*
 * @file i3c_p3t1755_demo.c
 * @brief I3C 温度传感器演示 —— 使用 MCXN947 的 I3C1 总线与 FRDM-MCXN947 板载
 *        P3T1755 数字温度传感器通信，读取并打印环境温度。
 *
 * 【新手导读】
 * - I3C（Improved Inter-Integrated Circuit）是 I2C 的升级版：
 *     - 兼容 I2C 设备（向后兼容）
 *     - 支持更高速率（SDR 模式最高 12.5MHz，DDR 模式更高）
 *     - 支持动态地址分配（DAA）—— 主机自动为从机分配地址
 *     - 支持带内中断（IBI）—— 从机可以主动通知主机
 *     - 更低的功耗
 * - P3T1755 是 NXP 的 I3C 数字温度传感器，精度 ±0.5°C，分辨率 0.0625°C
 *
 * 【I3C 关键概念】
 * - 静态地址（Static Address）：I2C 兼容的 7 位地址，P3T1755 默认为 0x48
 * - 动态地址（Dynamic Address）：I3C 主机通过 DAA（Dynamic Address Assignment）协议分配
 * - CCC（Common Command Code）：I3C 广播命令，用于控制总线上所有从机
 *   例如：RSTDAA（复位动态地址）、SETDASA（用静态地址设置动态地址）
 * - SDR 模式（Single Data Rate）：标准 I3C 传输模式
 *
 * 【涉及的 NXP SDK 函数】
 *   ✅ I3C_MasterGetDefaultConfig()          — 获取 I3C 主机默认配置
 *   ✅ I3C_MasterInit()                      — 初始化 I3C 主机
 *   ✅ I3C_MasterTransferCreateHandle()      — 创建非阻塞传输句柄
 *   ✅ I3C_MasterTransferBlocking()          — 阻塞式 I3C 传输
 *   ✅ I3C_MasterTransferNonBlocking()       — 非阻塞式 I3C 传输
 *   ✅ P3T1755_Init()                        — 初始化 P3T1755 温度传感器
 *   ✅ P3T1755_ReadTemperature()             — 读取温度值
 *   ✅ APP_InitP3t1755I3cPins()              — 板级引脚复用初始化
 *
 * 【I3C 驱动库（fsl_i3c.h）API 速查】
 *
 * 初始化：
 *   I3C_MasterGetDefaultConfig(&config) — 获取默认主机配置
 *   I3C_MasterInit(base, &config, srcClkHz) — 初始化 I3C 主机
 *   I3C_MasterDeinit(base) — 反初始化
 *
 * 非阻塞传输（中断驱动）：
 *   I3C_MasterTransferCreateHandle(base, &handle, callback, userData)
 *   I3C_MasterTransferNonBlocking(base, &handle, &transfer)
 *   I3C_MasterTransferAbort(base, &handle)
 *
 * 阻塞传输（轮询模式）：
 *   I3C_MasterTransferBlocking(base, &transfer) — 阻塞式传输
 *
 * 状态控制：
 *   I3C_MasterGetStatusFlags(base)    — 获取状态标志
 *   I3C_MasterClearStatusFlags(base, mask) — 清除状态标志
 *   I3C_MasterReset(base)             — 软复位 I3C 模块
 *
 * 【i3c_master_config_t 结构体主要字段】
 *   struct {
 *     uint32_t i2cBaud;          — I2C 兼容模式波特率
 *     uint32_t i3cOpenDrainBaud; — I3C 开漏模式波特率
 *     uint32_t i3cPushPullBaud;  — I3C 推挽模式波特率
 *   } baudRate_Hz;
 *   bool enableOpenDrainStop;    — 开漏模式下是否发送 STOP
 *   bool disableTimeout;         — 是否禁用超时检测
 *   ...（还有高Keeper配置等高级选项）
 *
 * 【i3c_master_transfer_t 结构体主要字段】
 *   uint8_t slaveAddress;       — 从机地址
 *   i3c_direction_t direction;  — 传输方向（kI3C_Read / kI3C_Write）
 *   i3c_bus_type_t busType;     — 总线类型
 *     kI3C_TypeI3CSdr — I3C SDR 模式（最常用）
 *     kI3C_TypeI2C    — I2C 兼容模式
 *     kI3C_TypeI3CDdr — I3C DDR 模式
 *   uint32_t subaddress;        — 寄存器子地址
 *   size_t subaddressSize;      — 子地址长度
 *   void *data;                 — 数据缓冲区
 *   size_t dataSize;            — 数据字节数
 *   uint32_t flags;             — 传输选项
 *     kI3C_TransferDefaultFlag — 正常传输（START + STOP）
 *     kI3C_TransferNoStopFlag  — 不发 STOP（用于连续命令）
 *
 * 【硬件连接】
 *   I3C1_SDA / I3C1_SCL → 板载 P3T1755 温度传感器
 *   静态地址：0x48，动态地址：由 APP_I3C_P3T_SENSOR_DYNAMIC_ADDR 定义
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "FreeRTOS.h"        /* FreeRTOS 内核头文件 */
#include "task.h"             /* FreeRTOS 任务 API */

#include "app.h"              /* 板级应用配置 */
#include "fsl_debug_console.h" /* NXP 调试串口输出宏 PRINTF */
#include "fsl_i3c.h"          /* NXP I3C 驱动库 */
#include "fsl_p3t1755.h"      /* NXP P3T1755 温度传感器驱动库 */

/* I3C 非阻塞传输超时计数（轮询等待次数） */
#define I3C_TRANSFER_TIMEOUT_COUNT 1000000U

/* I3C CCC（Common Command Code）广播地址 — 0x7E 是 I3C 标准广播地址 */
#define I3C_CCC_BROADCAST_ADDR     0x7EU

/* RSTDAA 命令码 — 复位所有从机的动态地址（使其回到静态地址模式） */
#define I3C_CCC_RSTDAA             0x06U

/* SETDASA 命令码 — 使用从机的静态地址来设置其动态地址 */
#define I3C_CCC_SETDASA            0x87U

/* I3C 非阻塞传输完成状态 */
static volatile status_t s_i3cCompletionStatus;
/* I3C 传输完成标志（中断回调中置位） */
static volatile bool s_i3cMasterCompletionFlag;
/* I3C 主机传输句柄（非阻塞模式） */
static i3c_master_handle_t s_p3tI3cMasterHandle;
/* P3T1755 温度传感器句柄 */
static p3t1755_handle_t s_p3t1755Handle;

/**
 * @brief I3C 主机传输完成回调函数
 *
 * 当 I3C 非阻塞传输完成（或出错）时，I3C 中断处理程序调用此函数。
 *
 * @param base     I3C 外设基址
 * @param handle   传输句柄
 * @param status   传输完成状态（kStatus_Success = 成功）
 * @param userData 用户数据（本 demo 未使用）
 */
static void i3c_master_callback(I3C_Type *base, i3c_master_handle_t *handle, status_t status, void *userData)
{
    (void)base;
    (void)handle;
    (void)userData;

    s_i3cCompletionStatus = status;    /* 保存传输状态 */
    s_i3cMasterCompletionFlag = true;  /* 通知等待任务传输已完成 */
}

/*
 * I3C 主机回调函数集合：
 *   .slave2Master    — 从机请求变为主机的回调（本 demo 不使用）
 *   .ibiCallback     — 带内中断（IBI）回调（本 demo 不使用）
 *   .transferComplete — 传输完成回调
 */
static const i3c_master_transfer_callback_t s_i3cMasterCallback = {
    .slave2Master = NULL, .ibiCallback = NULL, .transferComplete = i3c_master_callback};

/**
 * @brief 等待 I3C 非阻塞传输完成（带超时）
 *
 * 轮询 s_i3cMasterCompletionFlag，直到回调函数置位或超时。
 *
 * @return status_t 传输状态（kStatus_Success / kStatus_Timeout）
 */
static status_t wait_i3c_transfer_done(void)
{
    uint32_t timeout = 0U;

    while (!s_i3cMasterCompletionFlag)
    {
        if (++timeout > I3C_TRANSFER_TIMEOUT_COUNT)
        {
            return kStatus_Timeout; /* 超时退出 */
        }
    }

    return s_i3cCompletionStatus; /* 返回回调中记录的状态 */
}

/**
 * @brief 通过 I3C 向 P3T1755 传感器写入数据
 *
 * 使用非阻塞传输模式，发送命令后等待传输完成。
 *
 * @param deviceAddress 设备地址（动态地址）
 * @param regAddress    寄存器地址
 * @param regData       要写入的数据
 * @param dataSize      数据字节数
 * @return status_t 传输状态
 */
static status_t i3c_write_sensor(uint8_t deviceAddress, uint32_t regAddress, uint8_t *regData, size_t dataSize)
{
    i3c_master_transfer_t masterXfer = {0};
    status_t result;

    masterXfer.slaveAddress = deviceAddress;    /* 从机动态地址 */
    masterXfer.direction = kI3C_Write;          /* 写操作 */
    masterXfer.busType = kI3C_TypeI3CSdr;       /* I3C SDR 模式 */
    masterXfer.subaddress = regAddress;          /* 寄存器地址 */
    masterXfer.subaddressSize = 1U;              /* 寄存器地址为 1 字节 */
    masterXfer.data = regData;                   /* 待写入数据 */
    masterXfer.dataSize = dataSize;              /* 数据长度 */
    masterXfer.flags = kI3C_TransferDefaultFlag; /* 正常传输（START + STOP） */

    s_i3cMasterCompletionFlag = false;
    s_i3cCompletionStatus = kStatus_Success;

    /*
     * 【NXP SDK】I3C_MasterTransferNonBlocking(base, &handle, &transfer)
     *
     * 功能：启动非阻塞 I3C 传输
     *   - 传输在后台进行（中断驱动），函数立即返回
     *   - 传输完成后调用注册的回调函数
     *
     * 参数1：APP_I3C_P3T_MASTER — I3C 主机实例（如 I3C1）
     * 参数2：&s_p3tI3cMasterHandle — 传输句柄
     * 参数3：&masterXfer — 传输描述
     */
    result = I3C_MasterTransferNonBlocking(APP_I3C_P3T_MASTER, &s_p3tI3cMasterHandle, &masterXfer);
    if (result != kStatus_Success)
    {
        return result;
    }

    return wait_i3c_transfer_done();
}

/**
 * @brief 通过 I3C 从 P3T1755 传感器读取数据
 *
 * 使用非阻塞传输模式，发送寄存器地址 + 读命令后等待数据返回。
 *
 * @param deviceAddress 设备地址（动态地址）
 * @param regAddress    寄存器地址
 * @param regData       读取数据的缓冲区
 * @param dataSize      要读取的字节数
 * @return status_t 传输状态
 */
static status_t i3c_read_sensor(uint8_t deviceAddress, uint32_t regAddress, uint8_t *regData, size_t dataSize)
{
    i3c_master_transfer_t masterXfer = {0};
    status_t result;

    masterXfer.slaveAddress = deviceAddress;
    masterXfer.direction = kI3C_Read;           /* 读操作 */
    masterXfer.busType = kI3C_TypeI3CSdr;
    masterXfer.subaddress = regAddress;
    masterXfer.subaddressSize = 1U;
    masterXfer.data = regData;                  /* 接收数据缓冲区 */
    masterXfer.dataSize = dataSize;
    masterXfer.flags = kI3C_TransferDefaultFlag;

    s_i3cMasterCompletionFlag = false;
    s_i3cCompletionStatus = kStatus_Success;

    result = I3C_MasterTransferNonBlocking(APP_I3C_P3T_MASTER, &s_p3tI3cMasterHandle, &masterXfer);
    if (result != kStatus_Success)
    {
        return result;
    }

    return wait_i3c_transfer_done();
}

/**
 * @brief 为 P3T1755 设置 I3C 动态地址
 *
 * I3C 协议支持动态地址分配（DAA），本函数通过 CCC 广播命令实现：
 *   1. RSTDAA — 复位所有从机的动态地址
 *   2. SETDASA — 指定使用静态地址来设置动态地址
 *
 * 流程详解：
 *   Step 1: 广播 RSTDAA (0x06) → 清除总线上所有从机的动态地址
 *   Step 2: 广播 SETDASA (0x87) + NoStop → 进入 SETDASA 命令模式
 *   Step 3: 向静态地址发送动态地址值 → 完成地址映射
 *
 * @return status_t 操作状态
 */
static status_t p3t1755_set_dynamic_address(void)
{
    i3c_master_transfer_t masterXfer = {0};
    uint8_t txBuff[1];
    status_t result;

    /* ---- Step 1: 广播 RSTDAA 命令，复位所有从机的动态地址 ---- */
    txBuff[0] = I3C_CCC_RSTDAA;                     /* 命令码：0x06 */
    masterXfer.slaveAddress = I3C_CCC_BROADCAST_ADDR; /* 广播地址：0x7E */
    masterXfer.data = txBuff;
    masterXfer.dataSize = sizeof(txBuff);
    masterXfer.direction = kI3C_Write;
    masterXfer.busType = kI3C_TypeI3CSdr;
    masterXfer.flags = kI3C_TransferDefaultFlag;

    /*
     * 【NXP SDK】I3C_MasterTransferBlocking(base, &transfer)
     *
     * 功能：阻塞式 I3C 传输
     *   - 发起传输并等待完成后才返回
     *   - 适用于简单的命令发送（如 CCC 广播命令）
     *   - 与 NonBlocking 版本的区别：不需要回调函数
     */
    result = I3C_MasterTransferBlocking(APP_I3C_P3T_MASTER, &masterXfer);
    if (result != kStatus_Success)
    {
        return result;
    }

    /* ---- Step 2: 广播 SETDASA 命令（不发 STOP，保持总线占用） ---- */
    memset(&masterXfer, 0, sizeof(masterXfer));
    txBuff[0] = I3C_CCC_SETDASA;                    /* 命令码：0x87 */
    masterXfer.slaveAddress = I3C_CCC_BROADCAST_ADDR;
    masterXfer.data = txBuff;
    masterXfer.dataSize = sizeof(txBuff);
    masterXfer.direction = kI3C_Write;
    masterXfer.busType = kI3C_TypeI3CSdr;
    masterXfer.flags = kI3C_TransferNoStopFlag;      /* 不发 STOP！保持总线 */

    result = I3C_MasterTransferBlocking(APP_I3C_P3T_MASTER, &masterXfer);
    if (result != kStatus_Success)
    {
        return result;
    }

    /* ---- Step 3: 向从机静态地址发送动态地址值 ---- */
    memset(&masterXfer, 0, sizeof(masterXfer));
    txBuff[0] = APP_I3C_P3T_SENSOR_DYNAMIC_ADDR << 1U;  /* 动态地址左移 1 位（I3C 协议格式） */
    masterXfer.slaveAddress = APP_I3C_P3T_SENSOR_STATIC_ADDR; /* 从机静态地址（0x48） */
    masterXfer.data = txBuff;
    masterXfer.dataSize = sizeof(txBuff);
    masterXfer.direction = kI3C_Write;
    masterXfer.busType = kI3C_TypeI3CSdr;
    masterXfer.flags = kI3C_TransferDefaultFlag;     /* 发 STOP，完成 SETDASA 流程 */

    return I3C_MasterTransferBlocking(APP_I3C_P3T_MASTER, &masterXfer);
}

/**
 * @brief 打印温度值（保留 3 位小数）
 *
 * @param temperature 温度值（摄氏度，double 类型）
 */
static void print_temperature(double temperature)
{
    int32_t milliC = (int32_t)(temperature * 1000.0);
    int32_t absMilliC = (milliC < 0) ? -milliC : milliC;
    int32_t whole = absMilliC / 1000;
    int32_t frac = absMilliC % 1000;
    const char *sign = (milliC < 0) ? "-" : "";

    if (frac < 10)
    {
        PRINTF("Temperature: %s%d.00%d C\r\n", sign, (int)whole, (int)frac);
    }
    else if (frac < 100)
    {
        PRINTF("Temperature: %s%d.0%d C\r\n", sign, (int)whole, (int)frac);
    }
    else
    {
        PRINTF("Temperature: %s%d.%d C\r\n", sign, (int)whole, (int)frac);
    }
}

/**
 * @brief I3C P3T1755 温度传感器演示的 FreeRTOS 任务入口函数
 *
 * 功能概述：
 *   1. 初始化 I3C1 主机和 P3T1755 引脚
 *   2. 为 P3T1755 分配 I3C 动态地址（通过 SETDASA）
 *   3. 初始化 P3T1755 传感器驱动
 *   4. 主循环每秒读取并打印温度
 *
 * @param pvParameters FreeRTOS 任务参数（本任务未使用）
 */
void i3c_p3t1755_demo_task(void *pvParameters)
{
    (void)pvParameters;

    i3c_master_config_t masterConfig;   /* I3C 主机配置 */
    p3t1755_config_t p3t1755Config;     /* P3T1755 传感器配置 */
    status_t result;

    /* ---- 第1步：引脚复用初始化 ---- */
    APP_InitP3t1755I3cPins();

    PRINTF("I3C P3T1755 temperature sensor demo.\r\n");
    PRINTF("I3C1 static addr=0x%x, dynamic addr=0x%x\r\n", APP_I3C_P3T_SENSOR_STATIC_ADDR,
           APP_I3C_P3T_SENSOR_DYNAMIC_ADDR);

    /* ---- 第2步：初始化 I3C 主机 ---- */
    /*
     * 【NXP SDK】I3C_MasterGetDefaultConfig(&config)
     * 获取默认 I3C 主机配置（波特率、使能选项等）
     */
    I3C_MasterGetDefaultConfig(&masterConfig);

    /* 配置三种模式的波特率 */
    masterConfig.baudRate_Hz.i2cBaud = APP_I3C_P3T_I2C_BAUDRATE;          /* I2C 兼容模式 */
    masterConfig.baudRate_Hz.i3cOpenDrainBaud = APP_I3C_P3T_OD_BAUDRATE;  /* I3C 开漏模式 */
    masterConfig.baudRate_Hz.i3cPushPullBaud = APP_I3C_P3T_PP_BAUDRATE;   /* I3C 推挽模式 */
    masterConfig.enableOpenDrainStop = false;   /* 开漏模式不发 STOP（I3C 标准） */
    masterConfig.disableTimeout = true;          /* 禁用超时（调试阶段简化处理） */

    /*
     * 【NXP SDK】I3C_MasterInit(base, &config, srcClkHz)
     * 初始化 I3C 主机外设（使能时钟 + 写入配置）
     */
    I3C_MasterInit(APP_I3C_P3T_MASTER, &masterConfig, APP_I3C_P3T_CLOCK_FREQ);

    /*
     * 【NXP SDK】I3C_MasterTransferCreateHandle(base, &handle, &callbacks, userData)
     * 创建非阻塞传输句柄，注册传输完成回调函数
     */
    I3C_MasterTransferCreateHandle(APP_I3C_P3T_MASTER, &s_p3tI3cMasterHandle, &s_i3cMasterCallback, NULL);

    /* ---- 第3步：分配动态地址 ---- */
    result = p3t1755_set_dynamic_address();
    if (result != kStatus_Success)
    {
        PRINTF("P3T1755 set dynamic address failed, status=%d\r\n", result);
    }

    /* ---- 第4步：初始化 P3T1755 传感器驱动 ---- */
    /*
     * p3t1755_config_t 配置：
     *   writeTransfer  — 写数据的传输函数（指向 i3c_write_sensor）
     *   readTransfer   — 读数据的传输函数（指向 i3c_read_sensor）
     *   sensorAddress  — 传感器动态地址
     *   oneshotMode    — 是否使用单次转换模式（false = 连续转换）
     *
     * 【NXP SDK】P3T1755_Init(&handle, &config)
     * 初始化 P3T1755 传感器驱动（配置转换模式等）
     */
    p3t1755Config.writeTransfer = i3c_write_sensor;
    p3t1755Config.readTransfer = i3c_read_sensor;
    p3t1755Config.sensorAddress = APP_I3C_P3T_SENSOR_DYNAMIC_ADDR;
    p3t1755Config.oneshotMode = false;  /* 连续转换模式 */

    result = P3T1755_Init(&s_p3t1755Handle, &p3t1755Config);
    if (result != kStatus_Success)
    {
        PRINTF("P3T1755 init failed, status=%d\r\n", result);
    }

    /* ---- 主循环：每秒读取温度 ---- */
    for (;;)
    {
        double temperature = 0.0;

        /*
         * 【NXP SDK】P3T1755_ReadTemperature(&handle, &temperature)
         * 读取 P3T1755 的温度寄存器，转换为摄氏度
         *   - 分辨率：0.0625°C
         *   - 精度：±0.5°C
         *   - 转换时间：约 28ms
         */
        result = P3T1755_ReadTemperature(&s_p3t1755Handle, &temperature);
        if (result == kStatus_Success)
        {
            print_temperature(temperature);
        }
        else
        {
            PRINTF("P3T1755 read temperature failed, status=%d\r\n", result);
        }

        vTaskDelay(pdMS_TO_TICKS(1000U));
    }
}
