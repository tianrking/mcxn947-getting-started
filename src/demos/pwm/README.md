# PWM Demo

## 作用

这个 demo 用来验证 CTIMER PWM 输出。

程序会使用 CTIMER0 的 match 通道输出一个固定频率和占空比的 PWM 信号，并连接到 D2 RGB LED 红色通道。

## 硬件连接

- PWM 输出引脚: `PIO0_10`
- 复用功能: `CT0_MAT0`
- LED: D2 RGB LED 红色通道
- LED 有效电平: 低电平点亮

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_PWM
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口，参数为 `115200 8N1`。
2. 复位开发板。
3. 观察 D2 红色 LED 或使用示波器测量 `PIO0_10`。

## 预期现象

红色 LED 会以 PWM 方式闪烁或呈现固定亮度效果，具体视觉效果取决于当前 PWM 频率。

## 注意事项

- 这个 demo 只演示一个 PWM 通道。
- 如果要控制 RGB 三色混色，请使用 `rgb_pwm_led`。
- CTIMER PWM 通常需要配置 pin mux、CTIMER 时钟、PWM 周期和 match 通道占空比。
