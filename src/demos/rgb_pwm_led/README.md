# RGB PWM LED Demo 详细说明

## 这个 Demo 测试什么

`rgb_pwm_led` demo 使用 CTIMER PWM 同时控制 D2 RGB LED 的红、绿、蓝三个通道，实现连续亮度变化和混色。

它重点学习：

- 一个 RGB LED 如何由三个 PWM 通道混色。
- CTIMER0 和 CTIMER1 如何同时输出 PWM。
- `CTIMER_UpdatePwmDutycycle()` 如何运行时更新占空比。
- 低电平有效 LED 的亮度和 PWM duty 为什么是反向关系。
- 如何用 SW2 控制色轮运行和暂停。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_RGB_PWM_LED
```

然后重新编译、烧录。

## 硬件连接

D2 RGB LED：

| 颜色 | MCU 引脚 | 复用功能 | Timer |
| --- | --- | --- | --- |
| Red | `P0_10` | `CT0_MAT0` | `CTIMER0` Match 0 |
| Green | `P0_27` | `CT0_MAT3` | `CTIMER0` Match 3 |
| Blue | `P1_2` | `CT1_MAT0` | `CTIMER1` Match 0 |

SW2/WAKEUP：

| 项目 | 配置 |
| --- | --- |
| MCU 引脚 | `PIO0_23` |
| GPIO | `GPIO0` pin `23` |
| 有效电平 | 低电平有效 |

## 本 Demo 涉及的工程文件

- `src/demos/rgb_pwm_led/rgb_pwm_led_demo.c`
  - PWM 初始化、色轮算法、按键控制、占空比更新。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitRgbPwmLedPins()` 配置 RGB 引脚为 CTIMER match 输出。
  - `APP_InitWakeupButtonGpioPin()` 配置 SW2 输入。
- `board/cm33_core0/hardware_init.c`
  - 配置 CTIMER0 和 CTIMER1 时钟。
- `board/cm33_core0/app.h`
  - 定义 RGB PWM 使用的 timer、match、period channel 和 clock。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.gpio=y
CONFIG_MCUX_COMPONENT_driver.ctimer=y
```

说明：

- `driver.ctimer`：产生三路 PWM。
- `driver.gpio`：读取 SW2 按键。
- FreeRTOS：任务循环、按键采样、延时。

## Pin Mux 配置

RGB PWM 引脚在 `pin_mux.c`：

```c
void APP_InitRgbPwmLedPins(void)
{
    CLOCK_EnableClock(kCLOCK_Port0);
    CLOCK_EnableClock(kCLOCK_Port1);
    PORT_SetPinConfig(PORT0, 10U, &rgb_pwm_pin_config);
    PORT_SetPinConfig(PORT0, 27U, &rgb_pwm_pin_config);
    PORT_SetPinConfig(PORT1, 2U, &rgb_pwm_pin_config);
}
```

关键配置：

- mux 使用 `kPORT_MuxAlt4`，切到 CTIMER match 输出。
- 红色和绿色都在 CTIMER0。
- 蓝色在 CTIMER1。

SW2 仍使用 GPIO：

```c
APP_InitWakeupButtonGpioPin();
```

## Clock 配置

在 `hardware_init.c`：

```c
CLOCK_SetClkDiv(kCLOCK_DivCtimer0Clk, 1u);
CLOCK_AttachClk(kFRO_HF_to_CTIMER0);

