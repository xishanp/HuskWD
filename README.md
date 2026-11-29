# husk-wd

**Wayland 直连（WD）：把 guest 合成器画好的帧，直接交给 Android 的 SurfaceFlinger。**

为 [Husk](https://github.com/xishanp/husk) 运行时与 [LinuxHub Myth](https://github.com/xishanp/Linuxhub) 应用之间那条链提供
独立、可单测、可审计的源码仓库：**协议 + 中转 daemon + guest 生产者补丁 + 宿主侧上屏参考实现 + 输入通道语义**。

- 许可：**GPL-3.0**（整体；上游 Anland 是 GPL-3.0）。Husk 运行时是 Apache-2.0，两者兼容，但义务分开写，见 [`docs/design/wd-license.md`](docs/design/wd-license.md)。
- 不放进 Husk：Husk 只消费本仓库的**产物**（`libhusk_wd.so`、mutter 补丁产物、`/run/husk/display.sock` 约定），不携带源码。
- 总账：[`LEDGER.md`](LEDGER.md) · 缺陷：[`docs/design/wd-defect-ledger.md`](docs/design/wd-defect-ledger.md) · 输入映射：[`docs/design/wd-input-map.md`](docs/design/wd-input-map.md)

版本 **0.1.5-qcom**（2026-11-29，高通端 WD 桌面真机验收）。详见 [`CHANGELOG.md`](CHANGELOG.md)。

**发布命名**：按 SoC 出两个产物，后缀区分，不靠分支——
`husk-wd-<ver>-qcom`（高通 / Adreno + KGSL + Turnip / zink，**当前唯一在发**）· `husk-wd-<ver>-mtk`（天玑 / Mali + PanVK + kbase，**尚未开始**）。
两条线共用同一个协议与 daemon，只差 GPU profile 与驱动侧补丁。

## 现在能做什么

| 能力 | 状态 | 证据 |
|---|---|---|
| guest 桌面（GNOME 46 / mutter 46.2 + WD 后端）起得来 | ✅ | evidence [374](docs/design/evidence/374-wd-bringup-20261128.md) §1 |
| 帧直上屏，无位图拷贝 | ✅ | evidence 374 §2（`composition type=DEVICE`） |
| 不闪屏（单缓冲 + 上屏层 z 序） | ✅ | evidence 374 §2（连拍 6 张全有效帧） |
| 指针移动 / 左键 / 拖拽 | ✅ | evidence 374 §3 |
| 长按=右键、2 指=右键、3 指=中键、双指横向纵向滚动 | 🟡 | 已按 X11 上游语义实现，手测待确认 |
| 键盘 / IME | ⬜ | 没有桥，guest 打不了字 |
| HDR / 剪贴板 / fence 异步 | ⬜ | 本阶段范围外 |

## 链路

```
guest（rootfs）                          宿主（应用进程）
gnome-shell / mutter ──anland backend──┐
                                       │ unix socket  /run/husk/display.sock
                                       ▼
                              libdisplay_daemon（fd 中转）
                                       │  SCM_RIGHTS 传 dma-buf fd
                                       ▼
                              libdisplay_consumer ──► AHardwareBuffer
                                       │
                                       ▼
                      ASurfaceTransaction_setBuffer ──► SurfaceFlinger
```

输入走同一套协议（guest 没有 `/dev/input`、`/dev/uinput`）：

```
Android 触摸 → 应用侧手势状态机 → push_input_event → daemon → producer
            → mutter MetaVirtualInputDevice（pointer / keyboard / touchscreen）
```

## 目录

| 路径 | 内容 |
|---|---|
| `src/protocol/` | 上游 `SuperTurtleDev/anland` 分支 `legacy` @ `c1f3916` 快照（61 文件，带 `PROVENANCE.md`、`SHA256SUMS`） |
| `mutter/` | `mutter-46.2-huskwd.patch`：把 Anland 后端移植到 Ubuntu 24.04 的 mutter 46.2（52 文件 +10311/−26） |
| `host/wd/` | 宿主侧参考实现（consumer 封装、进程内 daemon、AHardwareBuffer 环 + SurfaceControl 上屏） |
| `tools/build/mutter-46-huskwd.sh` | 一条命令：打补丁 → meson → ninja → 自检 `--wd` |
| `tools/probe/wd-egl-dmabuf-probe.c` | 真机 Go/No-Go 探针：surfaceless EGL + dma-buf 导入 + 回读一致性 |
| `tools/probe/wd-producer-stub.c` | 不依赖 mutter 的冒烟生产者 |
| `tools/ci/audit-wd-bundle.sh` | 快照审计门禁（文件数、pin、无构建产物） |
| `docs/design/` | 社区清点、46↔48 差异、许可边界、缺陷账、输入映射、evidence |

## 快速开始

```sh
make check                              # 快照审计（61 文件 / pin / 无产物）
make patch SRC=/path/to/mutter-46.2     # 打补丁并编译，自检 --wd / --wd-socket
make probe                              # 交叉编探针，真机跑 WD_EGL_PROBE
```

## 文档

| 文件 | 内容 |
|---|---|
| [`LEDGER.md`](LEDGER.md) | 总账：38 条状态 + 14 条缺陷索引 + 明确不做 + 下一步 |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | 分层与数据流 |
| [`docs/RUNNING.md`](docs/RUNNING.md) | 怎么把这条链在真机上跑起来 |
| [`docs/STATUS.md`](docs/STATUS.md) | 逐项状态与证据 |
| [`docs/LIMITATIONS.md`](docs/LIMITATIONS.md) | 已知限制（照写，不美化） |
| [`docs/COMPATIBILITY.md`](docs/COMPATIBILITY.md) | 已验证/未验证的设备矩阵 |
| [`docs/RESULTS.md`](docs/RESULTS.md) | 实测数字 |
| [`docs/design/wd-prior-art.md`](docs/design/wd-prior-art.md) | 社区实现清点（A/B/C 三类架构） |

## 一句话边界

本仓库只负责「帧怎么上屏」和「输入怎么进 guest」。桌面环境、rootfs、GPU 驱动、应用壳都在各自仓库；
把本仓库说成「Husk 运行时的一部分」是错的，反过来把运行时源码搬进来也是错的。
