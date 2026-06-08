# TSI Touch Demo

## 作用

这个 demo 用来验证板载 Touch Pad 的 TSI 触摸检测。

程序会读取 TSI 原始计数值，并计算相对基准值的 delta。当触摸导致计数下降超过阈值时，判断为 touched。

## 硬件连接

- 触摸区域: TOUCH PAD
- MCU 引脚: `P1_3`
- TSI 通道: `TSI0_CH3`

## 如何启用

在 `src/app_demo_config.h` 中选择:

```c
#define APP_DEMO_SELECT APP_DEMO_TSI_TOUCH
```

然后重新编译、烧录程序。

## 测试方法

1. 打开调试串口，参数为 `115200 8N1`。
2. 复位开发板。
3. 轻轻触摸 TOUCH PAD。
4. 观察 `count`、`delta` 和 `touched`。

## 预期现象

未触摸时 delta 通常接近 0。触摸时 count 会下降，delta 会变成负数。

实际验证中，轻触大约可能出现:

```text
TSI count=1191, delta=-33, touched=1
TSI count=1176, delta=-48, touched=1
```

## 注意事项

- 当前 demo 是轮询方式，不是 TSI 中断方式。
- 阈值当前按轻触现象调到约 `25` 左右，轻触 delta 大约 `-30` 就可以识别。
- 如果看到 `4294967295` 这类很大的 delta，通常是无符号数下溢显示问题，应使用有符号 delta 打印和判断。
