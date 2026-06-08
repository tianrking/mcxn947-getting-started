# nxp_base_01

`nxp_base_01` 是一个面向 FRDM-MCXN947 / MCXN947 的独立 FreeRTOS 外设验证工程。项目把每个外设功能拆成独立 demo，通过 `src/app_demo_config.h` 选择当前要运行的 demo。

根目录 README 只放项目总览和文档入口；每个 demo 的详细说明、测试步骤和预期现象都放在对应 demo 目录下的 `README.md`。

## 项目结构

```text
.
+-- board/cm33_core0/          # 板级初始化、pin mux、硬件初始化
+-- src/                       # 应用入口和 demo 选择
|   +-- app_demo_config.h      # 当前 demo 选择
|   +-- demos/                 # 每个外设一个独立 demo 目录
+-- CMakeLists.txt
+-- CMakePresets.json
+-- mcux_include.json
+-- prj.conf                   # MCUX SDK 组件选择
+-- assign_io.md               # 板卡 IO/接口资料整理
```

## 编译

首次配置或修改了 CMake/SDK 组件后，建议执行:

```powershell
cmake --preset debug
cmake --build F:\nxp_base\nxp_base_01\debug
```

如果只改了 `.c` 或 `.h` 文件，通常只需要:

```powershell
cmake --build F:\nxp_base\nxp_base_01\debug
```

输出文件位于:

```text
debug/nxp_base_01_cm33_core0.elf
debug/nxp_base_01_cm33_core0.bin
```

## 切换 Demo

编辑 [src/app_demo_config.h](src/app_demo_config.h)，修改:

```c
#define APP_DEMO_SELECT APP_DEMO_UART_COMMAND
```

例如切换到 TSI 触摸 demo:

```c
#define APP_DEMO_SELECT APP_DEMO_TSI_TOUCH
```

修改后重新编译、烧录即可。

## 串口

大部分 demo 使用板载调试串口输出日志:

- 波特率: `115200`
- 数据位: `8`
- 校验: `N`
- 停止位: `1`

## Demo 文档入口

| Demo | 文档 | 简要说明 |
| --- | --- | --- |
| `APP_DEMO_IDLE` | [idle](src/demos/idle/README.md) | FreeRTOS 基础任务和串口日志验证 |
| `APP_DEMO_GPIO` | [gpio](src/demos/gpio/README.md) | GPIO 输出控制红色 LED |
| `APP_DEMO_BUTTON_GPIO` | [button_gpio](src/demos/button_gpio/README.md) | SW2/WAKEUP 按键输入和消抖 |
| `APP_DEMO_RGB_LED` | [rgb_led](src/demos/rgb_led/README.md) | RGB LED 普通 GPIO 数字控制 |
| `APP_DEMO_RGB_PWM_LED` | [rgb_pwm_led](src/demos/rgb_pwm_led/README.md) | RGB LED PWM 亮度和混色控制 |
| `APP_DEMO_PWM` | [pwm](src/demos/pwm/README.md) | CTIMER 单通道 PWM 输出 |
| `APP_DEMO_TIMER` | [timer](src/demos/timer/README.md) | CTIMER 基础计数 |
| `APP_DEMO_TSI_TOUCH` | [tsi_touch](src/demos/tsi_touch/README.md) | TSI Touch Pad 触摸检测 |
| `APP_DEMO_UART` | [uart](src/demos/uart/README.md) | 调试 UART 基础收发 |
| `APP_DEMO_UART_COMMAND` | [uart_command](src/demos/uart_command/README.md) | 串口命令路由和 RGB LED 控制 |
| `APP_DEMO_I2C` | [i2c](src/demos/i2c/README.md) | 外部 LPI2C 总线地址扫描 |
| `APP_DEMO_I2C_P3T1755` | [i2c_p3t1755](src/demos/i2c_p3t1755/README.md) | 板载 P3T1755 温度传感器 I2C 读取 |
| `APP_DEMO_I3C_P3T1755` | [i3c_p3t1755](src/demos/i3c_p3t1755/README.md) | 板载 P3T1755 温度传感器 I3C 读取 |
| `APP_DEMO_SPI` | [spi](src/demos/spi/README.md) | 外部 LPSPI 主机收发测试 |
| `APP_DEMO_FLEXSPI_W25Q64` | [flexspi_w25q64](src/demos/flexspi_w25q64/README.md) | 板载 W25Q64 QSPI Flash 读写擦除测试 |

## 新增 Demo 的建议

1. 在 `src/demos/<demo_name>/` 下放 demo 源文件。
2. 在 `src/app_demo_config.h` 中增加 demo ID。
3. 在 `src/main.c` 中增加 task 创建分支。
4. 如果需要新外设驱动，在 `prj.conf` 中启用对应 MCUX SDK 组件。
5. 如果需要新引脚或时钟，在 `board/cm33_core0/` 中补充 pin mux 和 clock 初始化。
6. 在 demo 目录中新增 `README.md`，说明用途、硬件连接、测试方法和预期现象。

## 当前默认 Demo

当前工程默认选择:

```c
#define APP_DEMO_SELECT APP_DEMO_UART_COMMAND
```

也就是串口命令路由 demo。烧录后可以在串口输入 `help` 查看命令列表。
