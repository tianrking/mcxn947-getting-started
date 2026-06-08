# FlexSPI W25Q64 Demo

## 作用

这个 demo 用来验证 FRDM-MCXN947 板载外部 QSPI Flash 是否可以通过 FlexSPI 正常读写。

程序会读取 JEDEC ID，擦除测试扇区，写入测试数据，再读取验证，最后再次擦除并确认数据恢复为 `0xff`。

## 硬件连接

板载 Flash 器件:

- 器件: U8 Winbond `W25Q64JVSSIQ`
- 容量: 64 Mbit，也就是 8 MB
- 接口: FlexSPI0 Port A QSPI

使用的 MCU 引脚:

- `PIO3_0`: SS0
- `PIO3_6`: DQS / sample feedback
- `PIO3_7`: SCLK
- `PIO3_8`: IO0
- `PIO3_9`: IO1
- `PIO3_10`: IO2
- `PIO3_11`: IO3

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_FLEXSPI_W25Q64
```

然后重新编译、烧录程序。

## 测试内容

程序测试固定的最后一个扇区:

- 测试偏移: `0x7ff000`
- 扇区大小: `4096` bytes
- 这个扇区会被擦除

测试流程:

1. 读取 JEDEC ID。
2. 擦除测试扇区。
3. 确认擦除后内容为 `0xff`。
4. 写入循环数据 `11 22 33 44 55 66 77 88 99`。
5. 读取前 64 字节并打印。
6. 比较读回数据和写入数据。
7. 再次擦除扇区。
8. 再次读取确认已经擦除。

## 预期现象

串口可以看到类似输出:

```text
JEDEC ID: 0xef 0x40 0x17
Erasing sector...
Erase verify OK.
Programming pattern to flash:
11 22 33 44 55 66 77 88 99 ...
Program/read verify OK.
Erasing sector again...
Erase verify OK.
FlexSPI W25Q64 test PASS.
```

## 注意事项

- 这个 demo 会擦除 `0x7ff000` 所在扇区，请不要把重要数据放在这个测试扇区。
- 这个 demo 使用板载 FlexSPI Flash，不是普通 LPSPI 外接设备。
- 如果 JEDEC ID 不正确，优先检查 pin mux、FlexSPI 时钟和板卡是否为默认焊接 U8。
