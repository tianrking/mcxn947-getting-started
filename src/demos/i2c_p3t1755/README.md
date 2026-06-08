# I2C P3T1755 Demo 详细说明

## 这个 Demo 测试什么

`i2c_p3t1755` demo 用 I2C 模式读取 FRDM-MCXN947 板载 P3T1755DP 数字温度传感器。

P3T1755 是一个支持 I3C、同时兼容 I2C 的温度传感器。板子上它的 SDA/SCL 连接到 `PIO1_16` 和 `PIO1_17`。这个 demo 不使用 I3C 控制器，而是把相同物理引脚复用成 `LPI2C5` 来访问它。

它重点学习：

- 同一组物理引脚可以按不同 pin mux 初始化成 I3C 或 I2C。
- P3T1755 的固定 I2C 地址是 `0x48`。
- I2C 模式不使用 `I3C1_PUR`。
- NXP 的 `fsl_p3t1755` sensor driver 需要用户提供 read/write transfer 回调。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_I2C_P3T1755
```

然后重新编译、烧录。

## 硬件连接

板载器件：

| 项目 | 配置 |
| --- | --- |
| 传感器 | P3T1755DP |
| 7-bit I2C 地址 | `0x48` |
| SDA | `PIO1_16 / FC5_P0 / LPI2C5 SDA` |
| SCL | `PIO1_17 / FC5_P1 / LPI2C5 SCL` |
| PUR | I2C 模式不用 |

`app.h` 中：

```c
#define APP_I2C_P3T_BASE        LPI2C5
#define APP_I2C_P3T_CLOCK_FREQ  (CLOCK_GetLPFlexCommClkFreq(5U))
#define APP_I2C_P3T_BAUDRATE_HZ 100000U
#define APP_I2C_P3T_SENSOR_ADDR 0x48U
```

## 本 Demo 涉及的工程文件

- `src/demos/i2c_p3t1755/i2c_p3t1755_demo.c`
  - LPI2C5 初始化、P3T1755 driver 适配、温度读取。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitP3t1755I2cPins()` 把 `PIO1_16/PIO1_17` 配成 `FC5_P0/FC5_P1`。
- `board/cm33_core0/hardware_init.c`
  - 配置 FLEXCOMM5 clock。
- `board/cm33_core0/app.h`
  - 定义 LPI2C5、地址、波特率。
- SDK driver：
  - `fsl_lpi2c.h`
  - `fsl_p3t1755.h`

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.p3t1755=y
CONFIG_MCUX_COMPONENT_driver.lpflexcomm_lpi2c_freertos=y
```

说明：

- `driver.p3t1755`：提供 P3T1755 温度传感器 driver。
- `lpflexcomm_lpi2c_freertos`：当前 `prj.conf` 启用了 RTOS 版 I2C 组件，会带入底层 LPI2C driver。
- 本 demo 源码实际使用的是 blocking API `LPI2C_MasterTransferBlocking()`，所以单独裁剪时也要确保底层 `driver.lpflexcomm_lpi2c` 被选入。

## Pin Mux 配置

在 `pin_mux.c`：

```c
void APP_InitP3t1755I2cPins(void)
{
    CLOCK_EnableClock(kCLOCK_Port1);
    PORT_SetPinConfig(PORT1, 16U, &i2c_pin_config);
    PORT_SetPinConfig(PORT1, 17U, &i2c_pin_config);
}
```

关键配置：

- `PIO1_16` 和 `PIO1_17` mux 使用 `kPORT_MuxAlt2`，对应 `FC5_P0/FC5_P1`。
- pull up enable。
- input buffer enable。
- 不配置 `PIO1_11 / I3C1_PUR`。

## Clock 配置

在 `hardware_init.c`：

```c
CLOCK_SetClkDiv(kCLOCK_DivFlexcom5Clk, 1u);
CLOCK_AttachClk(kFRO12M_to_FLEXCOMM5);
```

也就是 LPI2C5 使用 FLEXCOMM5 的 12 MHz 输入时钟。

## 关键 API

### `LPI2C_MasterGetDefaultConfig(&masterConfig)`

获取 LPI2C 主机默认配置。

本 demo 设置：

```c
masterConfig.baudRate_Hz = APP_I2C_P3T_BAUDRATE_HZ;
masterConfig.debugEnable = true;
```

### `LPI2C_MasterInit(APP_I2C_P3T_BASE, &masterConfig, APP_I2C_P3T_CLOCK_FREQ)`

初始化 LPI2C5。

### `LPI2C_MasterTransferBlocking(...)`

用于读写 P3T1755 寄存器。

写寄存器回调：

```c
transfer.direction = kLPI2C_Write;
transfer.subaddress = regAddress;
transfer.subaddressSize = 1U;
```

读寄存器回调：

```c
transfer.direction = kLPI2C_Read;
transfer.subaddress = regAddress;
transfer.subaddressSize = 1U;
```

### `P3T1755_Init(&handle, &config)`

初始化 sensor driver。

`p3t1755_config_t` 需要提供：

```c
p3t1755Config.writeTransfer = i2c_write_sensor;
p3t1755Config.readTransfer = i2c_read_sensor;
p3t1755Config.sensorAddress = 0x48;
p3t1755Config.oneshotMode = false;
```

### `P3T1755_ReadTemperature(&handle, &temperature)`

读取温度，返回 `double` 摄氏温度。

本工程为了兼容 lite printf，没有直接用 `%f`，而是把温度转成 milli-C 手动打印。

## 测试流程

demo 启动后：

1. 初始化 P3T1755 I2C pins。
2. 初始化 LPI2C5。
3. 扫描 LPI2C5 总线。
4. 初始化 P3T1755 driver。
5. 每秒读取温度。

## 预期现象

成功时：

```text
I2C P3T1755 validation demo.
LPI2C5 pins: PIO1_16=FC5_P0, PIO1_17=FC5_P1, no I3C PUR.
P3T1755 fixed I2C addr=0x48
LPI2C5 scan: 0x48
P3T1755 I2C init status=0
Temperature: 30.875 C
Temperature: 30.937 C
```

## I3C 切换到 I2C 的注意事项

如果刚运行过 `i3c_p3t1755`，传感器可能保留了 I3C 动态地址状态。此时直接切到 I2C demo，可能看到：

```text
P3T1755 I2C read temperature failed, status=1
```

处理方法：

1. 断电重插开发板。
2. 确保上电后直接运行 I2C demo。
3. 再观察是否能读到 `0x48` 和温度。

你之前实测就是重新插拔后 I2C 读取成功。

## 可自定义项

- 改 I2C 速率：

```c
#define APP_I2C_P3T_BAUDRATE_HZ 100000U
```

- 改读取周期：

```c
vTaskDelay(pdMS_TO_TICKS(1000U));
```

- 改成 oneshot 模式：

```c
p3t1755Config.oneshotMode = true;
```

## 常见问题

- 扫描不到 `0x48`：如果之前跑过 I3C，先断电重插。
- 温度格式异常：不要用 lite printf 不支持的 `%f`。
- I2C 和 I3C 是否能用同样引脚：可以，但必须用对应 pin mux 和控制器初始化，不能同时启用。