CLOCK_SetClkDiv(kCLOCK_DivCtimer1Clk, 1u);
CLOCK_AttachClk(kFRO_HF_to_CTIMER1);
```

在 `app.h`：

```c
#define APP_RGB_PWM_RED_TIMER        CTIMER0
#define APP_RGB_PWM_GREEN_TIMER      CTIMER0
#define APP_RGB_PWM_BLUE_TIMER       CTIMER1
#define APP_RGB_PWM_RED_MATCH        kCTIMER_Match_0
#define APP_RGB_PWM_GREEN_MATCH      kCTIMER_Match_3
#define APP_RGB_PWM_BLUE_MATCH       kCTIMER_Match_0
#define APP_RGB_PWM_CTIMER0_PERIOD   kCTIMER_Match_1
#define APP_RGB_PWM_CTIMER1_PERIOD   kCTIMER_Match_3
```

重点：

- 同一个 CTIMER 内，period match 和 duty match 不能冲突。
- CTIMER0 的周期通道用 Match 1，所以红色可用 Match 0，绿色可用 Match 3。
- CTIMER1 的周期通道用 Match 3，蓝色可用 Match 0。

## 关键 API

### `CTIMER_SetupPwm(...)`

初始化每一路 PWM：

```c
CTIMER_SetupPwm(CTIMER0, APP_RGB_PWM_CTIMER0_PERIOD,
                APP_RGB_PWM_RED_MATCH, 100U,
                RGB_PWM_FREQ_HZ, APP_RGB_PWM_CTIMER0_CLK_FREQ, false);
```

这里初始 duty 用 `100U`，因为板载 LED 低电平有效，`100%` 高电平意味着 LED 熄灭。

### `CTIMER_UpdatePwmDutycycle(base, periodCh, matchCh, duty)`

运行时更新占空比，不需要重新初始化 timer。

本 demo：

```c
CTIMER_UpdatePwmDutycycle(APP_RGB_PWM_RED_TIMER,
                          APP_RGB_PWM_CTIMER0_PERIOD,
                          APP_RGB_PWM_RED_MATCH,
                          active_low_led_to_pwm_duty(color.red));
```

参数含义：

- `base`：哪个 CTIMER。
- `periodCh`：这个 PWM 使用的周期 match 通道。
- `matchCh`：要更新的输出 match 通道。
- `duty`：新的占空比百分比。

### 低电平有效亮度换算

```c
static uint8_t active_low_led_to_pwm_duty(uint8_t brightness)
{
    return (uint8_t)(100U - brightness);
}
```

原因：

```text
亮度 100% -> 希望 LED 一直亮 -> 输出应一直低 -> PWM duty 0%
亮度 0%   -> 希望 LED 熄灭   -> 输出应一直高 -> PWM duty 100%
```

## 色轮逻辑

`color_wheel(position)` 把 `0~599` 的位置映射成 RGB 百分比。

按住 SW2 时：

- 色轮位置每次增加。
- 计算新的 RGB 百分比。
- 调用 `CTIMER_UpdatePwmDutycycle()` 更新三路 PWM。

松开 SW2：

- 停止更新，颜色冻结在当前状态。

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 按住 SW2。
4. 观察 RGB LED 连续变色。
5. 松开 SW2，观察颜色停止变化。

## 预期现象

串口会打印：

```text
RGB PWM LED demo: D2 red=P0_10/CT0_MAT0, green=P0_27/CT0_MAT3, blue=P1_2/CT1_MAT0.
Hold SW2 / PIO0_23 to run the PWM color wheel; release SW2 to freeze the current color.
RGB PWM color: r=..., g=..., b=...
```

LED 会出现比 `rgb_led` 更丰富的颜色变化。

## 可自定义项

- 修改 PWM 频率：

```c
#define RGB_PWM_FREQ_HZ 1000U
```

- 修改色轮步进速度：

```c
#define RGB_PWM_STEP_INTERVAL_MS 40U
```

- 修改亮度曲线：
  - 可以在 `active_low_led_to_pwm_duty()` 中加入 gamma 校正。

- 改为自动运行：
  - 去掉 SW2 条件判断，让色轮一直前进。

## 常见问题

- 颜色很少：确认你运行的是 `APP_DEMO_RGB_PWM_LED`，不是 `APP_DEMO_RGB_LED`。
- LED 亮度反了：低电平有效，需要 `100 - brightness`。
- 某个颜色不亮：检查对应引脚是否被配置成 CTIMER match，而不是 GPIO。
