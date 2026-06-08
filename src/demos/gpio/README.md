# GPIO Demo

## 作用

这个 demo 用来验证普通 GPIO 输出控制。

程序会周期性翻转板载 RGB LED 的红色通道，用来确认 GPIO 输出、pin mux 和 LED 连接是否正常。

## 硬件连接

- LED: D2 RGB LED 红色通道
- MCU 引脚: `P0_10`
- GPIO: `GPIO0` pin 10
- 有效电平: 低电平点亮

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_GPIO
```

然后重新编译、烧录程序。

## 测试方法

1. 烧录程序后复位开发板。
2. 观察 D2 红色 LED。
3. 打开调试串口可以查看运行日志。

## 预期现象

D2 红色 LED 会周期性亮灭。

## 注意事项

- 板载 RGB LED 是低电平有效，所以 GPIO 输出 `0` 表示点亮，输出 `1` 表示熄灭。
- 如果 LED 不亮，可以先用 `rgb_led` 或 `uart_command` 的 `testled` 命令交叉验证硬件。
