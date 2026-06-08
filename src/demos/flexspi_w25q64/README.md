# FlexSPI W25Q64 Demo 详细说明

## 这个 Demo 测试什么

`flexspi_w25q64` demo 用来验证 FRDM-MCXN947 板载外部 QSPI NOR Flash 的 FlexSPI 读、写、擦除能力。

板载默认焊接的是 U8 Winbond `W25Q64JVSSIQ`，容量 64 Mbit，也就是 8 MB。demo 会：

1. 初始化 FlexSPI0 和 QSPI 引脚。
2. 读取 JEDEC ID。
3. 擦除最后一个 4 KB sector。
4. 验证擦除后全是 `0xff`。
5. 写入一页 256 bytes 测试数据。
6. 读取并比较。
7. 再次擦除，确认清除成功。

它重点学习：

- FlexSPI 不是普通 SPI，它通过 LUT 描述 Flash 命令序列。
- NOR Flash 写入前必须先 Write Enable。
- NOR Flash 擦除后默认值是 `0xff`。
- Page program 只能把 bit 从 1 写成 0，重新写前需要 erase。
- 板载 W25Q64 应使用 FlexSPI，不是 LPSPI。

## 如何启用

修改 `src/app_demo_config.h`：

```c
#define APP_DEMO_SELECT APP_DEMO_FLEXSPI_W25Q64
```

然后重新编译、烧录。

## 硬件连接

板载器件：

| 项目 | 配置 |
| --- | --- |
| 器件 | U8 Winbond W25Q64JVSSIQ |
| 容量 | 64 Mbit / 8 MB |
| 接口 | FlexSPI0 Port A QSPI |
| 供电 | 3.3 V |

引脚：

| 信号 | MCU 引脚 |
| --- | --- |
| SS0 | `PIO3_0` |
| DQS / sample feedback | `PIO3_6` |
| SCLK | `PIO3_7` |
| IO0 | `PIO3_8` |
| IO1 | `PIO3_9` |
| IO2 | `PIO3_10` |
| IO3 | `PIO3_11` |

`app.h` 中：

```c
#define APP_FLEXSPI_NOR_BASE             FLEXSPI0
#define APP_FLEXSPI_NOR_PORT             kFLEXSPI_PortA1
#define APP_FLEXSPI_NOR_SIZE_BYTES       (8U * 1024U * 1024U)
#define APP_FLEXSPI_NOR_SECTOR_SIZE      0x1000U
#define APP_FLEXSPI_NOR_PAGE_SIZE        256U
#define APP_FLEXSPI_NOR_TEST_OFFSET      (APP_FLEXSPI_NOR_SIZE_BYTES - APP_FLEXSPI_NOR_SECTOR_SIZE)
#define APP_FLEXSPI_NOR_ROOT_CLOCK_HZ    75000000U
```

测试扇区：

```text
offset = 0x7ff000
size   = 4096 bytes
```

## 本 Demo 涉及的工程文件

- `src/demos/flexspi_w25q64/flexspi_w25q64_demo.c`
  - FlexSPI 初始化、LUT、读 ID、擦除、写入、读取验证。
- `board/cm33_core0/pin_mux.c`
  - `APP_InitFlexspiNorPins()` 配置 FlexSPI0 Port A 引脚。
- `board/cm33_core0/app.h`
  - 定义 FlexSPI base、port、容量、页大小、扇区大小。
- SDK driver：
  - `fsl_flexspi.h`

## prj.conf 依赖

```conf
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.heap_4=y
CONFIG_MCUX_COMPONENT_middleware.freertos-kernel.cm33_non_trustzone=y
CONFIG_MCUX_COMPONENT_driver.flexspi=y
```

说明：

- `driver.flexspi`：提供 FlexSPI driver 和 transfer API。
- FreeRTOS：demo task 和擦写间隔。

## Pin Mux 配置

在 `pin_mux.c`：

```c
void APP_InitFlexspiNorPins(void)
{
    CLOCK_EnableClock(kCLOCK_Port3);
    PORT_SetPinConfig(PORT3, 0U, &flexspi_pin_config);
    PORT_SetPinConfig(PORT3, 6U, &flexspi_pin_config);
    PORT_SetPinConfig(PORT3, 7U, &flexspi_pin_config);
    PORT_SetPinConfig(PORT3, 8U, &flexspi_pin_config);
    PORT_SetPinConfig(PORT3, 9U, &flexspi_pin_config);
    PORT_SetPinConfig(PORT3, 10U, &flexspi_data2_data3_config);
    PORT_SetPinConfig(PORT3, 11U, &flexspi_data2_data3_config);
}
```

关键配置：

- mux 使用 `kPORT_MuxAlt8`，对应 FlexSPI。
- IO2/IO3 配置了 pull up，因为 QSPI Flash 的 WP#/HOLD# 复用在这些线上，空闲时需要保持高。

## Clock 配置

demo 初始化时：

```c
CLOCK_SetClkDiv(kCLOCK_DivFlexspiClk, 2U);
CLOCK_AttachClk(kPLL0_to_FLEXSPI);
```

并在 device config 中声明：

```c
.flexspiRootClk = APP_FLEXSPI_NOR_ROOT_CLOCK_HZ
```

当前按 75 MHz root clock 配置。

## FlexSPI LUT 是什么

