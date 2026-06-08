# Idle Demo 详细说明

## 这个 Demo 测试什么

`idle` 是整个工程里最小的 FreeRTOS 任务 demo，用来确认以下基础链路是正常的：

- 工程可以启动到 `main.c`。
- `BOARD_InitHardware()` 已完成板级初始化。
- FreeRTOS scheduler 可以正常运行。
- 调试串口 `PRINTF` 可以正常输出。
- `vTaskDelay()` 可以正常让任务周期运行。

它不控制任何外设，也不依赖额外硬件。调试新外设前，如果不确定工程基础环境是否正常，可以先切到这个 demo 做基准验证。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_IDLE
```

然后重新编译、烧录。

## 本 Demo 涉及的工程文件

- `src/main.c`
  - 根据 `APP_DEMO_SELECT` 创建 `idle_demo_task`。
- `src/app_demo_config.h`
  - 定义 `APP_DEMO_IDLE` 和当前选择项。
- `src/demos/idle/idle_demo.c`
  - demo 任务实现。
- `board/cm33_core0/hardware_init.c`
  - 初始化调试串口时钟和板级硬件。

## prj.conf 依赖

本 demo 至少需要 FreeRTOS：

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
```

说明：

- `freertos-kernel`：提供任务调度、延时、队列等 FreeRTOS 基础能力。
- `heap_4`：提供 FreeRTOS 动态内存分配，`xTaskCreate()` 会用到 heap。
- `cm33_non_trustzone`：匹配当前 MCXN947 cm33_core0 非 TrustZone 工程。

调试串口由 board/debug console 相关 SDK 配置和板级初始化提供，不在这个 demo 自己的代码里单独初始化。

## Pin Mux 和 Clock

本 demo 不新增专用 pin mux。

但是它依赖调试串口日志，所以 `BOARD_InitHardware()` 中的这部分仍然重要：

```c
CLOCK_SetClkDiv(kCLOCK_DivFlexcom4Clk, 1u);
CLOCK_AttachClk(BOARD_DEBUG_UART_CLK_ATTACH);
BOARD_InitDebugConsole();
```

当前工程的调试串口使用 LP_FLEXCOMM4，对应板载调试虚拟串口。

## 关键 API

### `PRINTF(...)`

来自 `fsl_debug_console.h`，把日志输出到调试串口。它类似标准 C 的 `printf`，但在嵌入式工程里格式支持可能比完整 libc 少。

建议：

- 优先使用 `%d`、`%u`、`%x`。
- 避免依赖复杂格式，例如 `%ld`、宽度填充等，lite printf 下可能不支持。

### `vTaskDelay(pdMS_TO_TICKS(ms))`

来自 FreeRTOS：

- `pdMS_TO_TICKS(1000)` 把 1000 ms 转为 FreeRTOS tick。
- `vTaskDelay()` 让当前任务进入 Blocked 状态，把 CPU 让给其他任务。

## 测试方法

1. 打开调试串口，参数 `115200 8N1`。
2. 烧录并复位开发板。
3. 观察串口输出。

## 预期现象

串口每秒打印一次：

```text
Idle demo. Select a demo in app_demo_config.h.
```

## 可自定义项

- 如果想改打印周期，修改 `idle_demo.c` 中：

```c
vTaskDelay(pdMS_TO_TICKS(1000));
```

- 如果想把它作为新 demo 模板，可以保留 `for (;;)` 主循环和 `vTaskDelay()` 结构。

## 常见问题

- 如果没有任何串口输出，先确认串口号和波特率是否正确。
- 如果工程进不了任务，检查 `main.c` 是否成功创建 task，以及 FreeRTOS heap 是否足够。
- 如果只想验证串口，不要选择复杂外设 demo，先从 `APP_DEMO_IDLE` 开始。
