# I2C P3T1755 Demo

## 作用

这个 demo 用来验证板载 P3T1755DP 温度传感器在 I2C 模式下是否可以读取温度。

P3T1755 支持 I3C，也兼容 I2C。这个 demo 不使用 I3C PUR，而是把相同物理引脚复用成 LPI2C5 来访问传感器。

## 硬件连接

板载温度传感器:

- 器件: P3T1755DP
- 固定 7-bit I2C 地址: `0x48`

使用的 MCU 引脚:

- `PIO1_16`: `FC5_P0 / LPI2C5 SDA`
- `PIO1_17`: `FC5_P1 / LPI2C5 SCL`

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_I2C_P3T1755
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口，参数为 `115200 8N1`。
2. 复位开发板。
3. 观察串口打印的 I2C 初始化、扫描和温度数据。

## 预期现象

串口会打印温度，例如:

```text
P3T1755 fixed I2C addr=0x48
P3T1755 I2C init status=0
Temperature: 30.875 C
Temperature: 30.937 C
```

## 注意事项

- 如果刚运行过 I3C demo，传感器可能仍处于 I3C 动态地址状态。此时切换到 I2C demo 后可能读失败，需要给开发板断电重插，再测试 I2C。
- I2C 和 I3C 可以使用相同的物理 SDA/SCL 引脚，但软件初始化、pin mux、控制器和总线协议不同。
- 这个 demo 访问的是板载 P3T1755，不需要额外接线。
