# RGB LED Demo

## 作用

这个 demo 用来验证板载 D2 RGB LED 的普通 GPIO 数字控制。

程序会结合 SW2/WAKEUP 按键。按住 SW2 时，RGB LED 会在 8 种数字颜色之间循环切换。

## 硬件连接

D2 RGB LED:

- Red: `P0_10`
- Green: `P0_27`
- Blue: `P1_2`
- 有效电平: 低电平点亮

SW2/WAKEUP:

- 引脚: `PIO0_23`
- 有效电平: 低电平按下

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_RGB_LED
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口，参数为 `115200 8N1`。
2. 复位开发板。
3. 按住 SW2/WAKEUP。
4. 观察 D2 RGB LED 颜色变化。

## 预期现象

RGB LED 会在数字颜色之间切换，例如红、绿、蓝、黄、青、紫、白、灭。

## 注意事项

- 这个 demo 是 GPIO `0/1` 控制，所以最多组合出 8 种状态。
- 如果需要更多颜色和亮度控制，请使用 `rgb_pwm_led`。
- 因为 LED 是低电平有效，逻辑上的 on 会输出低电平。
