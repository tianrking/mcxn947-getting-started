# 以 MCXN947 为例理解 NXP 芯片的外设与引脚配置

## 写在前面

从 STM32 转到 NXP，最大的不适应不是语言或工具链，而是"找东西的方式变了"。
STM32 有 CubeMX，点几下就把引脚和驱动配好了，然后直接在 IDE 里写业务逻辑。
NXP 没有这么一体化的体验——引脚配置在 `pin_mux.c` 里手写，驱动初始化参考 SDK 里的 example，外设之间的关系也要自己去理解。

这份文档以 MCXN947（FRDM-MCXN947 开发板）为实例，记录 NXP 芯片外设配置的完整方法论。
内容是 MCXN947 具体的，但思路和查找方式对其他 NXP 芯片（如 LPC、Kinetis、i.MX RT 系列）同样适用，
因为它们共享同一套 SDK 框架（MCUXpresso SDK）和类似的 FlexComm/SCT/FLEXIO 架构。

## 信息来源

本文档的所有内容来自以下官方资料，可复现、可验证：

| 来源 | 在哪里 | 用途 |
|------|--------|------|
| MCUXpresso SDK (MCUX SDK) | NXP 官网或 MCUXpresso IDE 内下载 | 驱动、示例代码、芯片定义文件 |
| SDK 内 `driver_examples/` 目录 | SDK 包内 `examples/_boards/frdmmcxn947/driver_examples/<外设>/` | 每个外设都有完整工程，含 pin_mux.c |
| SDK 内芯片特性文件 | `devices/MCX/MCXN/MCXN947/MCXN947_cm33_core0_features.h` | 用 `FSL_FEATURE_SOC_*_COUNT` 宏列出芯片有多少路每种外设 |
| SDK 内芯片寄存器定义 | `devices/MCX/MCXN/MCXN947/MCXN947_cm33_core0.h` | 所有外设寄存器结构体和基地址 |
| SDK 驱动头文件 | `drivers/<外设>/fsl_<外设>.h` | API 声明、配置结构体、枚举值 |
| MCUXpresso Config Tools | NXP 官网下载，独立安装或集成在 IDE 中 | 图形化引脚配置，类似 CubeMX |
| MCXN947 Datasheet | NXP 官网 MCXN947 产品页下载 | 引脚复用表（Pin Multiplexing）、封装引脚图 |
| MCXN947 Reference Manual | 同上 | 外设寄存器详细说明、框图 |

**查找优先级**：先看 SDK example 的 `pin_mux.c`（最快最准），再看芯片 Datasheet 的引脚复用表（最全），有疑问时查 Reference Manual。

## 本文档的芯片和开发板

- 芯片：MCXN947VDF（ARM Cortex-M33 双核，144MHz，512KB SRAM，1MB Flash）
- 开发板：FRDM-MCXN947
- 开发环境：MCUXpresso IDE + MCUXpresso Config Tools
- SDK 版本：MCUXpresso SDK 2.x（本工程使用的 SDK）

---

## 目录

