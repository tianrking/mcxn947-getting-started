# UART Command Demo

## 作用

这个 demo 用来验证串口交互输入和简单命令路由。

程序通过调试串口接收一行命令，解析后执行对应动作，并回复结果。它也可以真实控制板载 D2 RGB LED。

## 硬件连接

调试串口:

- UART: LPUART4
- 串口参数: `115200 8N1`

D2 RGB LED:

- Red: `P0_10`
- Green: `P0_27`
- Blue: `P1_2`
- 有效电平: 低电平点亮

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_UART_COMMAND
```

然后重新编译、烧录程序。

## 支持命令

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

## 测试方法

1. 打开串口工具，参数为 `115200 8N1`。
2. 复位开发板。
3. 输入 `help` 后发送换行。
4. 输入 `testled` 验证 RGB LED 自检。
5. 输入 `rgb 1 0 1` 验证红色和蓝色点亮。

## 预期现象

示例:

```text
cmd> help
Commands:
  help
  ping
  echo <text>
  ...

cmd> ping
pong

cmd> testled
LED self-test: red
LED self-test: green
LED self-test: blue
LED self-test: white
LED self-test: off
```

## 注意事项

- 发送 `0x03` 是 Ctrl-C / ETX，程序会清空当前输入行，这是正常行为。
- 命令需要以回车或换行结束，常见格式是 `\n` 或 `\r\n`。
- 如果串口工具把一行拆开发送，命令可能会拼在一起，建议确认发送的是完整一行。
- D2 RGB LED 是低电平有效，但命令里的 `1` 表示逻辑点亮，程序内部会处理电平极性。
