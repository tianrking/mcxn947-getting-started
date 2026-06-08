# Timer Demo

## 作用

这个 demo 用来验证 CTIMER 基础计数功能。

程序会启动 CTIMER0 作为自由运行计数器，并周期性读取计数值，通过串口打印当前 counter 和换算后的近似毫秒值。

## 硬件连接

不需要额外硬件连接。

使用调试串口输出日志:

- 串口参数: `115200 8N1`

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_TIMER
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口。
2. 复位开发板。
3. 观察 CTIMER0 计数值是否持续增加。

## 预期现象

串口会周期性打印 CTIMER0 的当前计数值和近似时间。

## 注意事项

- 这个 demo 只验证 timer 计数，不产生 PWM 输出。
- 如果需要 PWM，请使用 `pwm` 或 `rgb_pwm_led`。
