# I2C Bus Scan Demo 详细说明

## 这个 Demo 测试什么

`i2c` demo 使用 LPI2C2 扫描外部 I2C 总线上的设备地址。

它重点学习：

- LPI2C 主机如何初始化。
- FreeRTOS wrapper `LPI2C_RTOS_Init()` / `LPI2C_RTOS_Transfer()` 怎么用。
- I2C 7-bit 地址扫描的基本方法。
- SDA/SCL 引脚需要 open-drain 和上拉。

这个 demo 是通用外部 I2C 扫描，不是板载 P3T1755 温度传感器。P3T1755 请看 `i2c_p3t1755`。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_I2C
```

然后重新编译、烧录。

## 硬件连接

使用外部扩展接口上的 LPI2C2：

| 信号 | MCU 功能 | 板卡位置 |
| --- | --- | --- |
| SDA | `PIO4_0 / FC2_P0` | `J2-18` |
| SCL | `PIO4_1 / FC2_P1` | `J2-20` |

外接 I2C 设备时需要：

- SDA/SCL 接到对应引脚。
- GND 共地。
- 确认总线上有上拉电阻。
- 设备电平兼容 3.3 V。

## 本 Demo 涉及的工程文件

- `src/demos/i2c/i2c_demo.c`
  - LPI2C2 初始化和地址扫描。
- `board/cm33_core0/pin_mux.c`
  - `LPI2C2_InitPins()` 配置 `PIO4_0/PIO4_1`。
- `board/cm33_core0/hardware_init.c`
  - 配置 FLEXCOMM2 clock。
- `board/cm33_core0/app.h`
  - 定义 LPI2C2 base 和 clock。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.lpflexcomm_lpi2c_freertos=y
```

说明：

- `lpflexcomm_lpi2c_freertos`：提供 RTOS 版 LPI2C API，同时会带入底层 LPI2C driver。
- FreeRTOS：RTOS wrapper 内部会用 mutex/semaphore。

## Pin Mux 配置

在 `pin_mux.c`：

```c
void LPI2C2_InitPins(void)
{
    CLOCK_EnableClock(kCLOCK_Port4);
    PORT_SetPinConfig(PORT4, 0U, &i2c_pin_config);
    PORT_SetPinConfig(PORT4, 1U, &i2c_pin_config);
}
```

关键配置：

- mux 使用 `kPORT_MuxAlt2`，对应 `FC2_P0/FC2_P1`。
- open drain enable。
- pull up enable。
- digital input buffer enable。

`BOARD_InitBootPins()` 已调用 `LPI2C2_InitPins()`。

## Clock 配置

在 `hardware_init.c`：

```c
CLOCK_SetClkDiv(kCLOCK_DivFlexcom2Clk, 1u);
CLOCK_AttachClk(kFRO12M_to_FLEXCOMM2);
```

在 `app.h`：

```c
#define APP_I2C_BASE       LPI2C2
#define APP_I2C_CLOCK_FREQ (CLOCK_GetLPFlexCommClkFreq(2U))
```

## 关键 API

### `LPI2C_MasterGetDefaultConfig(&config)`

获取主机默认配置。默认通常是 100 kHz、open-drain I2C。

本 demo 显式设置：

```c
config.baudRate_Hz = 100000U;
config.debugEnable = true;
```

### `LPI2C_RTOS_Init(&handle, base, &config, clock)`

初始化 LPI2C 和 FreeRTOS wrapper。

wrapper 会创建互斥锁和同步信号量，适合多任务访问总线。

### `LPI2C_RTOS_Transfer(&handle, &transfer)`

执行一次 I2C transfer。

扫描时构造一个空写 transfer：

```c
transfer.slaveAddress = address;
transfer.direction = kLPI2C_Write;
transfer.dataSize = 0;
```

如果设备 ACK，就认为该地址存在。

## 测试方法

1. 外接 I2C 设备到 `J2-18/J2-20`。
2. 打开串口，`115200 8N1`。
3. 烧录并复位。
4. 观察扫描结果。

## 预期现象

如果有设备：

```text
I2C demo init status=0
I2C scan on LPI2C2: 0x48
```

如果没有设备：

```text
I2C scan on LPI2C2: no device
```

## 可自定义项

- 修改 I2C 速率：

```c
#define I2C_DEMO_BAUDRATE_HZ (400000U)
```

- 修改扫描范围：
  - 当前扫描 `0x08` 到 `0x77`。

- 改成读寄存器：
  - 设置 `transfer.subaddress`。
  - 设置 `transfer.subaddressSize`。
  - 设置 `direction = kLPI2C_Read`。

## 常见问题

- 扫不到设备：检查 SDA/SCL 是否接反、GND 是否共地、上拉是否存在。
- 地址差一位：文档通常写 7-bit 地址，本 demo 打印的也是 7-bit 地址，不是 8-bit 读写地址。
- 板载温度传感器不在这个外部 LPI2C2 总线上，请用 `i2c_p3t1755`。
