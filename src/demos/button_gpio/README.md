# Button GPIO Demo

## 作用

这个 demo 用来验证开发板上的 SW2/WAKEUP 按键 GPIO 输入是否正常。

程序会周期性读取按键电平，并做简单的软件消抖。按键状态稳定变化后，会通过调试串口打印 pressed 或 released。

## 硬件连接

- 按键: SW2 / WAKEUP
- MCU 引脚: `PIO0_23`
- GPIO: `GPIO0` pin 23
- 有效电平: 低电平有效，按下时读取为 `0`

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_BUTTON_GPIO
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口，参数为 `115200 8N1`。
2. 复位开发板。
3. 按下和松开 SW2/WAKEUP。

## 预期现象

串口会打印当前按键状态。按下 SW2 时显示 pressed，松开时显示 released。

## 注意事项

- 这个 demo 是轮询 GPIO 电平，不是 GPIO 中断。
- 如果按键没有反应，先确认当前选择的是 `APP_DEMO_BUTTON_GPIO`，并确认使用的是板载 SW2/WAKEUP。
