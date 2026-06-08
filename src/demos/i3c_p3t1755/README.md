# I3C P3T1755 Demo

## 作用

这个 demo 用来验证板载 P3T1755DP 温度传感器在 I3C 模式下是否可以工作。

程序会初始化 I3C1，给传感器分配动态地址，然后读取温度寄存器并通过串口打印摄氏温度。

## 硬件连接

板载温度传感器:

- 器件: P3T1755DP
- 静态地址: `0x48`
- demo 使用的动态地址: `0x08`

使用的 MCU 引脚:

- `PIO1_16`: `I3C1_SDA`
- `PIO1_17`: `I3C1_SCL`
- `PIO1_11`: `I3C1_PUR`

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_I3C_P3T1755
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口，参数为 `115200 8N1`。
2. 复位开发板。
3. 观察动态地址分配和温度打印。

## 预期现象

串口会打印类似:

```text
I3C1 static addr=0x48, dynamic addr=0x08
Temperature: 30.875 C
Temperature: 30.937 C
```

## 注意事项

- I3C 比 I2C 增加了动态地址、带内中断、更高速度等能力。
- P3T1755 同时兼容 I2C 和 I3C。使用 I3C demo 后，如果再切换到 I2C demo，建议断电重插一次开发板，让传感器回到上电初始状态。
- 早期调试中如果温度打印成 `ld.ld C`，通常是 printf 格式支持问题，应避免使用 lite printf 不支持的格式。
