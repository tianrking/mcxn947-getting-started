# GPIO Demo 详细说明

## 这个 Demo 测试什么

`gpio` demo 用来验证最基础的 GPIO 输出控制。它把 D2 RGB LED 的红色通道配置成 GPIO 输出，然后周期性翻转电平，让红色 LED 闪烁。

这个 demo 重点学习：

- GPIO 引脚需要先做 pin mux，选择 GPIO 功能。
- GPIO 输出需要调用 `GPIO_PinInit()` 设置方向。
- 可以用 `GPIO_PortToggle()` 原子翻转端口输出。
- 板载 RGB LED 是低电平有效，输出 `0` 才是点亮。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_GPIO
```

然后重新编译、烧录。

## 硬件连接

D2 RGB LED 红色通道：

| 项目 | 配置 |
| --- | --- |
| LED | D2 Red |
| MCU 引脚 | `P0_10` |
| GPIO | `GPIO0` pin `10` |
| 有效电平 | 低电平有效 |

低电平有效的意思：

```text
GPIO 输出 0 -> LED 亮
GPIO 输出 1 -> LED 灭
```

## 本 Demo 涉及的工程文件

- `src/demos/gpio/gpio_demo.c`
  - demo 主逻辑。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitRedLedGpioPin()` 配置 `P0_10` 为 GPIO。
- `board/cm33_core0/app.h`
  - 声明 `APP_InitRedLedGpioPin()`。
- SDK/board 的 `board.h`
  - 提供 `BOARD_LED_RED_GPIO`、`BOARD_LED_RED_GPIO_PIN`、`LOGIC_LED_ON/OFF` 等板级宏。

## prj.conf 依赖

本 demo 需要：

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.gpio=y
```

说明：

- `driver.gpio`：提供 `fsl_gpio.h`、`GPIO_PinInit()`、`GPIO_PortToggle()` 等 GPIO driver。
- FreeRTOS 组件：提供任务和延时。

如果单独裁剪工程，只跑这个 demo，至少保留以上几项。

## Pin Mux 配置

在 `board/cm33_core0/pin_mux.c`：

```c
void APP_InitRedLedGpioPin(void)
{
    CLOCK_EnableClock(kCLOCK_Port0);
    PORT_SetPinConfig(PORT0, 10U, &red_led_gpio_pin_config);
}
```

关键配置：

- `PORT0` clock 需要打开。
- `P0_10` mux 选择 `kPORT_MuxAlt0`，也就是 GPIO。
- digital input buffer enable 对 GPIO 输出不是核心要求，但当前配置启用。
- open drain disable，普通推挽 GPIO 输出。

## Clock 配置

GPIO 本身主要依赖 PORT/GPIO 时钟。`APP_InitRedLedGpioPin()` 内部打开了 `kCLOCK_Port0`。

调试串口时钟在 `BOARD_InitHardware()` 中初始化，用于打印日志。

## 关键 API

### `GPIO_PinInit(GPIO_Type *base, uint32_t pin, const gpio_pin_config_t *config)`

初始化某个 GPIO pin 的方向和初始输出值。

本 demo：

```c
gpio_pin_config_t led_config = {
    kGPIO_DigitalOutput,
    1U,
};
GPIO_PinInit(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN, &led_config);
```

解释：

- `kGPIO_DigitalOutput`：设置为输出。
- `1U`：初始输出高电平，红灯先灭。

### `GPIO_PortToggle(GPIO_Type *base, uint32_t mask)`

翻转一个或多个 GPIO 输出位。

本 demo：

```c
GPIO_PortToggle(BOARD_LED_RED_GPIO, 1UL << BOARD_LED_RED_GPIO_PIN);
```

优点：

- 通过 mask 操作端口位。
- 不影响同一 GPIO port 上其他未选中的 pin。

## 测试方法

1. 打开调试串口，`115200 8N1`。
2. 烧录并复位开发板。
3. 观察 D2 红色 LED。

## 预期现象

- D2 红色 LED 每 500 ms 翻转一次。
- 串口周期性打印：

```text
GPIO red LED toggled.
```

## 可自定义项

- 改闪烁速度：

```c
vTaskDelay(pdMS_TO_TICKS(500));
```

- 改控制的 LED：
  - pin mux 中换成其他 GPIO 引脚。
  - GPIO 宏换成对应 GPIO base 和 pin。

## 常见问题

- LED 不亮：确认 RGB LED 是低电平有效，不要把 `1` 当作亮。
- 没有反应：确认当前选中 `APP_DEMO_GPIO`，并重新编译烧录。
- 如果同一时间跑了 PWM/RGB demo，可能复用了 `P0_10`，本工程设计为一次只运行一个 demo。
