<!-- 首屏：标题、居中简介、徽章与站内导航。格式与 Husk 的 README 保持一致。 -->
<h1 align="center">HuskWD</h1>

<p align="center">
  <strong>Wayland 直连（WD）：把 guest 合成器画好的帧直接交给 Android 的 SurfaceFlinger。</strong><br>
  合成器留在 guest 里，Android 侧只认 BufferQueue；中间只搬 fd，不搬像素。
</p>

<p align="center">
  <img alt="Runtime: HuskWD" src="https://img.shields.io/badge/runtime-HuskWD-111827?style=flat-square">
  <img alt="Display: Wayland (WD)" src="https://img.shields.io/badge/display-Wayland%20WD-1F6FEB?style=flat-square">
  <img alt="GNOME 46 / mutter 46.2" src="https://img.shields.io/badge/mutter-46.2-4A86CF?style=flat-square&logo=gnome&logoColor=white">
  <img alt="Turnip + PanVK" src="https://img.shields.io/badge/GPU-Turnip%20%2B%20PanVK-7C3AED?style=flat-square">
  <img alt="Android ARM64" src="https://img.shields.io/badge/Platform-Android%20ARM64-3DDC84?style=flat-square&logo=android&logoColor=white">
  <img alt="Version 1.0.0" src="https://img.shields.io/badge/version-1.0.0-0F766E?style=flat-square">
  <img alt="License: GPL-3.0" src="https://img.shields.io/badge/License-GPL--3.0-B91C1C?style=flat-square">
</p>

<p align="center">
  <a href="README.md">简体中文</a> ·
  <a href="ROADMAP.md">路线图</a> ·
  <a href="LEDGER.md">总账</a> ·
  <a href="docs/STATUS.md">状态</a> ·
  <a href="docs/LIMITATIONS.md">限制</a> ·
  <a href="CHANGELOG.md">更新记录</a>
</p>

---

## 目录

