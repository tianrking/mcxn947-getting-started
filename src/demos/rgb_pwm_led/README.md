# RGB PWM LED Demo

## 作用

这个 demo 用来验证通过 CTIMER PWM 控制板载 D2 RGB LED，实现比普通 `0/1` GPIO 更多的颜色和亮度变化。

程序会结合 SW2/WAKEUP 按键。按住 SW2 时，RGB LED 会持续切换不同 PWM 颜色。

## 硬件连接

D2 RGB LED:

- Red: `P0_10 / CT0_MAT0`
- Green: `P0_27 / CT0_MAT3`
- Blue: `P1_2 / CT1_MAT0`
- 有效电平: 低电平点亮

SW2/WAKEUP:

- 引脚: `PIO0_23`
- 有效电平: 低电平按下

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_RGB_PWM_LED
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口，参数为 `115200 8N1`。
2. 复位开发板。
3. 按住 SW2/WAKEUP。
4. 观察 D2 RGB LED 的颜色和亮度变化。

## 预期现象

RGB LED 会呈现 PWM 混色效果，不再局限于 8 种 `0/1` 组合颜色。

## 关键接口

常用 CTIMER PWM 接口包括:

- `CTIMER_GetDefaultConfig`: 获取 CTIMER 默认配置。
- `CTIMER_Init`: 初始化 CTIMER。
- `CTIMER_SetupPwm`: 配置 PWM 周期、初始占空比、输出通道和时钟频率。
- `CTIMER_UpdatePwmDutycycle`: 运行时更新指定 match 通道的 PWM 占空比。
- `CTIMER_StartTimer`: 启动 CTIMER。

## 注意事项

- D2 RGB LED 是低电平有效，PWM 亮度逻辑需要结合硬件极性理解。
- 红色和绿色使用 CTIMER0 的不同 match 通道，蓝色使用 CTIMER1。
- 自定义 PWM 时，需要同时确认 pin mux、CTIMER 实例、match 通道和 timer 时钟频率。
