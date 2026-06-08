# I3C P3T1755 Demo 详细说明

## 这个 Demo 测试什么

`i3c_p3t1755` demo 使用 MCXN947 的 I3C1 控制器读取板载 P3T1755DP 数字温度传感器。

它重点学习：

- I3C 和 I2C 的区别。
- 静态地址和动态地址的概念。
- I3C CCC 命令 `RSTDAA`、`SETDASA` 的作用。
- 如何给 P3T1755 分配 I3C 动态地址。
- 如何使用 P3T1755 driver 读取温度。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_I3C_P3T1755
```

然后重新编译、烧录。

## 硬件连接

板载器件：

| 项目 | 配置 |
| --- | --- |
| 传感器 | P3T1755DP |
| 静态地址 | `0x48` |
| demo 分配动态地址 | `0x08` |
| SDA | `PIO1_16 / I3C1_SDA` |
| SCL | `PIO1_17 / I3C1_SCL` |
| PUR | `PIO1_11 / I3C1_PUR` |

`app.h` 中：

```c
#define APP_I3C_P3T_MASTER             I3C1
#define APP_I3C_P3T_CLOCK_FREQ         CLOCK_GetI3cClkFreq(1U)
#define APP_I3C_P3T_SENSOR_STATIC_ADDR 0x48U
#define APP_I3C_P3T_SENSOR_DYNAMIC_ADDR 0x08U
#define APP_I3C_P3T_I2C_BAUDRATE       100000U
#define APP_I3C_P3T_OD_BAUDRATE        625000U
#define APP_I3C_P3T_PP_BAUDRATE        1250000U
```

## 本 Demo 涉及的工程文件

- `src/demos/i3c_p3t1755/i3c_p3t1755_demo.c`
  - I3C 初始化、动态地址分配、P3T1755 读温度。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitP3t1755I3cPins()` 配置 I3C1 SDA/SCL/PUR。
- `board/cm33_core0/hardware_init.c`
  - 配置 I3C1 function clock。
- `board/cm33_core0/app.h`
  - 定义 I3C 控制器、地址和波特率。
- SDK driver：
  - `fsl_i3c.h`
  - `fsl_p3t1755.h`

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.i3c=y
CONFIG_MCUX_COMPONENT_driver.p3t1755=y
```

说明：

- `driver.i3c`：提供 I3C master driver。
- `driver.p3t1755`：提供 P3T1755 sensor driver。
- FreeRTOS：任务循环和读取周期。

## Pin Mux 配置

在 `pin_mux.c`：

```c
void APP_InitP3t1755I3cPins(void)
{
    CLOCK_EnableClock(kCLOCK_Port1);
    PORT_SetPinConfig(PORT1, 11U, &i3c_pur_pin_config);
    PORT_SetPinConfig(PORT1, 16U, &i3c_sda_pin_config);
    PORT_SetPinConfig(PORT1, 17U, &i3c_scl_pin_config);
}
```

关键配置：

- `PIO1_16` mux 使用 `kPORT_MuxAlt10`，对应 `I3C1_SDA`。
- `PIO1_17` mux 使用 `kPORT_MuxAlt10`，对应 `I3C1_SCL`。
- `PIO1_11` mux 使用 `kPORT_MuxAlt10`，对应 `I3C1_PUR`。
- SDA/SCL 开启 pull up。
- I3C 下还调用了 `PORT_DisableEFTDetectInterrupts(PORT1, 0x030800u)`，避免相关引脚 EFT 检测干扰。

## Clock 配置

在 `hardware_init.c`：

```c
CLOCK_SetClkDiv(kCLOCK_DivI3c1FClk, 6U);
CLOCK_AttachClk(kPLL0_to_I3C1FCLK);
```

注释中说明：PLL0 150 MHz / 6 = 25 MHz，匹配 P3T1755 sensor 示例。

## I3C 和 I2C 的关键区别

I2C：

- 固定 7-bit 地址。
- SDA/SCL open-drain。
- 常见速度 100 kHz、400 kHz。
- 从设备不能主动发起带内中断，只能靠额外 INT 引脚或主机轮询。

I3C：

- 兼容 I2C 的两线物理连接。
- 支持动态地址分配。
- 支持 SDR push-pull 高速传输。
- 支持带内中断 IBI。
- 同一传感器上电后可以先以静态地址响应，再由 I3C 主机分配动态地址。

本 demo 没有完整 DAA 扫描流程，而是用 `SETDASA` 通过静态地址给 P3T1755 指定动态地址 `0x08`。

## 关键 API

### `I3C_MasterGetDefaultConfig(&masterConfig)`

获取 I3C master 默认配置。

本 demo 修改波特率：

```c
masterConfig.baudRate_Hz.i2cBaud = 100000U;
masterConfig.baudRate_Hz.i3cOpenDrainBaud = 625000U;
masterConfig.baudRate_Hz.i3cPushPullBaud = 1250000U;
```

### `I3C_MasterInit(base, &config, clock)`

初始化 I3C1 master。

### `I3C_MasterTransferCreateHandle(...)`

创建 non-blocking transfer handle，并注册回调。

### `I3C_MasterTransferBlocking(...)`

用于发送 CCC 命令，例如：

- `RSTDAA`：复位动态地址。
- `SETDASA`：使用静态地址设置动态地址。

### `I3C_MasterTransferNonBlocking(...)`

用于 P3T1755 driver 的读写回调。demo 中用 callback 设置完成标志，再轮询等待完成。

### `P3T1755_Init(...)`

初始化温度传感器 driver。

### `P3T1755_ReadTemperature(...)`

读取温度，返回摄氏温度 double。

## 动态地址分配流程

demo 中 `p3t1755_set_dynamic_address()` 做了三步：

1. 广播 `RSTDAA (0x06)` 到 `0x7E`，清除从机动态地址。
2. 广播 `SETDASA (0x87)`，并使用 no stop 保持总线。
3. 向静态地址 `0x48` 写入新的动态地址 `0x08 << 1`。

完成后，后续 P3T1755 读写使用动态地址 `0x08`。

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 观察动态地址和温度打印。

## 预期现象

成功时：

```text
I3C P3T1755 temperature sensor demo.
I3C1 static addr=0x48, dynamic addr=0x8
Temperature: 30.875 C
Temperature: 30.937 C
```

## 可自定义项

- 修改动态地址：

```c
#define APP_I3C_P3T_SENSOR_DYNAMIC_ADDR 0x08U
```

- 修改 I3C 速率：

```c
#define APP_I3C_P3T_OD_BAUDRATE 625000U
#define APP_I3C_P3T_PP_BAUDRATE 1250000U
```

- 改成完整 DAA：
  - 使用 I3C DAA 流程发现设备。
  - 不直接依赖静态地址 `SETDASA`。

## 常见问题

- 从 I3C 切到 I2C 后 I2C 读失败：断电重插，让 P3T1755 回到上电初始状态。
- 温度打印成 `ld.ld C`：lite printf 不支持对应格式，应手动拆整数和小数。
- 动态地址分配失败：检查 I3C1 pin mux、PUR、I3C clock 和 P3T1755 供电。
