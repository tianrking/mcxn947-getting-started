# TSI Touch Demo 详细说明

## 这个 Demo 测试什么

`tsi_touch` demo 用来验证 FRDM-MCXN947 板载 TOUCH PAD 的触摸检测。

它使用 MCXN947 的 TSI v6 外设，以自电容模式扫描 `TSI0_CH3`，读取原始 count，与 baseline 比较后判断是否触摸。

它重点学习：

- TSI 引脚需要配置为模拟功能，关闭数字输入 buffer。
- TSI 需要先做 self-cap 模式初始化和校准。
- 触摸判断本质是比较当前 count 和 baseline 的差值。
- 当前实现是轮询扫描，不是中断方式。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_TSI_TOUCH
```

然后重新编译、烧录。

## 硬件连接

| 项目 | 配置 |
| --- | --- |
| 触摸区域 | 板载 TOUCH PAD |
| MCU 引脚 | `P1_3` |
| TSI 通道 | `TSI0_CH3` |

`app.h` 中的宏：

```c
#define APP_TSI_TOUCH_BASE         TSI0
#define APP_TSI_TOUCH_CHANNEL      BOARD_TSI_ELECTRODE_1
#define APP_TSI_TOUCH_DELTA        25U
#define APP_TSI_TOUCH_SCAN_TIMEOUT 1000000U
```

当前阈值 `APP_TSI_TOUCH_DELTA = 25`，是根据实际测试轻触 delta 约 `-30`、明显触摸约 `-48` 调整出来的。

## 本 Demo 涉及的工程文件

- `src/demos/tsi_touch/tsi_touch_demo.c`
  - TSI 初始化、校准、扫描、触摸判断。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitTsiTouchPin()` 配置 `P1_3` 为 TSI 模拟输入。
- `board/cm33_core0/hardware_init.c`
  - 配置 TSI clock。
- `board/cm33_core0/app.h`
  - 定义 TSI base、channel、delta、timeout。

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.tsi_v6=y
```

说明：

- `driver.tsi_v6`：提供 `fsl_tsi_v6.h` 和 TSI v6 driver。
- FreeRTOS：提供轮询任务和扫描间隔。

## Pin Mux 配置

在 `pin_mux.c`：

```c
void APP_InitTsiTouchPin(void)
{
    CLOCK_EnableClock(kCLOCK_Port1);
    PORT_SetPinConfig(PORT1, 3U, &tsi_touch_pin_config);
}
```

关键配置：

- `P1_3` mux 使用 `kPORT_MuxAlt0`，对应模拟/TSI 功能。
- `kPORT_InputBufferDisable`，模拟触摸输入需要关闭数字输入 buffer。
- pull disable，避免内部上下拉影响电容测量。

`BOARD_InitBootPins()` 中已经调用：

```c
APP_InitTsiTouchPin();
```

所以工程启动时默认会配置 TSI touch pin。

## Clock 配置

在 `hardware_init.c`：

```c
CLOCK_SetupClk16KClocking(kCLOCK_Clk16KToVsys);
CLOCK_SetClkDiv(kCLOCK_DivTsiClk, 1u);
CLOCK_AttachClk(kCLK_IN_to_TSI);
```

说明：

- TSI 需要自己的扫描时钟。
- 当前配置参考 FRDM-MCXN947 TSI v6 self-cap 示例。

## 关键 API

### `TSI_GetSelfCapModeDefaultConfig(&config)`

获取自电容模式默认配置。默认参数通常可以先跑通 demo，再根据灵敏度和噪声微调。

### `TSI_InitSelfCapMode(APP_TSI_TOUCH_BASE, &config)`

把 TSI 初始化为 self-cap 模式。

### `TSI_EnableNoiseCancellation(base, false)`

当前 demo 关闭噪声消除，方便直观看原始 count。

实际产品中如果环境噪声较大，可以尝试启用并重新调阈值。

### `TSI_EnableHardwareTriggerScan(base, false)`

当前 demo 使用软件触发扫描。

如果改成硬件触发，可由 timer 或其他触发源周期触发 TSI scan。

### `TSI_EnableModule(base, true)`

使能 TSI 模块。

### `TSI_SelfCapCalibrate(base, &calibration)`

校准 baseline。校准时不要触摸 touch pad，否则 baseline 会偏移，后续判断会不准。

### `TSI_SetSelfCapMeasuredChannel(base, channel)`

选择扫描通道，这里是 `TSI0_CH3`。

### `TSI_StartSoftwareTrigger(base)`

启动一次软件扫描。

### `TSI_GetStatusFlags(base)`

等待 `kTSI_EndOfScanFlag` 表示扫描完成。

### `TSI_GetCounter(base)`

读取本次扫描 count。

## 触摸判断逻辑

启动时：

1. 初始化 TSI。
2. 校准得到 `baseline`。
3. 计算阈值窗口：

```c
low_threshold  = baseline - APP_TSI_TOUCH_DELTA;
high_threshold = baseline + APP_TSI_TOUCH_DELTA;
```

运行时：

1. 扫描得到 `count`。
2. 计算 `delta_abs = abs(count - baseline)`。
3. 如果 `delta_abs >= APP_TSI_TOUCH_DELTA`，认为原始触摸成立。
4. 连续满足 `TSI_TOUCH_DEBOUNCE_COUNT` 次后，确认 touched。

当前实际板子观察到触摸时 count 会下降，所以串口常见：

```text
TSI count=1191, delta=-33, touched=1
TSI count=1176, delta=-48, touched=1
```

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 复位后不要立刻触摸，让它先完成 baseline 校准。
4. 轻触 TOUCH PAD。
5. 观察 `count`、`delta`、`touched`。

## 预期现象

未触摸：

```text
TSI count=1224, delta=+0, touched=0
```

轻触：

```text
TSI count=1192, delta=-32, touched=1
```

明显触摸：

```text
TSI count=1176, delta=-48, touched=1
```

## 可自定义项

- 修改触摸阈值：

```c
#define APP_TSI_TOUCH_DELTA 25U
```

- 修改消抖次数：

```c
#define TSI_TOUCH_DEBOUNCE_COUNT 2U
```

- 修改扫描周期：

```c
vTaskDelay(pdMS_TO_TICKS(250));
```

- 改中断方式：
  - 使用 TSI interrupt。
  - 启用对应 NVIC IRQ。
  - 处理 scan complete flag。

## 常见问题

- `delta` 出现 `4294967295`：这是无符号数下溢显示问题，应使用有符号或正负号打印。
- 一直 touched：复位时可能手碰着触摸区，baseline 校准错了。
- 轻触不触发：减小 `APP_TSI_TOUCH_DELTA`，例如从 25 改到 20。
- 抖动误触发：增大阈值或消抖次数。
