# 架构

> 逐模块、逐文件、协议字段级的清单在 [`../README.md`](../README.md) 的「仓库地图」「协议」「生产者库逐文件」「mutter 后端逐文件」四节。本文只讲为什么这样分层。

四段，一段一责任，任何一段坏掉都表现为「黑屏 / 闪屏 / 指针乱飞」，所以每段都有独立判据。

| 段 | 位置 | 责任 | 失败表现 |
|---|---|---|---|
| 生产者（producer） | guest，跑在 mutter 内部（`mutter-46.2-huskwd.patch`） | 把合成结果渲进宿主提供的 dma-buf，交回 fence | 无帧 / 帧花 |
| 中转（daemon） | 宿主应用进程内线程（`libdisplay_daemon`） | 收生产者连接，`SCM_RIGHTS` 传 fd | 连不上 → mutter 直接 139 |
| 消费（consumer） | 宿主应用进程（`libdisplay_consumer`） | 选缓冲、等 fence、包成 `AHardwareBuffer` | 有帧不上屏 |
| 上屏 | 宿主（`ASurfaceControl` / `ASurfaceTransaction`） | `setBuffer` + `setZOrder` 交给 SurfaceFlinger | 闪屏 / 黑层轮换 |

## 缓冲环

- 环由宿主分配（`AHardwareBuffer`，linear 布局，CPU 可见），宽度向上对齐到 16px。
- **单缓冲**（`RING_BUFS = 1`）：多缓冲时生产者只写一块，其余常黑，消费者轮换即闪屏（W5）。
- 刷新率协商走 `set_screen_info`，单位**毫赫兹**（W2）。

## 输入通道

`push_input_event` 一条队列，五种事件：`TOUCH`、`KEY`、`POINTER_MOTION`、`POINTER_BUTTON`、`POINTER_AXIS`。

- 指针移动同时携带**绝对位置**与**相对位移**（mutter 侧 `notify_absolute_relative_motion`，W10）。
- 滚轮同时携带连续值与 `discrete` 格数（W11）；一格 = 10 连续单位。
- 坐标按**缓冲像素**传，mutter 侧 `map_input_coordinates()` 再换设备坐标。

## 为什么不能用 uinput

应用域 `untrusted_app` 拿不到 `/dev/input`，也造不出 `/dev/uinput` 字符设备；libinput 这条路在应用内不存在。
协议自带虚拟输入设备是唯一解，也因此 `keyboard` 需要单独接（目前未接）。