- [1 NXP 与 STM32 的关键差异](#1-nxp-与-stm32-的关键差异)
- [2 引脚复用系统](#2-引脚复用系统)
- [3 LP_FLEXCOMM 通信控制器](#3-lp_flexcomm-通信控制器)
- [4 协议配置完整流程（SPI / I2C / UART / CAN / PWM / ADC / I3C / SAI）](#4-协议配置完整流程)
- [5 控制器选择与引脚权衡策略](#5-控制器选择与引脚权衡策略)
- [6 全部外设清单与引脚速查](#6-全部外设清单与引脚速查)
- [7 找引脚的方法](#7-找引脚的方法)
- [8 Mux 值速查](#8-mux-值速查)
- [9 pin_mux.c 编写模板](#9-pin_muxc-编写模板)
- [附录](#附录)

---

## 1 NXP 与 STM32 的关键差异

### 1.1 设计思路对比

STM32 的外设类型固定：SPI1 就是 SPI，I2C1 就是 I2C，引脚映射在数据手册的 AF 表里。
CubeMX 点一下就配好了，开发流程是"CubeMX 配驱动 → IDE 写业务"。

NXP MCXN947 的思路不太一样：
通信外设走 **LP_FLEXCOMM** 框架——一个硬件块可以配成 SPI 或 I2C 或 UART，开发者自己选。
PWM 有 eFlexPWM 和 CTIMER 两套体系。
还有 FLEXIO（可编程串行协议仿真器）、SCT（状态机定时器）、PLU（片内 CPLD）这些 STM32 没有的东西。

这些差异意味着从 STM32 转过来需要重新理解几个核心概念，下面逐个展开。

找引脚的主要方式不是 CubeMX，而是 SDK 的 `driver_examples/<peripheral>/pin_mux.c`。

### 1.2 术语对照

| 概念 | STM32 | MCXN947 |
|------|-------|---------|
| 引脚复用 | AF (Alternate Function) | Pin Mux (`kPORT_MuxAltX`) |
| 配置引脚 | `GPIO_InitTypeDef` + `HAL_GPIO_Init()` | `port_pin_config_t` + `PORT_SetPinConfig()` |
| SPI | SPI1~4 | LPSPI0~6（通过 FlexComm） |
| I2C | I2C1~4 | LPI2C0~6（通过 FlexComm） |
| UART | USART1~5 | LPUART0~6（通过 FlexComm） |
| CAN | FDCAN1/2 | FLEXCAN0/1 |
| 高级 PWM | TIM1/TIM8 | eFlexPWM0/1 |
| 通用定时器 | TIM2~5 | CTIMER0~4 |
| ADC | ADC1/2 | LPADC0/1 |
| DMA | DMA1/2 | EDMA0/1 |
| 时钟 | RCC | SCG + SYSCON |
| 端口 | GPIOA/B/C... | GPIO0~5 / PORT0~5 |
| 中断 | NVIC + EXTI | NVIC + PINT + WUU |
| 以太网 | ETH_MAC | MCX_ENET |
| SD 卡 | SDMMC | USDHC |
| 外部 Flash | QSPI/OCTOSPI | FLEXSPI |

---

## 2 引脚复用系统

### 2.1 引脚命名

```
PIO0_24   PIO1_10   PIO4_0
 │   │     │   │     │  │
 │   pin号  │   pin号  │  pin号
 PORT(0~5)          PORT
```

- PORT0 → PIO0_0 ~ PIO0_31
- PORT1 → PIO1_0 ~ PIO1_23
- PORT2 → PIO2_0 ~ PIO2_7
- PORT3 → PIO3_0 ~ PIO3_23
- PORT4 → PIO4_0 ~ PIO4_23
- PORT5 → PIO5_0 ~ PIO5_5

### 2.2 一个引脚的多种功能

每个引脚可通过 Mux 值切换功能。SDK 的 pin_mux.c 中 `pin_signal` 字段列出所有可能：

```
pin_signal: PIO1_11/.../FC4_P3/CT2_MAT1/SCT0_IN3/FLEXIO0_D19/.../I3C1_PUR/CAN0_RXD/.../ADC1_A11
```

这根引脚 PIO1_11 可以是：
- FlexComm4_P3 → `kPORT_MuxAlt2`
- CTIMER2_MATCH1 → `kPORT_MuxAlt4`
- FLEXIO0_D19 → `kPORT_MuxAlt6`
- I3C1_PUR → `kPORT_MuxAlt10`
- CAN0_RXD → `kPORT_MuxAlt11`
- ADC1_A11（模拟功能，无需 Mux）

同一时刻只能选一种。

### 2.3 配置引脚的代码

```c
const port_pin_config_t config = {
    kPORT_PullDisable,         /* 上下拉：Disable / PullUp / PullDown */
    kPORT_LowPullResistor,     /* 阻值：Low(~50K) / High(~500K) */
    kPORT_FastSlewRate,        /* 压摆率：Fast / Slow */
    kPORT_PassiveFilterDisable,/* 输入滤波 */
    kPORT_OpenDrainDisable,    /* 开漏：Disable / Enable */
    kPORT_LowDriveStrength,    /* 驱动：Low / High */
    kPORT_MuxAlt2,             /* ★ 复用功能选择 */
    kPORT_InputBufferEnable,   /* 输入缓冲 */
    kPORT_InputNormal,         /* 输入反相 */
    kPORT_UnlockRegister       /* 寄存器锁定 */
};
PORT_SetPinConfig(PORT1, 11U, &config);  /* PORT1 pin 11 */
```

对比 STM32：
```c
// STM32 做法
GPIO_InitTypeDef g = {0};
g.Pin = GPIO_PIN_10;
g.Mode = GPIO_MODE_AF_PP;
g.Pull = GPIO_NOPULL;
g.Speed = GPIO_SPEED_FREQ_HIGH;
g.Alternate = GPIO_AF4_FDCAN1;   // 直接关联到具体外设
HAL_GPIO_Init(GPIOB, &g);

// NXP 做法：Mux 值不直接关联外设名，而是 Alt 编号
// 需要自己查 pin_signal 或 SDK 示例来确定 Alt 几对应你要的功能
```

---

## 3 LP_FLEXCOMM 通信控制器

### 3.1 概念

LP_FLEXCOMM 是 MCXN947 上 SPI、I2C、UART 的统一载体。一个 FlexComm 硬件块内部集成了三套控制器（LPSPI、LPI2C、LPUART），通过 `PSELID` 寄存器选择激活哪一个。

MCXN947 有 7 路：LP_FLEXCOMM0 ~ LP_FLEXCOMM6。

```
              ┌────────────────────────┐
  FCx_P0 ────►│                        │
  FCx_P1 ────►│  LP_FLEXCOMM_x         │
  FCx_P2 ────►│                        │
  FCx_P3 ────►│  内含:                 │
              │    LPSPI 控制器         │
              │    LPI2C 控制器         │
              │    LPUART 控制器        │
              │                        │
              │  PSELID 选择激活哪个    │
              └────────────────────────┘
```

### 3.2 引脚在不同模式下的含义

| 引脚 | SPI 模式 | I2C 模式 | UART 模式 |
|------|---------|---------|----------|
| FCx_P0 | SOUT (= MOSI) | SDA | RX |
| FCx_P1 | SCK (时钟) | SCL | TX |
| FCx_P2 | SIN (= MISO) | (不用) | CTS (可选) |
| FCx_P3 | PCS0 (= CS) | (不用) | RTS (可选) |

### 3.3 模式选择代码

```c
// SDK 定义 (fsl_lpflexcomm.h)
typedef enum {
    LP_FLEXCOMM_PERIPH_NONE,
    LP_FLEXCOMM_PERIPH_LPUART,
    LP_FLEXCOMM_PERIPH_LPSPI,
    LP_FLEXCOMM_PERIPH_LPI2C,
    LP_FLEXCOMM_PERIPH_LPI2CAndLPUART = 7,
} LP_FLEXCOMM_PERIPH_T;

// 使用：初始化时传入
LP_FLEXCOMM_Init(1, LP_FLEXCOMM_PERIPH_LPSPI);  // FC1 → SPI
LP_FLEXCOMM_Init(2, LP_FLEXCOMM_PERIPH_LPI2C);  // FC2 → I2C
LP_FLEXCOMM_Init(4, LP_FLEXCOMM_PERIPH_LPUART); // FC4 → UART
```

实际使用中不会直接调用 `LP_FLEXCOMM_Init`，因为各子驱动（`LPSPI_MasterInit`、`LPI2C_MasterInit`、`LPUART_Init`）内部会自动调用它。

### 3.4 同一 FlexComm 不能同时用两种模式

虽然硬件上可以切换，但 SDK 驱动初始化时会锁定模式。每个 FlexComm 在一个项目里只绑定一种功能。

---

## 4 协议配置完整流程

> 本章是文档的核心：对每种常用协议，记录"从零到能用"的完整过程。

### 4.1 SPI

#### 我想用 SPI，要做什么？

1. 选一个 FlexComm（如 FC1 → LPSPI1）
2. 在 pin_mux.c 中配置 4 个引脚（P0=MOSI, P1=SCK, P2=MISO, P3=CS）
3. 使能 FlexComm 时钟
4. 调用 LPSPI_MasterInit 或 LPSPI_SlaveInit
5. 配置时钟极性/相位、位序、速率

#### SPI 可用的控制器

| 控制器 | FlexComm | 状态 | 说明 |
|--------|----------|------|------|
| LPSPI0 | FC0 | 可用 | 未占用 |
| LPSPI1 | FC1 | 已用 | 项目中已配置 |
| LPSPI2 | FC2 | 需权衡 | FC2 当前配为 I2C，改为 SPI 会丢失 I2C |
| LPSPI3 | FC3 | 可用 | 未占用 |
| LPSPI4 | FC4 | 需权衡 | FC4 当前配为 UART（调试串口） |
| LPSPI5 | FC5 | 可用 | 未占用 |
| LPSPI6 | FC6 | 可用 | 未占用 |

如果 SPI 不够用，还可以用 FLEXIO 模拟 SPI（见 4.8 FLEXIO SPI）。

#### SPI 可用的引脚

每个 FlexComm 的 P0~P3 是固定映射到特定 PIO 引脚的：

| FlexComm | MOSI (P0) | SCK (P1) | MISO (P2) | CS (P3) |
|----------|-----------|----------|-----------|---------|
| FC1 | PIO0_24 (B6) | PIO0_25 (A6) | PIO0_26 (F10) | PIO0_27 (E10) |
| FC2 | PIO4_0 (P1) | PIO4_1 (P2) | PIO4_2 (T1) | PIO4_3 (U1) |

FC0、FC3~FC6 的引脚需查芯片数据手册或 MCUXpresso Config Tools。

#### SPI 引脚配置

Mux 值：`kPORT_MuxAlt2`（FlexComm 功能）

```c
void LPSPI1_InitPins(void) {
    CLOCK_EnableClock(kCLOCK_Port0);
    const port_pin_config_t spi_pin = {
        kPORT_PullDisable, kPORT_LowPullResistor, kPORT_FastSlewRate,
        kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
        kPORT_MuxAlt2,               /* FlexComm SPI */
        kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
    };
    PORT_SetPinConfig(PORT0, 24U, &spi_pin);  /* MOSI */
    PORT_SetPinConfig(PORT0, 25U, &spi_pin);  /* SCK  */
    PORT_SetPinConfig(PORT0, 26U, &spi_pin);  /* MISO */
    PORT_SetPinConfig(PORT0, 27U, &spi_pin);  /* CS   */
}
```

#### SPI 初始化代码

```c
#include "fsl_lpspi.h"

lpspi_master_config_t masterConfig;
LPSPI_MasterGetDefaultConfig(&masterConfig);
masterConfig.baudRate = 500000U;              /* 500kHz */
masterConfig.bitsPerFrame = 8;                /* 8-bit */
masterConfig.cpol = kLPSPI_ClockPolarityActiveHigh;  /* CPOL=0 */
masterConfig.cpha = kLPSPI_ClockPhaseFirstEdge;      /* CPHA=0 → Mode 0 */
masterConfig.direction = kLPSPI_MsbFirst;     /* MSB 优先 */
masterConfig.pcsToSckDelayInNanoSec = 100;
masterConfig.lastSckToPcsDelayInNanoSec = 100;
masterConfig.betweenTransferDelayInNanoSec = 100;
LPSPI_MasterInit(LPSPI1, &masterConfig, CLOCK_GetFreq(kCLOCK_FroHf));  /* 自动调 LP_FLEXCOMM_Init */
```

#### SPI 支持的模式

| 参数 | 可选值 |
|------|--------|
| CPOL | `kLPSPI_ClockPolarityActiveHigh` (0) / `ActiveLow` (1) |
| CPHA | `kLPSPI_ClockPhaseFirstEdge` (0) / `SecondEdge` (1) |
| 位序 | `kLPSPI_MsbFirst` / `kLPSPI_LsbFirst` |
| 位宽 | 8 ~ 4096 bits per frame |
| PCS | PCS0~PCS3（硬件 CS 最多 4 个，但只有 P3 一个引脚，其他需查复用） |
| FIFO | 8 words（收发各 8） |
| DMA | 支持 EDMA 传输 |
| 中断 | 支持中断传输 |

#### SPI 收发示例

```c
/* 阻塞收发 */
lpspi_transfer_t transfer;
uint8_t txBuf[] = {0x9F, 0x00, 0x00, 0x00};  /* 读 JEDEC ID */
uint8_t rxBuf[4] = {0};
transfer.txData = txBuf;
transfer.rxData = rxBuf;
transfer.dataSize = 4;
transfer.configFlags = kLPSPI_MasterPcs0 | kLPSPI_MasterPcsContinuous;
LPSPI_MasterTransferBlocking(LPSPI1, &transfer);
/* rxBuf[1~3] 就是 JEDEC ID */
```

---

### 4.2 I2C

#### 控制器选择

| 控制器 | FlexComm | 状态 | 说明 |
|--------|----------|------|------|
| LPI2C2 | FC2 | 已用 | 项目中配为温度传感器 |
| LPI2C4 | FC4 | 需权衡 | FC4 当前是 UART |
| LPI2C5 | FC5 | 可用 | PIO1_16/PIO1_17 |
| LPI2C1 | FC1 | 需权衡 | FC1 当前是 SPI |

#### 引脚配置

I2C 需要开漏 + 上拉：

```c
void LPI2C2_InitPins(void) {
    CLOCK_EnableClock(kCLOCK_Port4);
    const port_pin_config_t i2c_pin = {
        kPORT_PullUp,                 /* I2C 需要上拉 */
        kPORT_LowPullResistor,
        kPORT_FastSlewRate,
        kPORT_PassiveFilterDisable,
        kPORT_OpenDrainEnable,        /* I2C 必须开漏 */
        kPORT_LowDriveStrength,
        kPORT_MuxAlt2,               /* FlexComm I2C */
        kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
    };
    PORT_SetPinConfig(PORT4, 0U, &i2c_pin);  /* SDA */
    PORT_SetPinConfig(PORT4, 1U, &i2c_pin);  /* SCL */
}
```

#### I2C 初始化

```c
#include "fsl_lpi2c.h"

lpi2c_master_config_t masterConfig;
LPI2C_MasterGetDefaultConfig(&masterConfig);
masterConfig.baudRate_Hz = 100000U;   /* 100kHz 标准模式 */
// masterConfig.baudRate_Hz = 400000U; /* 400kHz 快速模式 */
LPI2C_MasterInit(LPI2C2, &masterConfig, CLOCK_GetFreq(kCLOCK_FroHf));
```

#### I2C 收发

```c
/* 读寄存器：先发寄存器地址，再读数据 */
uint8_t regAddr = 0x00;
uint8_t data;
lpi2c_master_transfer_t xfer;
xfer.slaveAddress = 0x48;        /* 7-bit 地址 */
xfer.direction = kLPI2C_Write;
xfer.subaddress = 0;
xfer.subaddressSize = 0;
xfer.data = &regAddr;
xfer.dataSize = 1;
xfer.flags = kLPI2C_TransferNoStopFlag;
LPI2C_MasterTransferBlocking(LPI2C2, &xfer);

xfer.direction = kLPI2C_Read;
xfer.data = &data;
xfer.dataSize = 1;
xfer.flags = kLPI2C_TransferRepeatedStartFlag;
LPI2C_MasterTransferBlocking(LPI2C2, &xfer);
```

#### I2C 支持的模式

| 模式 | 速率 | 设置 |
|------|------|------|
| 标准模式 | 100 kHz | `baudRate_Hz = 100000` |
| 快速模式 | 400 kHz | `baudRate_Hz = 400000` |
| 快速模式+ | 1 MHz | `baudRate_Hz = 1000000` |
| 高速模式 | 3.4 MHz | 需要额外配置时序寄存器 |

---

### 4.3 UART

#### 控制器选择

LPUART4 (FC4) 已用作调试串口。如需第二路 UART，用 FC0/3/5/6。

#### 引脚配置

```c
/* UART: P0=RX, P1=TX, MuxAlt2 */
const port_pin_config_t uart_pin = {
    kPORT_PullDisable, kPORT_LowPullResistor, kPORT_FastSlewRate,
    kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
    kPORT_MuxAlt2,
    kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
};
PORT_SetPinConfig(PORT1, 8U,  &uart_pin);  /* RX */
PORT_SetPinConfig(PORT1, 9U,  &uart_pin);  /* TX */
```

#### UART 初始化

```c
#include "fsl_lpuart.h"

lpuart_config_t config;
LPUART_GetDefaultConfig(&config);
config.baudRate_Bps = 115200U;
config.parityMode = kLPUART_ParityDisabled;
config.stopBitCount = kLPUART_OneStopBit;
config.dataBitsCount = kLPUART_EightDataBits;
LPUART_Init(LPUART4, &config, CLOCK_GetFreq(kCLOCK_FroHf));
LPUART_EnableTx(LPUART4, true);
LPUART_EnableRx(LPUART4, true);
```

#### UART 收发

```c
/* 发送 */
uint8_t msg[] = "Hello\r\n";
LPUART_WriteBlocking(LPUART4, msg, sizeof(msg) - 1);

/* 接收 */
uint8_t buf;
LPUART_ReadBlocking(LPUART4, &buf, 1);
```

#### UART 支持的模式

| 参数 | 选项 |
|------|------|
| 波特率 | 300 ~ 几 Mbps（取决于时钟源） |
| 数据位 | 7 / 8 / 9 |
| 校验 | 无 / 偶 / 奇 |
| 停止位 | 1 / 2 |
| 流控 | 硬件 RTS/CTS（需配 P2/P3 引脚） |
| DMA | 支持 EDMA |
| 中断 | 支持 |
| 9-bit 模式 | 支持（多机通信） |

---

### 4.4 CAN (FLEXCAN)

#### 控制器选择

CAN 不走 FlexComm，有独立硬件 FLEXCAN0 和 FLEXCAN1。

| 控制器 | TX | RX | Mux |
|--------|----|----|-----|
| FLEXCAN0 | PIO1_10 (C3) | PIO1_11 (D3) | `kPORT_MuxAlt11` |
| FLEXCAN1 | PIO1_6 (B2) 或 PIO1_13 (D1) | PIO1_7 (A2) 或 PIO1_21 (L5) | `kPORT_MuxAlt11` |

> CAN1 和 ENET 共用部分引脚（PIO1_6/7、PIO1_13/20/21），如果用以太网就不能同时用这些 CAN1 引脚。

#### 引脚配置

```c
void FLEXCAN0_InitPins(void) {
    CLOCK_EnableClock(kCLOCK_Port1);
    const port_pin_config_t can_pin = {
        kPORT_PullDisable, kPORT_LowPullResistor, kPORT_FastSlewRate,
        kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
        kPORT_MuxAlt11,              /* CAN 功能 */
        kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
    };
    PORT_SetPinConfig(PORT1, 10U, &can_pin);  /* TXD */
    PORT_SetPinConfig(PORT1, 11U, &can_pin);  /* RXD */
}
```

#### CAN 初始化

```c
#include "fsl_flexcan.h"

flexcan_config_t flexcanConfig;
FLEXCAN_GetDefaultConfig(&flexcanConfig);
flexcanConfig.clkSrc = kFLEXCAN_ClkSrc0;      /* 协议时钟源 */
flexcanConfig.baudRate = 500000U;              /* 500kbps */
flexcanConfig.enableLoopBack = false;
flexcanConfig.enableIndividMask = true;        /* 每个MB独立掩码 */
FLEXCAN_Init(FLEXCAN0, &flexcanConfig, CLOCK_GetFreq(kCLOCK_FroHf));

/* 配置一个接收 Message Buffer */
flexcan_rx_mb_config_t mbConfig;
mbConfig.format = kFLEXCAN_FrameFormatStandard;
mbConfig.id = FLEXCAN_ID_STD(0x123);
mbConfig.type = kFLEXCAN_FrameTypeData;
FLEXCAN_SetRxMbConfig(FLEXCAN0, 0, &mbConfig, true);

/* 配置发送 Message Buffer */
FLEXCAN_SetTxMbConfig(FLEXCAN0, 1, true);
```

#### CAN 发送

```c
flexcan_frame_t frame;
frame.id = FLEXCAN_ID_STD(0x123);
frame.format = kFLEXCAN_FrameFormatStandard;
frame.type = kFLEXCAN_FrameTypeData;
frame.length = 8;
frame.dataWord0 = CAN_WORD0_DATA_BYTE_0(0x01) | CAN_WORD0_DATA_BYTE_1(0x02);
frame.dataWord1 = CAN_WORD1_DATA_BYTE_4(0x03) | CAN_WORD1_DATA_BYTE_5(0x04);
FLEXCAN_WriteTxMb(FLEXCAN0, 1, &frame);
```

#### CAN 支持的模式

| 模式 | 说明 |
|------|------|
| 经典 CAN 2.0 | 标准/扩展帧，最高 1Mbps |
| CAN FD | 数据段最高 10Mbps，`enableFD = true` |
| Loopback | 自发自收（调试用） |
| Listen-only | 只听不发（总线监控） |
| Pretended Networking | 低功耗模式下选择性唤醒 |
| Enhanced Rx FIFO | 最多 12 帧硬件 FIFO |
| 32 个 Message Buffer | 每个独立掩码 |

---

### 4.5 PWM

MCXN947 有三套 PWM 体系，适用场景不同：

| 外设 | 特点 | 适用场景 |
|------|------|---------|
| eFlexPWM | 高级，4子模块×3通道，独立频率 | 电机驱动、开关电源、高精度 PWM |
| CTIMER | 简单，类似 STM32 通用定时器 | LED 调光、蜂鸣器、简单 PWM |
| SCT | 状态机，16事件16状态 | 复杂波形、协议时序、电机换相 |

#### eFlexPWM 控制器选择

| 模块 | 通道示例 | 引脚 | Mux |
|------|---------|------|-----|
| PWM1_A0 | 子模块0 A | PIO2_6 (K2) | `kPORT_MuxAlt5` |
| PWM1_A1 | 子模块1 A | PIO2_4 (K3) | `kPORT_MuxAlt5` |
| PWM1_A2 | 子模块2 A | PIO2_2 (H3) | `kPORT_MuxAlt5` |
| PWM1_B0 | 子模块0 B | PIO2_7 (L2) | `kPORT_MuxAlt5` |

eFlexPWM 结构：每路（PWM0/PWM1）有 4 个子模块，每个子模块有 A/B/X 三通道，每个子模块有独立计数器——可以各有不同频率和相位。

```
PWM1:
┌──────────────────────────────────────────┐
│  SubModule0  SubModule1  SubModule2  SM3 │
│  │A0 B0 X0│  │A1 B1 X1│  │A2 B2 X2│ ... │
│  │独立计数 │  │独立计数 │  │独立计数 │     │
│  └────────┘  └────────┘  └────────┘     │
└──────────────────────────────────────────┘
```

#### eFlexPWM 初始化

```c
#include "fsl_pwm.h"

pwm_config_t pwmConfig;
PWM_GetDefaultConfig(&pwmConfig);
PWM_Init(PWM1, &pwmConfig);

/* 配置子模块0 */
pwm_submodule_config_t subConfig;
subConfig.clockSource = kPWM_BusClock;
subConfig.clockPrescale = kPWM_Prescale_Divide_1;
subConfig.debugMode = kPWM_DebugRun;
subConfig.reloadLogic = kPWM_ReloadPwmFullCycle;
subConfig.reloadSelect = kPWM_LocalReload;
subConfig.faultClear = kPWM_AutoClear;
subConfig.forceTrigger = kPWM_Force_None;
subConfig.enableComplementary = false;  /* 非互补模式 */
subConfig.enableHalfCycleReload = false;
PWM_SetupPwmSubmodule(PWM1, kPWM_Module_0, &subConfig);

/* 配置 PWM 信号：A 通道 */
pwm_signal_param_t pwmSignal;
pwmSignal.pwmChannel = kPWM_PwmA;
pwmSignal.level = kPWM_HighTrue;
pwmSignal.dutyCyclePercent = 50;      /* 50% 占空比 */
pwmSignal.deadtimeValue = 0;
pwmSignal.faultState = kPWM_PwmFaultState0;
pwmSignal.enableComplementary = false;
pwmSignal.enableSecondEdgeOutput = false;

PWM_SetupPwm(PWM1, kPWM_Module_0, &pwmSignal, 1, kPWM_EdgeAligned, 1000);  /* 1kHz */
PWM_UpdatePwmDutycycle(PWM1, kPWM_Module_0, kPWM_PwmA, 30, kPWM_EdgeAligned);  /* 改为30% */
PWM_SetPwmLdok(PWM1, kPWM_Module_0, true);  /* 锁定更新 */
PWM_StartTimer(PWM1, kPWM_Module_0);
```

#### CTIMER PWM（简单 PWM）

```c
#include "fsl_ctimer.h"

ctimer_config_t config;
CTIMER_GetDefaultConfig(&config);
CTIMER_Init(CTIMER0, &config);

ctimer_match_config_t matchConfig;
matchConfig.matchChannel = 0;                /* MAT0 */
matchConfig.enableCounterReset = true;       /* 周期复位 */
matchConfig.enableCounterStop = false;
matchConfig.matchValue = CLOCK_GetFreq(kCLOCK_BusClk) / 1000;  /* 1kHz */
matchConfig.outControl = kCTIMER_Output_Toggle;
matchConfig.outPinInitState = false;
matchConfig.enableInterrupt = false;
CTIMER_SetupMatch(CTIMER0, kCTIMER_Match_0, &matchConfig);
CTIMER_StartTimer(CTIMER0);
```

CTIMER MATCH 引脚：

| 信号 | 引脚 | Mux |
|------|------|-----|
| CT0_MAT0 | PIO0_10 (B12) | `kPORT_MuxAlt4` |
| CT4_MAT0 | PIO3_2 (D15) | `kPORT_MuxAlt4` |
| CT4_MAT1 | PIO3_3 (D16) | `kPORT_MuxAlt4` |

#### SCT PWM（状态机 PWM）

SCT 有 16 个事件、16 个状态、10 个输出。可以生成任意复杂波形。驱动在 `drivers/sctimer/fsl_sctimer.h`，示例在 `driver_examples/sctimer/`。

适合：非对称 PWM、多路错相 PWM、带死区的互补 PWM（硬件状态机自动管理，不需要中断）。

---

### 4.6 ADC (LPADC)

#### 控制器选择

ADC0 和 ADC1 各有独立的通道和 FIFO，可以同时使用。

#### ADC 引脚

ADC 引脚是模拟功能，不需要 Mux 配置，只需禁用数字输入缓冲。

| ADC 通道 | 引脚 | 封装脚 |
|---------|------|--------|
| ADC0_A2 | PIO4_23 | U12 |

pin_signal 中标注了 `ADC0_Ax` 或 `ADC1_Ax` 的引脚都能用。

#### ADC 引脚配置

```c
const port_pin_config_t adc_pin = {
    kPORT_PullDisable, kPORT_LowPullResistor, kPORT_FastSlewRate,
    kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
    kPORT_MuxAlt0,              /* GPIO 模式 */
    kPORT_InputBufferDisable,   /* ★ 禁用数字缓冲，让模拟信号进来 */
    kPORT_InputNormal, kPORT_UnlockRegister
};
PORT_SetPinConfig(PORT4, 23U, &adc_pin);
```

#### ADC 初始化与读取

```c
#include "fsl_lpadc.h"

lpadc_config_t adcConfig;
LPADC_GetDefaultConfig(&adcConfig);
adcConfig.enableAnalogCompare = false;
LPADC_Init(ADC0, &adcConfig);

/* 校准 */
LPADC_DoAutoCalibration(ADC0);

/* 触发一次转换 */
lpadc_conv_command_config_t cmdConfig;
LPADC_GetDefaultConvCommandConfig(&cmdConfig);
cmdConfig.sampleChannelMode = kLPADC_SampleChannelSingleEndSideA;
cmdConfig.channelNumber = 2;              /* A2 通道 */
LPADC_SetConvCommandConfig(ADC0, 0, &cmdConfig);

lpadc_conv_trigger_config_t trigConfig;
LPADC_GetDefaultConvTriggerConfig(&trigConfig);
trigConfig.targetCommandId = 0;
LPADC_SetConvTriggerConfig(ADC0, 0, &trigConfig);

LPADC_DoSoftwareTrigger(ADC0, 1 << 0);

lpadc_conv_result_t result;
LPADC_GetConvResult(ADC0, &result, 0);
/* result.convValue 就是 ADC 值（12-bit 有效） */
```

---

### 4.7 I3C

I3C 是 I2C 的升级版，向下兼容 I2C 设备。MCXN947 有 I3C0 和 I3C1 两个控制器。I3C 不走 FlexComm，有独立硬件。

引脚 Mux 值：`kPORT_MuxAlt10`

| 功能 | 引脚 |
|------|------|
| I3C1_SDA | PIO1_16 |
| I3C1_SCL | PIO1_17 |
| I3C1_PUR | PIO1_11 |

SDK 示例在 `driver_examples/i3c/`。

---

### 4.8 FLEXIO SPI

当 FlexComm 的 SPI 不够用（或需要的引脚被占用），可以用 FLEXIO 模拟 SPI。SDK 提供了完整驱动。

```c
/* FLEXIO SPI 引脚示例 */
/* MOSI = FLEXIO0_D0 (PIO0_8), MuxAlt6 */
/* SCK  = FLEXIO0_D4 (另一个引脚) */
/* MISO = FLEXIO0_D1 */
/* CS   = GPIO 手动控制 */
```

SDK 示例：`driver_examples/flexio/spi/`

---

### 4.9 SAI（音频 I2S）

SAI0 和 SAI1 独立于 FlexComm，用于音频数据传输。

| 功能 | SAI1 引脚 |
|------|----------|
| MCLK | PIO1_21 (L5) |
| TX_FS | PIO3_17 (K15) |
| TX_BCLK | PIO3_16 (J15) |
| TXD0 | PIO3_20 (M17) |
| RXD0 | PIO3_21 (L16) |

SDK 示例：`driver_examples/sai/`

---

## 5 控制器选择与引脚权衡策略

### 5.1 FlexComm 分配原则

MCXN947 只有 7 路 FlexComm，用完就没了。分配时需要考虑：

1. **UART 优先级最高**（调试串口通常固定在 FC4，因为 FRDM 板上 PIO1_8/9 接了 USB 转串口芯片）
2. **I2C/SPI 按需求量分配**，不要把所有高速协议都挤在一起
3. **注意引脚冲突**：同一 FlexComm 的 4 个引脚（P0~P3）在同一个 PORT 上，可能和其他功能冲突

### 5.2 引脚冲突分析

PIO1 端口是冲突高发区——CAN0、CAN1、ENET、I3C、FlexComm4/5 都在 PORT1：

```
PIO1_5  → ENET_TXEN
PIO1_6  → ENET_TXD0 / CAN1_TXD / FC3_P6
PIO1_7  → ENET_TXD1 / CAN1_RXD / FC5_P3
PIO1_8  → FC4_P0 (UART RX, 调试串口)
PIO1_9  → FC4_P1 (UART TX, 调试串口)
PIO1_10 → CAN0_TXD / FC4_P2 / CT2_MAT0
PIO1_11 → CAN0_RXD / FC4_P3 / I3C1_PUR
PIO1_13 → ENET_RXDV / CAN1_TXD
PIO1_14 → ENET_RXD0
PIO1_15 → ENET_RXD1
PIO1_16 → I3C1_SDA / FC5_P0
PIO1_17 → I3C1_SCL / FC5_P1
PIO1_20 → ENET_MDC / CAN1_TXD
PIO1_21 → ENET_MDIO / CAN1_RXD / SAI1_MCLK
```

如果同时用 CAN0 + ENET + I3C，引脚能勉强排开。但如果还要加 CAN1，就和 ENET 冲突了——必须二选一。

### 5.3 方案选型参考

| 需求组合 | 可行性 | 说明 |
|---------|--------|------|
| UART + SPI + I2C | ✅ 无冲突 | FC4=UART, FC1=SPI, FC2=I2C |
| 2x SPI + 1x I2C + UART | ✅ | FC1=SPI, FC3=SPI, FC2=I2C, FC4=UART |
| CAN0 + SPI + I2C + UART | ✅ | CAN0 用独立引脚，FlexComm 不受影响 |
| CAN0 + CAN1 + SPI + UART | ⚠️ | CAN1 的默认引脚和 ENET 冲突，不用 ENET 就行 |
| ENET + CAN0 + SPI + I2C + UART | ✅ | CAN0 独立引脚不冲突 |
| ENET + CAN0 + CAN1 | ❌ | CAN1 和 ENET 引脚冲突 |
| 3x SPI | ✅ | FC1 + FC3 + FC5 做 SPI，或用 FLEXIO 补充 |
| 音频 I2S + SPI + UART | ✅ | SAI 独立引脚，不和 FlexComm 冲突 |

---

## 6 全部外设清单与引脚速查

### 6.1 通信类

| 外设 | 数量 | 对应 STM32 | Mux | SDK 示例目录 |
|------|------|-----------|-----|-------------|
| LPSPI (via FC) | 7路 | SPI1~4 | Alt2 | `lpspi/` |
| LPI2C (via FC) | 7路 | I2C1~4 | Alt2 | `lpi2c/` |
| LPUART (via FC) | 7路 | USART1~5 | Alt2 | `lpuart/` |
| FLEXCAN | 2路 | FDCAN1/2 | Alt11 | `flexcan/` |
| I3C | 2路 | (仅H5/H7) | Alt10 | `i3c/` |
| FLEXIO | 1路(32pin) | 无 | Alt6 | `flexio/` |
| SAI (I2S) | 2路 | SAI | 专用 | `sai/` |
| EMVSIM | 2路 | 无 | 专用 | `smartcard/` |
| FLEXSPI | 1路 | QSPI | 专用 | `flexspi/` |

### 6.2 定时器/PWM 类

| 外设 | 数量 | 对应 STM32 | Mux | SDK 示例目录 |
|------|------|-----------|-----|-------------|
| eFlexPWM | 2路×4子模块×3通道 | TIM1/TIM8 | Alt5 | `pwm/` |
| CTIMER | 5路 | TIM2~5 | Alt4(输出) | `ctimer/` |
| SCT | 1路(16事件) | 无 | 专用 | `sctimer/` |
| LPTMR | 2路 | LPTIM | 专用 | `lptmr/` |
| MRT | 1路(4通道) | 无 | 无引脚 | `mrt/` |
| OSTIMER | 1路 | RTC_WKUP | 无引脚 | `ostimer/` |
| UTICK | 1路 | 无 | 无引脚 | `utick/` |

### 6.3 模拟类

| 外设 | 数量 | 对应 STM32 | SDK 示例目录 |
|------|------|-----------|-------------|
| LPADC | 2路 | ADC1/2 | `lpadc/` |
| LPDAC | 2路 | DAC1/2 | `dac/` |
| HPDAC | 1路 | 无 | `dac14/` |
| LPCMP | 3路 | COMP | `lpcmp/` |
| OPAMP | 3路 | STM32G4 OPAMP | `opamp/` |
| VREF | 1路 | VREFBUF | `vref_1/` |
| TSI | 1路 | TSC | `tsi_v6/` |

### 6.4 总线/存储类

| 外设 | 数量 | 对应 STM32 | SDK 示例目录 |
|------|------|-----------|-------------|
| MCX_ENET | 1路 | ETH_MAC | `enet/` |
| USDHC | 1路 | SDMMC | `sdmmc_examples/` |
| EDMA | 2路 | DMA1/2 | `edma3/` |
| FLEXSPI | 1路 | OCTOSPI | `flexspi/` |
| CRC | 1路 | CRC | `crc/` |

### 6.5 安全/系统类

| 外设 | 数量 | 对应 STM32 | SDK 示例目录 |
|------|------|-----------|-------------|
| POWERQUAD | 1路 | 无 | `powerquad/` |
| PLU | 1路 | 无 | `plu/` |
| PUF | 4路 | 无 | `puf_v3/` |
| TRDC | 1路 | GTZC | `trdc/` |
| WWDT | 2路 | IWDG/WWDG | `wwdt/` |
| RTC | 1路 | RTC | `irtc/` |
| QDC | 2路 | TIM编码器模式 | `qdc/` |
| PDM | 1路 | 无 | `pdm/` |

### 6.6 引脚速查表

**SPI (LPSPI)**:

| FlexComm | MOSI (P0) | SCK (P1) | MISO (P2) | CS (P3) |
|----------|-----------|----------|-----------|---------|
| FC1 | PIO0_24 (B6) | PIO0_25 (A6) | PIO0_26 (F10) | PIO0_27 (E10) |
| FC2 | PIO4_0 (P1) | PIO4_1 (P2) | PIO4_2 (T1) | PIO4_3 (U1) |

**CAN (FLEXCAN)**:

| CAN | TX | RX | Mux |
|-----|----|----|-----|
| CAN0 | PIO1_10 (C3) | PIO1_11 (D3) | Alt11 |
| CAN1 | PIO1_6 (B2) | PIO1_7 (A2) | Alt11 |

**PWM (eFlexPWM)**:

| 通道 | 引脚 | Mux |
|------|------|-----|
| PWM1_A0 | PIO2_6 (K2) | Alt5 |
| PWM1_A1 | PIO2_4 (K3) | Alt5 |
| PWM1_A2 | PIO2_2 (H3) | Alt5 |
| PWM1_B0 | PIO2_7 (L2) | Alt5 |

**CTIMER**:

| 信号 | 引脚 | Mux |
|------|------|-----|
| CT0_MAT0 | PIO0_10 (B12) | Alt4 |
| CT4_MAT0 | PIO3_2 (D15) | Alt4 |

**ENET**:

| 功能 | 引脚 |
|------|------|
| TXD0/TXD1/TXEN | PIO1_6 / PIO1_7 / PIO1_5 |
| RXDV/RXD0/RXD1 | PIO1_13 / PIO1_14 / PIO1_15 |
| MDC/MDIO | PIO1_20 / PIO1_21 |

---

## 7 找引脚的方法

### 方法一：SDK driver_examples（最可靠）

路径：SDK 根目录下 `examples/_boards/frdmmcxn947/driver_examples/<外设名>/pin_mux.c`

全部目录（55+）：

```
cdog  crc  ctimer  dac  dac14  edma3  enet  erm  evtg  ewm
flash  flexcan  flexio  flexspi  freqme  gdet  gpio  i3c  intm
irtc  itrc  lpadc  lpcmp  lpflexcomm  lpi2c  lpspi  lptmr  lpuart
mailbox  mrt  npx  opamp  ostimer  pdm  pint  plu  powerquad
puf_v3  pwm  qdc  romapi  sai  sctimer  sema42  sinc  smartcard
syspm  tdet  trdc  tsi_v6  utick  vref_1  wwdt
```

步骤：
1. 找到你要的外设目录
2. 打开 `pin_mux.c`
3. 看 YAML 注释中的 `pin_signal` 和 C 代码中的 `kPORT_MuxAltX`
4. 直接复制引脚配置

### 方法二：读 pin_signal 字段

`pin_signal` 中斜杠分隔的功能列表，大致按 Mux 值递增排列。

### 方法三：MCUXpresso Config Tools

类似 STM32CubeMX，图形化选择引脚，自动生成 `pin_mux.c`。

### 方法四：芯片数据手册

Datasheet 的 "Pin multiplexing" 章节有完整引脚复用表。Reference Manual 有各外设章节的寄存器说明。

---

## 8 Mux 值速查

| kPORT_Mux 值 | 典型功能 | 典型信号 |
|-------------|---------|---------|
| Alt0 | GPIO | PIOx_y |
| Alt2 | **FlexComm** | FCx_P0~P3 |
| Alt4 | **CTIMER** | CTx_MAT, CT_INP |
| Alt5 | **eFlexPWM** | PWMx_Ay, PWMx_By, PWMx_Xy |
| Alt6 | **FLEXIO** | FLEXIO0_D0~D31 |
| Alt10 | **I3C** | I3Cx_SDA, I3Cx_SCL, I3Cx_PUR |
| Alt11 | **CAN** | CANx_TXD, CANx_RXD |

> 上表是典型映射，不是绝对规则。具体引脚的 Mux 值以 pin_signal 字段或芯片数据手册为准。

---

## 9 pin_mux.c 编写模板

### 9.1 引脚配置模板

```c
/* SPI / CAN / PWM 等推挽输出 */
const port_pin_config_t push_pull = {
    kPORT_PullDisable, kPORT_LowPullResistor, kPORT_FastSlewRate,
    kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
    kPORT_MuxAltX, kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
};

/* I2C 开漏上拉 */
const port_pin_config_t i2c_pin = {
    kPORT_PullUp, kPORT_LowPullResistor, kPORT_FastSlewRate,
    kPORT_PassiveFilterDisable, kPORT_OpenDrainEnable, kPORT_LowDriveStrength,
    kPORT_MuxAlt2, kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
};

/* ADC 模拟输入 */
const port_pin_config_t adc_pin = {
    kPORT_PullDisable, kPORT_LowPullResistor, kPORT_FastSlewRate,
    kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
    kPORT_MuxAlt0, kPORT_InputBufferDisable, kPORT_InputNormal, kPORT_UnlockRegister
};

/* GPIO 输出 */
const port_pin_config_t gpio_out = {
    kPORT_PullDisable, kPORT_LowPullResistor, kPORT_FastSlewRate,
    kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
    kPORT_MuxAlt0, kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
};

/* GPIO 输入（带上拉） */
const port_pin_config_t gpio_in_pu = {
    kPORT_PullUp, kPORT_LowPullResistor, kPORT_FastSlewRate,
    kPORT_PassiveFilterDisable, kPORT_OpenDrainDisable, kPORT_LowDriveStrength,
    kPORT_MuxAlt0, kPORT_InputBufferEnable, kPORT_InputNormal, kPORT_UnlockRegister
};
```

### 9.2 添加新外设的步骤

```
1. 确定外设（如 FLEXCAN0）
2. 去 SDK driver_examples 找目录
3. 打开 pin_mux.c 查引脚和 Mux 值
4. 在自己项目的 pin_mux.c 增加 Xxx_InitPins() 函数
5. 在 BOARD_InitBootPins() 中调用
6. 在 pin_mux.h 增加函数声明
7. 参考同目录的 app.c / main.c 看外设初始化代码
```

---

## 附录

### A. SDK 关键文件路径（相对 SDK 根目录）

| 内容 | 路径 |
|------|------|
| 芯片特性 | `devices/MCX/MCXN/MCXN947/MCXN947_cm33_core0_features.h` |
| 芯片寄存器 | `devices/MCX/MCXN/MCXN947/MCXN947_cm33_core0.h` |
| 驱动 | `drivers/<外设>/fsl_<外设>.h` 和 `.c` |
| 外设示例 | `examples/_boards/frdmmcxn947/driver_examples/<外设>/` |
| FreeRTOS 示例 | `examples/_boards/frdmmcxn947/freertos_examples/` |
| FlexComm 驱动 | `drivers/lpflexcomm/` |
| LPSPI 驱动 | `drivers/lpflexcomm/lpspi/fsl_lpspi.h` |
| FlexCAN 驱动 | `drivers/flexcan/fsl_flexcan.h` |
| PWM 驱动 | `drivers/pwm/fsl_pwm.h` |
| CTIMER 驱动 | `drivers/ctimer/fsl_ctimer.h` |
| LPADC 驱动 | `drivers/lpadc/fsl_lpadc.h` |
| PORT 驱动 | `drivers/port/fsl_port.h` |
| GPIO 驱动 | `drivers/gpio/fsl_gpio.h` |

### B. STM32 → NXP 操作对照

| 想做什么 | STM32 | NXP |
|---------|-------|-----|
| 找引脚 | CubeMX → 外设 → 看引脚 | `driver_examples/<periph>/pin_mux.c` |
| 配引脚 | `HAL_GPIO_Init()` | `PORT_SetPinConfig()` |
| 设 Mux | `GPIO_AF4_FDCAN1` | `kPORT_MuxAlt11` |
| 开时钟 | `__HAL_RCC_GPIOx_CLK_ENABLE()` | `CLOCK_EnableClock(kCLOCK_Port1)` |
| 初始化 SPI | `HAL_SPI_Init()` | `LPSPI_MasterInit()` |
| 初始化 I2C | `HAL_I2C_Init()` | `LPI2C_MasterInit()` |
| 初始化 CAN | `HAL_FDCAN_Init()` | `FLEXCAN_Init()` |
| 初始化 PWM | `HAL_TIM_PWM_Start()` | `PWM_StartTimer()` + `PWM_UpdatePwmDutycycle()` |
| 初始化 ADC | `HAL_ADC_Start()` | `LPADC_DoSoftwareTrigger()` |

### C. 这些信息的官方出处

| 要查什么 | 去哪里找 | 具体文件/章节 |
|---------|---------|-------------|
| 芯片有多少路某外设 | SDK `*_features.h` 文件 | 搜 `FSL_FEATURE_SOC_*_COUNT` 宏 |
| 某个外设的驱动 API | `drivers/<periph>/fsl_<periph>.h` | 看 typedef enum 和函数声明 |
| 某个外设可用的引脚 | SDK `driver_examples/<periph>/pin_mux.c` | 看 YAML 注释里的 pin_signal |
| 某引脚的所有复用功能 | 同上 pin_mux.c 的 pin_signal 字段 | 斜杠分隔的功能列表 |
| Mux 值对应什么功能 | 芯片 Datasheet 的 Pin Multiplexing 表 | 每个引脚的 ALT0~ALT11 列 |
| 外设寄存器详细定义 | Reference Manual 对应章节 | 外设名 + Register Description |
| 完整外设初始化示例 | `driver_examples/<periph>/` 下的 `main.c` 或 `app.c` | 包含 Init → Config → Transfer 完整流程 |
| 时钟配置 | Reference Manual 的 SCG/SYSCON 章节 | 时钟源选择、分频器配置 |

### D. 这套方法对其他 NXP 芯片的适用性

本篇以 MCXN947 为例，但方法论适用于 NXP 其他使用 MCUXpresso SDK 的芯片：

| NXP 系列 | 是否有 FlexComm | 是否有 SCT | 是否有 FLEXIO | SDK 框架相同 |
|---------|---------------|----------|-------------|------------|
| MCXN (如 MCXN947) | ✅ LP_FLEXCOMM | ✅ | ✅ | ✅ |
| LPC55xx | ✅ FlexComm (非LP) | ✅ | ✅ | ✅ |
| Kinetis K/KL/KW | ❌ 独立外设 | ❌ | ❌ | ✅ (驱动 API 类似) |
| i.MX RT (如 RT1062) | ✅ FlexComm (LPSPI等) | ❌ | ✅ | ✅ |
| LPC54xxx | ✅ FlexComm | ✅ | ✅ | ✅ |

关键共通点：
- 都用 `fsl_<periph>.h` / `.c` 驱动命名
- 都有 `driver_examples/` 目录结构
- 都有 `pin_mux.c` 引脚配置文件
- 都有 `*_features.h` 芯片特性定义
- 都有 `PORT_SetPinConfig()` 或等效的引脚配置 API

不同点主要在 FlexComm 的有无——没有 FlexComm 的芯片（如 Kinetis），SPI/I2C/UART 是独立外设，用法更接近 STM32。
