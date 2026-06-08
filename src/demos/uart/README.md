# UART Demo 详细说明

## 这个 Demo 测试什么

`uart` demo 用来验证调试串口 LPUART 的基础发送和接收。

它重点学习：

- 调试串口已经在 `BOARD_InitHardware()` 中初始化。
- 如何使用 `LPUART_WriteBlocking()` 发送数据。
- 如何使用 `LPUART_GetStatusFlags()` 判断是否有接收数据。
- 如何使用 `LPUART_ReadByte()` 读取收到的字节。

这个 demo 只是基础收发，不做命令解析。需要命令交互请使用 `uart_command`。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_UART
```

然后重新编译、烧录。

## 硬件连接

使用板载调试串口：

| 项目 | 配置 |
| --- | --- |
| UART | LPUART4 / board debug UART |
| 波特率 | `115200` |
| 数据位 | `8` |
| 校验 | None |
| 停止位 | `1` |

`app.h` 中：

```c
#define APP_UART_BASE     ((LPUART_Type *)BOARD_DEBUG_UART_BASEADDR)
#define APP_UART_CLK_FREQ CLOCK_GetLPFlexCommClkFreq(BOARD_DEBUG_UART_INSTANCE)
```

## 本 Demo 涉及的工程文件

- `src/demos/uart/uart_demo.c`
  - 周期发送字符串，轮询读取 RX。
- `board/cm33_core0/hardware_init.c`
  - 配置 FLEXCOMM4/debug UART clock 并初始化 debug console。
- `board/cm33_core0/app.h`
  - 定义 `APP_UART_BASE`。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.lpflexcomm_lpuart=y
```

说明：

- `driver.lpflexcomm_lpuart`：提供 `fsl_lpuart.h` 和 LPUART driver。
- FreeRTOS：提供周期任务。

## Pin Mux 和 Clock

debug UART 的 pin mux 通常来自板级 SDK 配置。当前工程在 `BOARD_InitHardware()` 中配置时钟：

```c
CLOCK_SetClkDiv(kCLOCK_DivFlexcom4Clk, 1u);
CLOCK_AttachClk(BOARD_DEBUG_UART_CLK_ATTACH);
BOARD_InitDebugConsole();
```

`BOARD_InitDebugConsole()` 会完成 debug console 初始化，使 `PRINTF` 可用。

## 关键 API

### `LPUART_WriteBlocking(base, data, length)`

阻塞发送数据。

本 demo 每秒发送：

```c
const char message[] = "UART TX via LPUART_WriteBlocking\r\n";
LPUART_WriteBlocking(APP_UART_BASE, (const uint8_t *)message, strlen(message));
```

适合简单日志、小数据量发送。

### `LPUART_GetStatusFlags(base)`

读取 UART 状态 flag。

本 demo用：

```c
LPUART_GetStatusFlags(APP_UART_BASE) & kLPUART_RxDataRegFullFlag
```

判断 RX data register 是否有数据可读。

### `LPUART_ReadByte(base)`

读取一个收到的字节。调用前应确认 RX flag 已经置位。

## 测试方法

1. 打开串口工具，选择开发板 COM 口。
2. 设置 `115200 8N1`。
3. 烧录并复位。
4. 在串口工具里发送任意字符。

## 预期现象

程序每秒发送：

```text
UART TX via LPUART_WriteBlocking
```

收到字符后打印：

```text
UART RX: 0x41 'A'
```

不可打印字符会显示为 `.`。

## 可自定义项

- 修改发送周期：

```c
vTaskDelay(pdMS_TO_TICKS(1000));
```

- 改成阻塞接收：
  - 使用 `LPUART_ReadBlocking()`。

- 改成中断/DMA：
  - 使用 `LPUART_TransferCreateHandle()`。
  - 使用 non-blocking transfer API。

## 常见问题

- 发送中文或多字节字符时，一个汉字会被拆成多个字节打印。
- 如果串口工具没有换行显示，确认是否启用了 CR/LF 显示。
- 如果要命令解析、控制 LED，请切到 `APP_DEMO_UART_COMMAND`。
