# RGB LED Demo 详细说明

## 这个 Demo 测试什么

`rgb_led` demo 使用 GPIO 数字输出控制板载 D2 RGB LED 的红、绿、蓝三个通道，并结合 SW2/WAKEUP 按键切换颜色。

它重点学习：

- 三个 GPIO 输出如何组合成 RGB 颜色。
- 低电平有效 LED 的逻辑控制。
- 一个输入按键如何控制输出状态。
- 数字 RGB 只能得到 `2^3 = 8` 种颜色。

如果想做更多亮度和混色，请看 `rgb_pwm_led` demo。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_RGB_LED
```

然后重新编译、烧录。

## 硬件连接

D2 RGB LED：

| 颜色 | MCU 引脚 | GPIO |
| --- | --- | --- |
| Red | `P0_10` | `GPIO0` pin `10` |
| Green | `P0_27` | `GPIO0` pin `27` |
| Blue | `P1_2` | `GPIO1` pin `2` |

SW2/WAKEUP：

| 项目 | 配置 |
| --- | --- |
| MCU 引脚 | `PIO0_23` |
| GPIO | `GPIO0` pin `23` |
| 有效电平 | 低电平有效 |

D2 RGB LED 也是低电平有效：

```text
GPIO 输出 0 -> 对应颜色亮
GPIO 输出 1 -> 对应颜色灭
```

## 本 Demo 涉及的工程文件

- `src/demos/rgb_led/rgb_led_demo.c`
  - RGB 颜色表、按键读取、颜色切换。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitRgbLedPins()` 配置 RGB 三个引脚为 GPIO。
  - `APP_InitWakeupButtonGpioPin()` 配置 SW2 为 GPIO 输入。
- `board/cm33_core0/app.h`
  - 定义 SW2 相关宏。
- SDK/board 的 `board.h`
  - 提供 RGB LED 的 GPIO 宏和 `LOGIC_LED_ON/OFF`。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.gpio=y
```

说明：

- `driver.gpio`：RGB LED 输出和 SW2 输入都需要 GPIO driver。
- FreeRTOS：提供任务循环和延时。

## Pin Mux 配置

RGB LED：

```c
void APP_InitRgbLedPins(void)
{
    CLOCK_EnableClock(kCLOCK_Port0);
    CLOCK_EnableClock(kCLOCK_Port1);
    PORT_SetPinConfig(PORT0, 10U, &rgb_led_gpio_pin_config);
    PORT_SetPinConfig(PORT0, 27U, &rgb_led_gpio_pin_config);
    PORT_SetPinConfig(PORT1, 2U, &rgb_led_gpio_pin_config);
}
```

SW2：

```c
void APP_InitWakeupButtonGpioPin(void)
{
    CLOCK_EnableClock(kCLOCK_Port0);
    PORT_SetPinConfig(PORT0, 23U, &wakeup_button_pin_config);
}
```

关键点：

- LED 引脚 mux 使用 `kPORT_MuxAlt0`，作为 GPIO。
- SW2 引脚 mux 也使用 `kPORT_MuxAlt0`。
- RGB 需要 `PORT0` 和 `PORT1` 两个 port clock。

## Clock 配置

本 demo 不使用 CTIMER/PWM，只使用 GPIO。

需要：

- `APP_InitRgbLedPins()` 打开 `PORT0`、`PORT1` clock。
- `APP_InitWakeupButtonGpioPin()` 打开 `PORT0` clock。
- 调试串口 clock 由 `BOARD_InitHardware()` 初始化。

## 关键 API

### `GPIO_PinInit(...)`

初始化 RGB LED 三个输出和 SW2 输入。

LED 输出配置：

```c
gpio_pin_config_t led_config = {
    kGPIO_DigitalOutput,
    LOGIC_LED_OFF,
};
```

按键输入配置：

```c
gpio_pin_config_t input_config = {
    kGPIO_DigitalInput,
    0U,
};
```

### `GPIO_PinWrite(...)`

控制单个 LED 通道：

```c
GPIO_PinWrite(BOARD_LED_RED_GPIO, BOARD_LED_RED_GPIO_PIN,
              red ? LOGIC_LED_ON : LOGIC_LED_OFF);
```

这里的 `red` 是逻辑亮灭，底层会映射到实际电平。

### `GPIO_PinRead(...)`

读取 SW2：

```c
uint32_t sample = GPIO_PinRead(APP_WAKEUP_BUTTON_GPIO, APP_WAKEUP_BUTTON_GPIO_PIN);
```

## 颜色逻辑

RGB 三个通道每个只有开/关，所以共有 8 种组合：

| R | G | B | 颜色 |
| --- | --- | --- | --- |
| 0 | 0 | 0 | off |
| 1 | 0 | 0 | red |
| 0 | 1 | 0 | green |
| 0 | 0 | 1 | blue |
| 1 | 1 | 0 | yellow |
| 0 | 1 | 1 | cyan |
| 1 | 0 | 1 | magenta/purple |
| 1 | 1 | 1 | white |

注意表里的 `1` 表示逻辑点亮，不是 GPIO 输出高电平。

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 按住 SW2/WAKEUP。
4. 观察 D2 RGB LED 颜色变化。

## 预期现象

- 按住 SW2 时，每隔约 500 ms 切换一次颜色。
- 松开 SW2 后，颜色停在当前状态。
- 串口会打印当前颜色名。

## 可自定义项

- 修改颜色切换速度：

```c
#define RGB_LED_STEP_INTERVAL_MS 500U
```

- 修改颜色表：
  - 在 `rgb_led_demo.c` 中调整 `colors[]`。

- 改成自动循环：
  - 去掉 SW2 判断，让主循环固定时间切换颜色。

## 常见问题

- 只有 8 种颜色是正常的，因为这是 GPIO 数字控制。
- 想调亮度必须使用 PWM，也就是 `rgb_pwm_led`。
- LED 颜色反了或不亮，优先检查低电平有效逻辑。
