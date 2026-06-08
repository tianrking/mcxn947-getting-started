# Button GPIO Demo 详细说明

## 这个 Demo 测试什么

`button_gpio` demo 用来验证板载 SW2/WAKEUP 按键的 GPIO 输入读取。

它重点学习：

- 如何把一个引脚配置为 GPIO 输入。
- 如何使用 `GPIO_PinRead()` 读取电平。
- 如何处理低电平有效的按键。
- 如何做简单软件消抖。

当前 demo 是轮询方式，不是中断方式。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_BUTTON_GPIO
```

然后重新编译、烧录。

## 硬件连接

| 项目 | 配置 |
| --- | --- |
| 按键 | SW2 / WAKEUP |
| MCU 引脚 | `PIO0_23` |
| GPIO | `GPIO0` pin `23` |
| 有效电平 | 低电平有效 |

电平含义：

```text
按键松开 -> GPIO 读到 1
按键按下 -> GPIO 读到 0
```

工程中对应宏在 `board/cm33_core0/app.h`：

```c
#define APP_WAKEUP_BUTTON_GPIO          GPIO0
#define APP_WAKEUP_BUTTON_GPIO_PIN      23U
#define APP_WAKEUP_BUTTON_PRESSED_LEVEL 0U
```

## 本 Demo 涉及的工程文件

- `src/demos/button_gpio/button_gpio_demo.c`
  - 按键读取、消抖、状态打印。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitWakeupButtonGpioPin()` 配置 `PIO0_23` 为 GPIO。
- `board/cm33_core0/app.h`
  - 定义按键 GPIO base、pin、按下电平。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.gpio=y
```

说明：

- `driver.gpio`：提供 `GPIO_PinInit()` 和 `GPIO_PinRead()`。
- FreeRTOS：提供任务循环和 `vTaskDelay()`。

当前 `prj.conf` 还启用了 `inputmux`，但本 demo 目前没有使用 GPIO/PINT 中断，所以轮询按键不依赖它。

## Pin Mux 配置

在 `board/cm33_core0/pin_mux.c`：

```c
void APP_InitWakeupButtonGpioPin(void)
{
    CLOCK_EnableClock(kCLOCK_Port0);
    PORT_SetPinConfig(PORT0, 23U, &wakeup_button_pin_config);
}
```

关键配置：

- `P0_23` mux 选择 `kPORT_MuxAlt0`，也就是 GPIO。
- digital input buffer enable，输入读取必须打开。
- open drain disable。
- 内部 pull 当前 disable，依赖板级电路上的按键上下拉。

## Clock 配置

- `APP_InitWakeupButtonGpioPin()` 打开 `kCLOCK_Port0`。
- GPIO driver 和 PORT 配置需要对应 port clock。
- 调试串口 clock 由 `BOARD_InitHardware()` 配好。

## 关键 API

### `GPIO_PinInit(...)`

配置 GPIO pin 为输入：

```c
gpio_pin_config_t input_config = {
    kGPIO_DigitalInput,
    0U,
};
GPIO_PinInit(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN, &input_config);
```

输入模式下 `outputLogic` 字段没有实际意义。

### `GPIO_PinRead(...)`

读取当前电平：

```c
uint32_t sample = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);
```

返回：

- `0`：低电平，本按键表示按下。
- `1`：高电平，本按键表示松开。

## 软件消抖逻辑

机械按键按下/松开瞬间会抖动，电平可能在短时间内跳变多次。

当前 demo 的策略：

- 每 20 ms 采样一次。
- 连续 `BUTTON_DEBOUNCE_SAMPLES` 次采到同一个电平，才认为状态稳定。
- 当前 `BUTTON_DEBOUNCE_SAMPLES = 3`，所以约 60 ms 确认一次状态变化。

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 按下和松开 SW2/WAKEUP。

## 预期现象

串口会打印：

```text
Wakeup button GPIO demo: SW2 / PIO0_23 / GPIO0 pin 23.
The board button is active-low: released=1, pressed=0.
Initial SW2 state: released, level=1
SW2 pressed, level=0
SW2 released, level=1
```

## 可自定义项

- 修改消抖采样次数：

```c
#define BUTTON_DEBOUNCE_SAMPLES 3U
```

- 修改采样周期：

```c
vTaskDelay(pdMS_TO_TICKS(20));
```

- 改成中断方式：
  - pin mux 仍然保留 GPIO。
  - 需要配置 GPIO/PINT 或相关中断输入。
  - `prj.conf` 中保留 `driver.inputmux`，并按需要加入 PINT driver。

## 常见问题

- 按下没反应：确认按的是 SW2/WAKEUP，不是 RESET 或 ISP。
- 状态反了：记住 SW2 是低电平有效。
- 抖动多次打印：增大 `BUTTON_DEBOUNCE_SAMPLES` 或采样间隔。
