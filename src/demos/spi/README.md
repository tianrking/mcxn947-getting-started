# SPI Demo

## 作用

这个 demo 用来验证通用 LPSPI 主机发送和接收。

程序会周期性发送 JEDEC ID 命令 `0x9f 0x00 0x00 0x00`，并打印收到的 4 字节数据。

## 硬件连接

使用外部扩展接口上的 LPSPI1:

- SOUT: `FC1_P0 / J2-8`
- SCK: `FC1_P1 / J2-12`
- SIN: `FC1_P2 / J2-10`
- PCS0: `FC1_P3 / J2-6`

需要外接 SPI 从设备，例如 SPI Flash，并保证电源和 GND 正确连接。

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_SPI
```

然后重新编译、烧录程序。

## 测试方法

1. 将外部 SPI 设备连接到 LPSPI1 对应引脚。
2. 打开调试串口，参数为 `115200 8N1`。
3. 复位开发板。
4. 观察发送和接收数据。

## 预期现象

如果外接 SPI Flash 支持 JEDEC ID 命令，串口会打印有效的厂商 ID 和器件 ID。

如果没有外接设备，读回数据通常可能是 `0x00` 或 `0xff`。

## 注意事项

- 这个 demo 是外部 LPSPI 接口测试。
- 板载 W25Q64 QSPI Flash 不走这个 LPSPI demo，请使用 `flexspi_w25q64`。
- SPI 需要确认模式、频率、片选极性和接线是否与从设备匹配。
