# UART Command Demo 详细说明

## 这个 Demo 测试什么

`uart_command` demo 是一个串口命令路由示例。它通过调试串口接收一行文本命令，解析参数，然后执行对应动作并回复。

当前命令可以真实控制板载 D2 RGB LED，所以它同时验证：

- LPUART 阻塞接收。
- 文本行缓冲。
- 命令解析和路由。
- GPIO 控制 RGB LED。
- Ctrl-C 清空输入。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_UART_COMMAND
```

然后重新编译、烧录。

当前根工程默认就是这个 demo。

## 硬件连接

调试串口：

| 项目 | 配置 |
| --- | --- |
| UART | LPUART4 / debug console |
| 参数 | `115200 8N1` |

D2 RGB LED：

| 颜色 | MCU 引脚 | GPIO |
| --- | --- | --- |
| Red | `P0_10` | `GPIO0` pin `10` |
| Green | `P0_27` | `GPIO0` pin `27` |
| Blue | `P1_2` | `GPIO1` pin `2` |

RGB LED 低电平有效，但命令里的 `on` / `1` 表示逻辑点亮，代码内部会转换成实际电平。

## 本 Demo 涉及的工程文件

- `src/demos/uart_command/uart_command_demo.c`
  - 行接收、命令表、命令处理、RGB LED 控制。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitRgbLedPins()` 配置 RGB LED 为 GPIO。
- `board/cm33_core0/hardware_init.c`
  - 初始化 debug UART clock 和 debug console。
- `board/cm33_core0/app.h`
  - 定义 `APP_UART_BASE`。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.gpio=y
CONFIG_MCUX_COMPONENT_driver.lpflexcomm_lpuart=y
```

说明：

- `driver.lpflexcomm_lpuart`：串口收发。
- `driver.gpio`：RGB LED 控制。
- FreeRTOS：命令任务、`testled` 延时、reboot 前短延时。

## Pin Mux 和 Clock

RGB LED pin mux：

```c
APP_InitRgbLedPins();
```

debug UART clock：

```c
CLOCK_SetClkDiv(kCLOCK_DivFlexcom4Clk, 1u);
CLOCK_AttachClk(BOARD_DEBUG_UART_CLK_ATTACH);
BOARD_InitDebugConsole();
```

## 关键 API

### `LPUART_ReadBlocking(APP_UART_BASE, &ch, 1U)`

阻塞读取 1 个字节。

当前 demo 使用阻塞读是为了避免之前轮询太慢导致丢字节、命令拼接异常的问题。

### `LPUART_WriteBlocking(...)`

用于 prompt 和部分字符串发送。

### `PRINTF(...)`

用于命令结果打印。

### `GPIO_PinWrite(...)`

控制 RGB LED 三个通道：

```c
GPIO_PinWrite(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN,
              s_redOn ? LOGIC_LED_ON : LOGIC_LED_OFF);
```

### `NVIC_SystemReset()`

`reboot` 命令会调用它复位 MCU。

## 命令表

```text
help
ping
echo <text>
led <red|green|blue|all> <on|off|toggle>
red <on|off|toggle>
green <on|off|toggle>
blue <on|off|toggle>
rgb <0|1> <0|1> <0|1>
color <red|green|blue|yellow|cyan|magenta|purple|white|off>
testled
status
reboot
```

## 命令解析流程

1. `LPUART_ReadBlocking()` 每次读取一个字符。
2. 普通可打印字符放入 `line[]`。
3. 收到 `\r` 或 `\n` 后，把当前行结尾补 `\0`。
4. `to_lower_ascii()` 把命令变小写。
5. `split_args()` 用空格和 tab 切分参数。
6. `find_command()` 在 `s_commands[]` 中查找命令。
7. 调用对应 handler。

特殊字符：

- `\b` 或 `0x7f`：退格。
- `0x03`：Ctrl-C / ETX，清空当前输入。

## 测试方法

1. 打开串口工具，`115200 8N1`。
2. 烧录并复位。
3. 发送 `help\n`。
4. 发送 `testled\n`。
5. 发送 `rgb 1 0 1\n`。

## 预期现象

`help`：

```text
Commands:
  help
  ping
  echo <text>
  ...
```

`ping`：

```text
pong
```

`testled`：

```text
LED self-test: red
LED self-test: green
LED self-test: blue
LED self-test: white
LED self-test: off
```

`rgb 1 0 1`：

```text
red=on green=off blue=on gpio_level R=0 G=1 B=0
```

因为 LED 低电平有效，所以逻辑 on 时 GPIO level 是 0。

## 可自定义项

- 修改命令行长度：

```c
#define UART_COMMAND_LINE_SIZE 96U
```

- 打开本地回显：

```c
#define UART_COMMAND_LOCAL_ECHO 1U
```

- 添加新命令：
  1. 写一个 `handle_xxx()`。
  2. 在 `s_commands[]` 增加命令名、usage 和 handler。

## 常见问题

- 一直进入 `0x03` 分支：串口工具发送的是 hex `03`，这是 Ctrl-C，不是文本命令。
- `rgb 1 0 1` 没执行：确认发送了换行，建议发送 `rgb 1 0 1\n`。
- 命令拼在一起：确认串口工具按完整行发送，不要把一行分多次慢慢发。
- 灯看似不亮：先运行 `testled`，确认硬件和 GPIO 都正常。
