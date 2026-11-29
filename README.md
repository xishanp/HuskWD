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
  <img alt="Turnip + PanVK / Zink" src="https://img.shields.io/badge/GPU-Turnip%20%2B%20PanVK%20%2F%20Zink-7C3AED?style=flat-square">
  <img alt="Android ARM64" src="https://img.shields.io/badge/Platform-Android%20ARM64-3DDC84?style=flat-square&logo=android&logoColor=white">
  <img alt="Version 0.1.6-qcom" src="https://img.shields.io/badge/version-0.1.6--qcom-0F766E?style=flat-square">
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
- [发布形态](#发布形态)
- [产物里有什么](#产物里有什么)
- [这里不做什么](#这里不做什么)
- [许可](#许可)

## 概览

为 [Husk](https://github.com/xishanp/husk) 运行时与 [LinuxHub Myth](https://github.com/xishanp/Linuxhub) 应用
之间那条链提供独立、可单测、可审计的源码仓库：**协议 + 中转 daemon + guest 生产者补丁 + 宿主侧上屏参考实现 + 输入通道语义**。

高通端（Adreno + KGSL + Turnip / zink）已在 OPPO PLE110 真机跑通并验收：进桌面、dock、顶栏、应用窗口、
鼠标、键盘、直接触摸。天玑端（Mali + PanVK + kbase）为零，同一套协议换 GPU profile 开始。

## 发布形态

按 SoC 出两个产物，**不用分支**：

| 产物 | SoC / 驱动链 | 状态 |
|---|---|---|
| `HuskWD-<ver>-qcom` | 高通：Adreno + KGSL + Turnip / zink | **当前唯一在发**（`0.1.6-qcom`） |
| `HuskWD-<ver>-mtk` | 天玑：Mali + PanVK + kbase | 尚未开始 |

两条线共用同一套协议与 daemon，只差 GPU profile 与驱动侧补丁。

## 产物里有什么

| 层 | 内容 |
|---|---|
| 协议 | `src/protocol/common/protocol.h`：control / data / buf_ready / fence 四通道 + 4 字节 shm 索引页，`MAX_BUFS=8` |
| 中转 daemon | `src/protocol/daemon/`：只搬 fd（`SCM_RIGHTS`），对 fd 语义不透明 |
| guest 生产者 | `src/protocol/producers/gnome/anland_backend/`：mutter 46.2 后端（display + input），补丁 `mutter/mutter-46.2-huskwd.patch` |
| 宿主参考实现 | `host/wd/`：consumer / daemon / present |
| 输入语义 | [`docs/design/wd-input-map.md`](docs/design/wd-input-map.md)：鼠标 / 键盘 / 直接触摸 / 触摸板 |
| 门禁与探针 | `tools/ci/audit-anland-bundle.sh`、`tools/probe/wd-egl-dmabuf-probe.c`、`tools/build/mutter-46-huskwd*.sh` |

## 这里不做什么

- 不放 Husk 运行时源码（运行时 Apache-2.0，本仓库 GPL-3.0）。
- 不用 PRoot / 第二个 Linux / 软件渲染冒充 WD。
- 不把「编译成功」当「真机跑通」；不把 X11 的旧结论贴到 WD 上。
- 不宣称 GNOME 46 能做触摸拖窗（做不到，见 `docs/LIMITATIONS.md`）。

## 许可

**GPL-3.0**（整体；上游 Anland 是 GPL-3.0）。Husk 运行时是 Apache-2.0，两者兼容但义务分开写，
见 [`docs/design/wd-license.md`](docs/design/wd-license.md)。
