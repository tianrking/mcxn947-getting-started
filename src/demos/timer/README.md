# Timer Demo 详细说明

## 这个 Demo 测试什么

`timer` demo 使用 CTIMER0 做自由运行计数器，每秒读取一次当前计数值，并换算成近似毫秒数打印出来。

它重点学习：

- CTIMER 如何初始化为普通 timer mode。
- 如何启动/复位 timer。
- 如何读取当前计数值。
- 输入时钟频率如何影响计数换算。

这个 demo 不输出 PWM，不使用 match 中断，只验证基础计数能力。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_TIMER
```

然后重新编译、烧录。

## 硬件连接

不需要额外硬件连接。

只需要调试串口：

```text
115200 8N1
```

## 本 Demo 涉及的工程文件

- `src/demos/timer/timer_demo.c`
  - CTIMER 初始化、启动、读取计数。
- `board/cm33_core0/hardware_init.c`
  - 配置 CTIMER0 clock。
- `board/cm33_core0/app.h`
  - 定义 `APP_CTIMER` 和 `APP_CTIMER_CLK_FREQ`。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.ctimer=y
```

说明：

- `driver.ctimer`：提供 CTIMER 基础 API。
- FreeRTOS：用于周期性打印。

## Pin Mux 配置

本 demo 不需要输出引脚，所以没有专用 pin mux。

CTIMER 作为内部计数器运行，不需要把任何 pin 复用成 timer 功能。

## Clock 配置

在 `board/cm33_core0/hardware_init.c`：

```c
CLOCK_SetClkDiv(kCLOCK_DivCtimer0Clk, 1u);
CLOCK_AttachClk(kFRO_HF_to_CTIMER0);
```

在 `app.h`：

```c
#define APP_CTIMER          CTIMER0
#define APP_CTIMER_CLK_FREQ CLOCK_GetCTimerClkFreq(0U)
```

换算逻辑：

```c
uint32_t ms = count / (APP_CTIMER_CLK_FREQ / 1000U);
```

如果 CTIMER0 clock 是 150 MHz，那么约每 150000 个 count 是 1 ms。

## 关键 API

### `CTIMER_GetDefaultConfig(&config)`

获取默认 timer 配置。

### `CTIMER_Init(APP_CTIMER, &config)`

初始化 CTIMER0。

### `CTIMER_Reset(APP_CTIMER)`

复位计数器，让 TC 从 0 开始。

### `CTIMER_StartTimer(APP_CTIMER)`

启动计数器。

### `CTIMER_GetTimerCountValue(APP_CTIMER)`

读取当前 TC 计数值。

返回值是 32-bit，无符号数。计数到 `0xffffffff` 后会溢出回 0。

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 观察每秒打印的 count 和 approx ms。

## 预期现象

串口类似：

```text
CTIMER demo started. CTIMER0 clock=...
CTIMER0 count=..., approx=... ms
CTIMER0 count=..., approx=... ms
```

`count` 会持续增加，`approx ms` 大约每秒增加 1000。

## 可自定义项

- 修改读取周期：

```c
vTaskDelay(pdMS_TO_TICKS(1000));
```

- 修改计数时钟：
  - 在 `hardware_init.c` 改 CTIMER0 clock source 或 divider。

- 使用 match 中断：
  - 需要配置 `CTIMER_SetupMatch()`。
  - 启用 NVIC 中断。
  - 增加中断回调或 IRQ handler。

## 常见问题

- `approx ms` 不准：检查 `APP_CTIMER_CLK_FREQ` 是否对应实际 CTIMER clock。
- 计数突然变小：32-bit timer 溢出是正常现象。
- 想输出波形：请看 `pwm` demo。