- [概览](#概览)
- [两条链逐层拆开](#两条链逐层拆开)
- [发布形态](#发布形态)
- [产物里有什么](#产物里有什么)
- [仓库地图](#仓库地图)
- [协议](#协议)
- [生产者库逐文件](#生产者库逐文件)
- [mutter 后端逐文件](#mutter-后端逐文件)
- [宿主参考实现](#宿主参考实现)
- [构建、补丁与门禁](#构建补丁与门禁)
- [这里不做什么](#这里不做什么)
- [许可](#许可)

## 概览

为 [Husk](https://github.com/xishanp/husk) 运行时与 [LinuxHub Myth](https://github.com/xishanp/Linuxhub) 应用
之间那条链提供独立、可单测、可审计的源码仓库：**协议 + 中转 daemon + guest 生产者补丁 + 宿主侧上屏参考实现 + 输入通道语义**。

高通端（Adreno + KGSL + Turnip / zink）已在 OPPO PLE110 真机跑通并验收：进桌面、dock、顶栏、应用窗口、
鼠标、键盘、直接触摸。
天玑端（Mali + PanVK + kbase）在 RMX3357 / MT6893 / Mali-G77 真机跑通并验收：进桌面、60.69 fps、
指针与点击、`Xwayland :0` 接 X11 应用（`xterm` 上屏）、剪贴板双向、连续运行 ≥30 分钟无崩溃。
两条线共用同一套协议、同一个 mutter 后端，只差 GPU profile（`gpu-env`）与客人侧 Vulkan 驱动。

1.0 起，直接触摸直接进入 Mutter 原生 Clutter/Wayland touch 链路；Anland 只转发触摸事件并维护 slot/批次状态，不再做 X11 式指针仿真。

## 两条链逐层拆开

协议、中转 daemon、mutter 后端、宿主上屏代码**两个 SoC 共用同一份**。差别只在驱动与 gralloc 惯例。

### 高通 · Adreno（GPU 渲染 + 零拷贝上屏）

```text
LinuxHub 应用 SurfaceView        BufferQueue 分配 gralloc 缓冲
  → dma-buf fd 交给 guest        只传 fd，不传像素
  → WD producer 包成 EGLSurface
  → mutter / Clutter 渲染        zink → Turnip → KGSL（GPU）
  → fence 回传                    宿主知道这帧画完了
  → queueBuffer → SurfaceFlinger → 屏幕
```

### 天玑 · Mali（GPU 渲染 + 零拷贝上屏）

同一条链、同一个后端，驱动换成 **zink → PanVK → kbase**（rootfs `etc/husk/gpu-env`：
`GPU_FAMILY=mali-kbase`、`VK_ICD_FILENAMES=…/husk_panvk_guest.json`）。
真机取证：gnome-shell 进程 environ 是 `MESA_LOADER_DRIVER_OVERRIDE=zink` +
`GALLIUM_DRIVER=zink`，maps 里同时有 `libgallium`、`libvulkan.so`、`libvulkan_panfrost_husk.so`，
即 GL 走 zink 落到 PanVK 的 Mali 上，渲染在 GPU。

mutter 启动日志里的 `Created surfaceless renderer without GPU` 容易误读：它说的是
**没有 KMS/DRM 扫描输出**（拿不到 render node 直出，只能 offscreen 渲染再把缓冲交给生产者），
不是「软件渲染」。上屏那一段是零拷贝。

MTK 的 gralloc 给了 3 个 fd，像素在 `data[1]`，`data[0]` 是 gralloc 元数据；
写死 `data[0]` 在天玑必然让 guest 导入失败（这就是 0.1.8 修的 W29）。

## 发布形态

按 SoC 出两个产物，**不用分支**：

| 产物 | SoC / 驱动链 | 状态 |
|---|---|---|
| `HuskWD-<ver>-qcom` | 高通：Adreno + KGSL + Turnip / zink | 当前版本 `1.0.0`：原生触摸 / 光标与时间戳收口 |
| `HuskWD-<ver>-mtk` | 天玑：Mali + PanVK + kbase | 当前版本 `1.0.0`：同上，沿用天玑桌面 / 输入 / XWD / 剪贴板 / 长稳验收基线 |

两条线共用同一套协议与 daemon，只差 GPU profile 与驱动侧补丁。

## 产物里有什么

| 层 | 内容 |
|---|---|
| 协议 | `src/protocol/common/protocol.h`：control / data / buf_ready / fence 四通道 + 4 字节 shm 索引页，`MAX_BUFS=20` |
| 中转 daemon | `src/protocol/daemon/`：只搬 fd（`SCM_RIGHTS`），对 fd 语义不透明 |
| guest 生产者 | `src/protocol/producers/gnome/anland_backend/`：mutter 46.2 后端（display + input），补丁 `mutter/mutter-46.2-huskwd.patch` |
| 宿主参考实现 | `host/wd/`：consumer / daemon / present |
| 输入语义 | [`docs/design/wd-input-map.md`](docs/design/wd-input-map.md)：鼠标 / 键盘 / 直接触摸 / 触摸板 |
| 门禁与探针 | `tools/ci/audit-wd-bundle.sh`、`tools/probe/wd-egl-dmabuf-probe.c`、`tools/build/mutter-46-huskwd*.sh` |

## 仓库地图

| 路径 | 内容 | 规模 |
|---|---|---|
| `src/protocol/common/` | `protocol.h` 协议定义、`socket_utils.c` 收 fd 与读写消息 | 262 + 123 行 |
| `src/protocol/daemon/` | 中转 daemon 可执行文件。`daemon.c` 只有 32 行：只做信号与入口，逻辑全在下面那个库 | 32 行 |
| `src/protocol/libdisplay_daemon/` | daemon 逻辑库：监听、握手、生产者/消费者配对、fd 转发 | — |
| `src/protocol/libdisplay_consumer/` | 宿主侧消费者库：连 daemon、把 dmabuf fd 推进去、推输入事件、收回传事件 | 649 行 |
| `src/protocol/libdisplay_producer/` | guest 侧生产者库：mutter 后端经它把帧写进 buffer，另含音频与相机引擎 | 6,557 行 |
| `src/protocol/producers/gnome/anland_backend/` | mutter 46.2 的 WD 后端源码树，含 `tests/` | — |
| `src/protocol/producers/gnome/Ubuntu2604_v5/` | 上游 Ubuntu 26.04 v5 的 `mutter.patch`、`xwayland.patch`、`build.sh`、`startup.sh` | — |
| `mutter/mutter-46.2-huskwd.patch` | 我们对 mutter 46.2 的整体补丁，一份文件即全部改动 | 442,649 B |
| `host/wd/` | 宿主侧参考实现，Rust：`daemon.rs`、`consumer.rs`、`present.rs`、`ffi.rs`、`interfaces.rs` | — |
| `host/wd-compat/` | `memfd_compat.h`，旧内核的 memfd 兼容层 | — |
| `tools/build/` | `mutter-46-huskwd.sh` 宿主侧、`mutter-46-huskwd-guest.sh` 设备内原生 | — |
| `tools/probe/` | `wd-egl-dmabuf-probe.c` 上屏链 Go/No-Go 探针、`wd-producer-stub.c` 生产者冒烟桩 | — |
| `tools/ci/` | `audit-wd-bundle.sh` 协议快照门禁、`audit-mutter-wd.sh` 发布库门禁 | — |

## 协议

`src/protocol/common/protocol.h`，262 行，固定长度消息流，不走 TLVC 解析。

**控制面**，`struct ctrl_msg { uint32_t type; uint32_t size; uint8_t payload[]; }`：

| 常量 | 值 | 含义 |
|---|---|---|
| `CTRL_MSG_CONSUMER_HELLO` | 1 | 消费者报到（宿主侧） |
| `CTRL_MSG_PRODUCER_HELLO` | 2 | 生产者报到（guest 侧） |
| `CTRL_MSG_SCREEN_INFO` | 7 | 屏幕几何与刷新率 |
| `CTRL_MSG_REJECT` | 8 | 拒绝连接，带原因 |
| `CTRL_MSG_PICKUP_FDS` | 9 | 请求收取 fd |
| `CTRL_MSG_FDS_READY` | 10 | fd 已就绪，开始搬 |
| `CTRL_MSG_CONSUMER_CHANGED` | 11 | 消费者重连/热替换通知 |

**输入面**，`struct InputEvent`，16 类：

| 段 | 类型 |
|---|---|
| 1–6 | `TOUCH`、`KEY`、`POINTER_MOTION`、`POINTER_BUTTON`、`POINTER_AXIS`、`TOUCH_FRAME` |
| 7–10 | `DISPLAY_REFRESH`、`CLIPBOARD`、`TEXT_INPUT`、`ACTION` |
| 11–12 | `RESOURCE`、`RESOURCE_INVALID` |
| 13–16 | `TABLET_TOOL`、`TABLET_POSITION`、`TABLET_TILT`、`TABLET_FRAME` |

**回传面**，`struct OutputEvent`，4 类：`CLIPBOARD`、`RESOURCES_REQUEST`、`SET_CONSUMER_VAR`、`SCHEDULING`。

**数据结构**：`screen_info`（宽高格式刷新率）、`buf_info`（stride、逻辑宽高、格式、modifier、offset）、`data_msg`；
`MAX_BUFS = 20`。缓冲区按 4 字节 shm 索引页交换，像素不进 socket。

**音频**走独立双向 socketpair，占用 hello 的 fd 槽 4，全双工：宿主写桌面音频，客人写麦克风。
`AUDIO_MSG_SHM = 3` 表示改用共享内存环形缓冲，减少拷贝。采样格式在 `struct audio_format` 里带方向字段。

## 生产者库逐文件

guest 侧，`src/protocol/libdisplay_producer/`，6,557 行：

| 文件 | 行数 | 职责 |
|---|---|---|
| `display_producer.c` | 869 | 连接、握手、消息收发、按类型分发 |
| `anland_device.c` | 566 | DRM 风格的 userspace 显示设备接口 |
| `anland_scene.c` | 942 | 图层与 commit，`anland_device` 的场景模型 |
| `anland_scene_legacy.c` | 652 | 同一套场景接口，跑在 LEGACY 全屏传输上 |
| `anland_present.c` | 102 | 宿主侧呈现生命周期 |
| `anland_pacing.c` | 115 | 帧节奏测量，不改线上 ABI |
| `anland_buffer_registry.c` | 187 | buffer 注册与 fd 索引 |
| `anland_window_map.c` | 188 | DE 图层到呈现窗口的稳定映射 |
| `anland_audio.c` | 576 | 音频引擎 |
| `anland_camera.c` | 931 | 相机引擎 |
| `anland_de_backend.c` | 364 | 桌面环境后端 |
| `anland_hdr.h` / `anland_tablet.h` | — | HDR 元数据、手写笔采样组装，纯头文件 |
| `producer.cmake` / `presentation.cmake` | — | 构建拆分 |

## mutter 后端逐文件

`src/protocol/producers/gnome/anland_backend/mutter/src/backends/anland/`：

| 文件 | 职责 |
|---|---|
| `meta-backend-anland.c/.h` | 后端主体：monitor、设备、消费者拉起 |
| `meta-anland-input.c/.h` | 指针、触摸、键盘注入；直接触摸的纯 TOUCH 顺序在这里 |
| `meta-anland-keyboard.h/.inc` | 键位表，由 xkb 规则生成的定长表 |
| `meta-anland-clipboard.c/.h` | 剪贴板桥，双向 |
| `meta-anland-color.c/.h` | 色彩与 HDR |
| `meta-anland-audio.c/.h` | 音频设备挂接 |
| `meta-anland-camera.c/.h` | 相机设备挂接 |
| `common/protocol.h`、`common/socket_utils.c` | 与本仓库协议层同源的一份拷贝 |
| `libdisplay_producer/` | 生产者库在 guest 内的那份 |
| `meson.build` | 入构建的唯一入口 |

## 宿主参考实现

`host/wd/`，Rust 写，给宿主端一个可读的对照实现。它随源码包一起发布，不装进运行时包：

| 文件 | 职责 |
|---|---|
| `daemon.rs` | 与中转 daemon 建立连接、拉生产者 |
| `consumer.rs` | 收 buffer、按 fence 归还 |
| `present.rs` | 把 buffer 送到 Surface 的呈现侧逻辑 |
| `ffi.rs` | C ABI 出口，供 Kotlin/JNI 侧调用 |
| `interfaces.rs` | 协议结构体的 Rust 镜像 |

Android 应用侧的 Surface 绑定与 JNI 桥不在本仓库，在 [Linuxhub](https://github.com/xishanp/Linuxhub)。

## 构建、补丁与门禁

- 补丁只有一份：`mutter/mutter-46.2-huskwd.patch`，对着 pristine `mutter-46.2` 打，干净树零 reject
- `tools/build/mutter-46-huskwd.sh` 宿主侧编，`-guest.sh` 设备内原生 aarch64 编。**只有后者能产出能在手机上跑的库**，x86_64 容器编出来的是 ELF x86-64，装了也起不来
- `tools/ci/audit-wd-bundle.sh` 断言协议快照与 vendored 分支（pin `c1f3916f`）、常量与校验和逐字节一致
- `tools/ci/audit-mutter-wd.sh` 断言发布库真的带 WD 后端符号，不是拿别的 mutter 冒充
- `make check` 跑上面两个门禁


## 这里不做什么

- 不放 Husk 运行时源码（运行时 Apache-2.0，本仓库 GPL-3.0）。
- 不用 PRoot / 第二个 Linux / 软件渲染冒充 WD。
- 不把「编译成功」当「真机跑通」；不把 X11 的旧结论贴到 WD 上。
- 不把 X11 的指针仿真当作 WD 的触摸实现；直接触摸走 Mutter 原生 touch 链路，窗口拖动/点击/滚动由 Mutter 按自身策略处理。

## 许可

**GPL-3.0**（整体；上游 Anland 是 GPL-3.0）。Husk 运行时是 Apache-2.0，两者兼容但义务分开写，
见 [`docs/design/wd-license.md`](docs/design/wd-license.md)。
