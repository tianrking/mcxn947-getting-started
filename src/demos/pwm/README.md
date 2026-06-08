# PWM Demo 详细说明

## 这个 Demo 测试什么

`pwm` demo 使用 CTIMER0 的 Match 输出产生 PWM，输出到 `PIO0_10 / CT0_MAT0`。这个引脚同时连接 D2 RGB LED 红色通道，所以可以用肉眼观察 LED，也可以用示波器观察 PWM 波形。

它重点学习：

- GPIO 引脚如何复用成 CTIMER match 输出。
- `CTIMER_SetupPwm()` 如何根据频率和占空比配置 PWM。
- 周期 match 通道和输出 match 通道的区别。
- PWM 频率、占空比和输入时钟之间的关系。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_PWM
```

然后重新编译、烧录。

## 硬件连接

| 项目 | 配置 |
| --- | --- |
| PWM 输出 | `PIO0_10` |
| 复用功能 | `CT0_MAT0` |
| 连接对象 | D2 RGB LED 红色通道 |
| LED 极性 | 低电平有效 |

当前 demo 参数：

```c
#define PWM_DEMO_FREQ_HZ       (2U)
#define PWM_DEMO_DUTY_PERCENT  (50U)
#define PWM_DEMO_PERIOD_MATCH  kCTIMER_Match_3
```

也就是 `2 Hz`、`50%` duty。

## 本 Demo 涉及的工程文件

- `src/demos/pwm/pwm_demo.c`
  - CTIMER PWM 初始化和状态打印。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitCtimer0Match0Pin()` 把 `P0_10` 配成 `CT0_MAT0`。
- `board/cm33_core0/hardware_init.c`
  - 给 CTIMER0 选择时钟。
- `board/cm33_core0/app.h`
  - 定义 CTIMER 实例、match 通道和 clock 宏。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.ctimer=y
```

说明：

- `driver.ctimer`：提供 `fsl_ctimer.h` 和 CTIMER PWM API。
- FreeRTOS：提供任务和延时。

## Pin Mux 配置

在 `board/cm33_core0/pin_mux.c`：

```c
void APP_InitCtimer0Match0Pin(void)
{
    CLOCK_EnableClock(kCLOCK_Port0);
    PORT_SetPinConfig(PORT0, 10U, &ctimer_match_pin_config);
}
```

关键配置：

- `P0_10` mux 使用 `kPORT_MuxAlt4`。
- 这个复用功能对应 `CT0_MAT0`。
- 一旦配置成 CTIMER 输出，就不再由 GPIO driver 直接控制电平。

## Clock 配置

在 `board/cm33_core0/hardware_init.c`：

```c
CLOCK_SetClkDiv(kCLOCK_DivCtimer0Clk, 1u);
CLOCK_AttachClk(kFRO_HF_to_CTIMER0);
```

在 `app.h` 中：

```c
#define APP_CTIMER          CTIMER0
#define APP_CTIMER_CLK_FREQ CLOCK_GetCTimerClkFreq(0U)
#define APP_CTIMER_MAT_OUT  kCTIMER_Match_0
```

也就是说：

- 使用 `CTIMER0`。
- CTIMER0 输入时钟来自 FRO_HF。
- 输出 match 通道是 Match 0。

## 关键 API

### `CTIMER_GetDefaultConfig(&config)`

获取 CTIMER 默认配置，通常包括：

- timer mode。
- prescale 默认值。
- capture input 默认值。

一般流程是先获取默认值，再按需修改。

### `CTIMER_Init(APP_CTIMER, &config)`

初始化 CTIMER 外设，写入配置，但不会自动开始计数。

### `CTIMER_SetupPwm(base, periodCh, matchCh, duty, freq, srcClk, enableInt)`

本 demo 调用：

```c
CTIMER_SetupPwm(APP_CTIMER,
                PWM_DEMO_PERIOD_MATCH,
                APP_CTIMER_MAT_OUT,
                PWM_DEMO_DUTY_PERCENT,
                PWM_DEMO_FREQ_HZ,
                APP_CTIMER_CLK_FREQ,
                false);
```

参数含义：

- `base`：CTIMER 实例，这里是 `CTIMER0`。
- `periodCh`：周期 match 通道，这里是 `kCTIMER_Match_3`。
- `matchCh`：PWM 输出 match 通道，这里是 `kCTIMER_Match_0`。
- `duty`：占空比百分比，`0~100`。
- `freq`：PWM 目标频率。
- `srcClk`：CTIMER 输入时钟频率。
- `enableInt`：是否启用中断，本 demo 不用中断。

### `CTIMER_StartTimer(APP_CTIMER)`

启动计数器，PWM 信号开始输出。

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 观察 D2 红色 LED。
4. 如有示波器，测量 `PIO0_10`。

## 预期现象

- 串口打印 PWM 初始化状态。
- 红色 LED 以约 `2 Hz` 的频率闪烁。
- 示波器上可看到 `50%` 占空比方波。

## 可自定义项

- 修改 PWM 频率：

```c
#define PWM_DEMO_FREQ_HZ (1000U)
```

- 修改占空比：

```c
#define PWM_DEMO_DUTY_PERCENT (25U)
```

- 修改输出引脚：
  - 改 pin mux 到其他 CTIMER match 引脚。
  - 改 `APP_CTIMER_MAT_OUT`。

## 常见问题

- LED 亮度和占空比感觉相反：板载 LED 是低电平有效。
- 没波形：检查 pin mux 是否为 `CT0_MAT0`，不是 GPIO。
- `CTIMER_SetupPwm()` 失败：通常是 period match 和 output match 通道冲突，或者通道配置不匹配。
