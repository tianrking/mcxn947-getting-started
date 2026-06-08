# SPI Demo 详细说明

## 这个 Demo 测试什么

`spi` demo 使用 LPSPI1 主机模式向外部 SPI 设备发送 JEDEC ID 命令 `0x9F`，并打印收到的数据。

它重点学习：

- LPSPI 主机如何初始化。
- SPI transfer 如何同时发送和接收。
- FreeRTOS wrapper `LPSPI_RTOS_Init()` / `LPSPI_RTOS_Transfer()` 如何使用。
- SPI 模式、片选、速率和引脚连接如何影响结果。

注意：这个 demo 使用外部扩展口 LPSPI1，不是板载 W25Q64 QSPI Flash。板载 W25Q64 请看 `flexspi_w25q64`。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_SPI
```

然后重新编译、烧录。

## 硬件连接

使用外部扩展接口上的 LPSPI1：

| SPI 信号 | MCU 功能 | 板卡位置 |
| --- | --- | --- |
| SOUT / MOSI | `FC1_P0` | `J2-8` |
| SCK | `FC1_P1` | `J2-12` |
| SIN / MISO | `FC1_P2` | `J2-10` |
| PCS0 / CS | `FC1_P3` | `J2-6` |

需要外接 SPI 从设备，例如 SPI Flash。

## 本 Demo 涉及的工程文件

- `src/demos/spi/spi_demo.c`
  - LPSPI1 初始化、JEDEC ID 命令发送。
- `board/cm33_core0/pin_mux.c`
  - `LPSPI1_InitPins()` 配置 `FC1_P0~FC1_P3`。
- `board/cm33_core0/hardware_init.c`
  - 配置 FLEXCOMM1 clock。
- `board/cm33_core0/app.h`
  - 定义 LPSPI1 base、PCS 和 clock。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.lpflexcomm_lpspi_freertos=y
```

说明：

- `lpflexcomm_lpspi_freertos`：提供 RTOS 版 LPSPI API，并带入底层 LPSPI driver。
- FreeRTOS：RTOS wrapper 需要 mutex/semaphore。

## Pin Mux 配置

在 `pin_mux.c`：

```c
void LPSPI1_InitPins(void)
{
    CLOCK_EnableClock(kCLOCK_Port0);
    PORT_SetPinConfig(PORT0, 24U, &spi_pin_config);
    PORT_SetPinConfig(PORT0, 25U, &spi_pin_config);
    PORT_SetPinConfig(PORT0, 26U, &spi_pin_config);
    PORT_SetPinConfig(PORT0, 27U, &spi_pin_config);
}
```

关键配置：

- mux 使用 `kPORT_MuxAlt2`，对应 FC1 功能。
- open drain disable，SPI 是推挽信号。
- input buffer enable，MISO 需要输入。

## Clock 配置

在 `hardware_init.c`：

```c
CLOCK_SetClkDiv(kCLOCK_DivFlexcom1Clk, 1u);
CLOCK_AttachClk(kFRO12M_to_FLEXCOMM1);
```

在 `app.h`：

```c
#define APP_SPI_BASE             LPSPI1
#define APP_SPI_CLOCK_FREQ       (CLOCK_GetLPFlexCommClkFreq(1U))
#define APP_SPI_PCS_FOR_INIT     kLPSPI_Pcs0
#define APP_SPI_PCS_FOR_TRANSFER kLPSPI_MasterPcs0
```

## 关键 API

### `LPSPI_MasterGetDefaultConfig(&config)`

获取 SPI 主机默认配置。

本 demo 设置：

```c
config.baudRate = 500000U;
config.bitsPerFrame = 8U;
config.whichPcs = APP_SPI_PCS_FOR_INIT;
config.pcsActiveHighOrLow = kLPSPI_PcsActiveLow;
```

### `LPSPI_RTOS_Init(&handle, base, &config, clock)`

初始化 LPSPI1 和 RTOS wrapper。

### `LPSPI_RTOS_Transfer(&handle, &transfer)`

执行 SPI 全双工传输。

JEDEC ID 命令：

```c
tx = {0x9F, 0x00, 0x00, 0x00}
```

发送第一个字节命令后，从设备通常在后续字节返回：

```text
Manufacturer ID, Memory Type, Capacity
```

## 测试方法

1. 外接 SPI 从设备。
2. 确认 MOSI/MISO/SCK/CS/GND 连接正确。
3. 打开串口，`115200 8N1`。
4. 烧录并复位。

## 预期现象

如果外接 SPI Flash 支持 `0x9F`：

```text
SPI JEDEC ID rx: 0x00 0xef 0x40 0x17
```

第一个字节可能是命令阶段同时读回的无效值，后面三个字节是 ID。

如果没接设备，通常可能读到：

```text
0xff 0xff 0xff 0xff
```

或：

```text
0x00 0x00 0x00 0x00
```

## 可自定义项

- 修改 SPI 速率：

```c
#define SPI_DEMO_BAUDRATE_HZ (1000000U)
```

- 修改 SPI 模式：
  - `config.cpol`
  - `config.cpha`

- 修改片选：
  - 改 `APP_SPI_PCS_FOR_INIT`
  - 改 `APP_SPI_PCS_FOR_TRANSFER`
  - pin mux 也要对应修改。

## 常见问题

- 一直读 `0xff`：MISO 上拉、设备未响应或 CS 没选中。
- 一直读 `0x00`：MISO 被拉低、接线错误或设备未供电。
- ID 不对：检查 SPI mode、速率、片选极性。
- 板载 W25Q64 不能用这个 demo，因为它接在 FlexSPI/QSPI，不接 LPSPI1。