FlexSPI 不是像 LPSPI 那样手动发每个字节。它需要用 LUT 描述一条 Flash 命令序列，例如：

```c
FLEXSPI_LUT_SEQ(kFLEXSPI_Command_SDR, kFLEXSPI_1PAD, 0x03,
                kFLEXSPI_Command_RADDR_SDR, kFLEXSPI_1PAD, 0x18)
```

这表示：

1. 发送命令 `0x03`。
2. 发送 24-bit 地址。
3. 后续进入 read data 阶段。

本 demo 定义了这些 LUT index：

| LUT index | 命令 | 作用 |
| --- | --- | --- |
| `NOR_LUT_SEQ_IDX_READ` | `0x03` | 标准读 |
| `NOR_LUT_SEQ_IDX_READ_STATUS` | `0x05` | 读状态寄存器 |
| `NOR_LUT_SEQ_IDX_WRITE_ENABLE` | `0x06` | 写使能 |
| `NOR_LUT_SEQ_IDX_READ_ID` | `0x9F` | 读 JEDEC ID |
| `NOR_LUT_SEQ_IDX_ERASE_SECTOR` | `0x20` | 4 KB sector erase |
| `NOR_LUT_SEQ_IDX_PAGE_PROGRAM` | `0x02` | page program |
| `NOR_LUT_SEQ_IDX_RESET_ENABLE` | `0x66` | reset enable |
| `NOR_LUT_SEQ_IDX_RESET_MEMORY` | `0x99` | reset memory |

## 关键 API

### `FLEXSPI_GetDefaultConfig(&config)`

获取默认 FlexSPI 配置。

本 demo 修改：

```c
config.rxSampleClock = kFLEXSPI_ReadSampleClkLoopbackFromDqsPad;
config.ahbConfig.enableAHBPrefetch = false;
config.ahbConfig.enableAHBBufferable = false;
config.ahbConfig.enableReadAddressOpt = false;
config.ahbConfig.enableAHBCachable = false;
```

### `FLEXSPI_Init(base, &config)`

初始化 FlexSPI0。

### `FLEXSPI_SetFlashConfig(base, &deviceConfig, port)`

设置 Flash 时序、大小、读写序列等设备配置。

### `FLEXSPI_UpdateLUT(base, 0, lut, length)`

把 LUT 写入 FlexSPI。

### `FLEXSPI_TransferBlocking(base, &transfer)`

执行命令、读、写 transfer。

`transfer.cmdType` 常用：

- `kFLEXSPI_Command`
- `kFLEXSPI_Read`
- `kFLEXSPI_Write`

### `FLEXSPI_SoftwareReset(base)`

更新 LUT 或配置后复位 FlexSPI 内部状态。

## Flash 擦写流程

### 读 JEDEC ID

发送 `0x9F`，读 3 字节。

W25Q64JV 常见：

```text
0xef 0x40 0x17
```

其中 `0xef` 是 Winbond manufacturer ID。

### 擦除扇区

流程：

1. `Write Enable (0x06)`。
2. `Sector Erase (0x20 + 24-bit address)`。
3. 轮询 status register bit0，等待 BUSY 清零。
4. 读回验证全是 `0xff`。

### 写入一页

流程：

1. 准备 256 bytes buffer。
2. `Write Enable (0x06)`。
3. `Page Program (0x02 + 24-bit address + data)`。
4. 轮询 BUSY。
5. 读回比较。

当前写入循环 pattern：

```text
11 22 33 44 55 66 77 88 99
```

## 测试方法

1. 打开串口，`115200 8N1`。
2. 烧录并复位。
3. 观察 JEDEC ID、擦除、写入、读回、再次擦除结果。

## 预期现象

成功时：

```text
FlexSPI W25Q64 external flash demo.
Pins: PIO3_0=SS0, PIO3_6=DQS, PIO3_7=SCLK, PIO3_8..PIO3_11=IO0..IO3.
Test sector offset=0x7ff000, size=4096 bytes. This demo erases that sector.
JEDEC ID: 0xef 0x40 0x17
Erasing sector...
Erase verify OK.
Programming one page with repeating pattern:
11 22 33 44 55 66 77 88 99
Program/read verify OK.
Read first 64 bytes after program:
11 22 33 44 55 66 77 88 99 ...
Erasing sector again to clear data...
Read first 64 bytes after clear/erase:
ff ff ff ff ...
Clear/erase verify OK. Flash erased state is 0xff.
FlexSPI W25Q64 test PASS.
```

## 可自定义项

- 修改测试扇区：

```c
#define APP_FLEXSPI_NOR_TEST_OFFSET ...
```

注意不要擦除保存重要数据的区域。

- 修改写入 pattern：

```c
static const uint8_t s_demoPattern[] = {0x11U, 0x22U, ...};
```

- 改成 quad read/page program：
  - 需要查 W25Q64 datasheet。
  - 增加 QE bit 配置。
  - 修改 LUT 为 4-pad 数据阶段。

## 常见问题

- JEDEC ID 不是 `0xef 0x40 0x17`：检查板子是否焊接 U8 W25Q64，pin mux 和 clock 是否正确。
- 擦除后不是 `0xff`：可能擦除失败、地址不对、BUSY 没等完。
- 写入失败：确认每次 erase/program 前都调用了 Write Enable。
- 不要把这个 demo 当普通 SPI demo，它使用的是 FlexSPI/QSPI。
