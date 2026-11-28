# Wayland(WD) 呈现链：社区实现清点（2026-11-28）

目的：别再自己发明协议。先看别人已经跑通的东西，能借就借，唯一自己写的是"接进 Husk"那一层。

## 1 三类架构，先分清

| 类 | 合成器在哪 | 谁能跑 | 代表 |
|---|---|---|---|
| **A** | **guest（glibc）**，app 只负责把 buffer 显示出来 | 能跑 mutter/GNOME、KWin、Weston、gamescope | Anland、lfdevs/anland-termux、Retrorerr/Portal、DroidDeck |
| **B** | **app（bionic）**，自写/移植的合成器 | 只能跑 wlroots 系（labwc/tinywl/sway），跑不了 GNOME | Piperella、Xtr126/wlroots-android-bridge、DroidNative、wldroid |
| **C** | 不在 Android 侧，客户端直接找厂商驱动 | 给 bionic 客户端用的 WSI 垫片 | Nikitf777/libwayland-ahb |

我们固定跑 GNOME/mutter → **只能选 A**。B 那一类的"把画面送上屏"部分仍然可以借，见 §3。

## 2 清点（数字取自 2026-11-28 的 GitHub API）

| 仓库 | ★ | 许可 | 语言 | 最近推送 | 做法 | 对我们 |
|---|---:|---|---|---|---|---|
| **SuperTurtleDev/anland** | 374 | GPL-3.0 | C/Java | 11-25 | dmabuf 协议 + daemon + 各家合成器后端（KWin/Weston/Mutter/gamescope/hyprland/niri） | **已 vendor（legacy）**；mutter 后端是唯一能跑 GNOME 的现成方案 |
| **lfdevs/anland-termux** | 170 | GPL-3.0 | Java | 11-16 | 无 root 的 Termux/PRoot 集成、打包好的驱动环境、`startgnome-anland.sh` | 无 root 场景的**装配参考**（脚本、包、启动顺序） |
| **Retrorerr/Portal** | 29 | GPL-3.0 | Rust | 11-27 | 一个 APK、无 root、Debian 13 + Plasma 6，**直接用 Anland 的 KWin 补丁**（`patches/kwin/anland-6.3.6/`） | 证明「单 APK + Anland」能发货；发行打包与补丁管理可抄 |
| **DroidNative/DroidNativeApp** | 87 | GPL-3.0 | Kotlin+C | 10-24 | 无 root，**每个 Linux 应用一个 Android 窗口**，自带极简合成器（`app/src/main/cpp/compositor/`），Adreno 走 Turnip+Zink，其它 GPU 走 virgl | 自研合成器的**窗口模型**与 AHB 处理可读 |
| **Xtr126/wlroots-android-bridge** | 61 | GPL-3.0 | AIDL/C++ | 01-18 | wlroots 跑在 Termux，分配器直接用 AHardwareBuffer（minigbm gralloc 句柄），**用 `ASurfaceTransaction_setBuffer` 直接提交给 SurfaceFlinger**，不用 EGL/Vulkan swapchain | 上屏那一步的**最干净实现**；与我们现有 SurfaceControl 链一致 |
| **Piperella/Piperella-Wayland-Compositor** | 6 | GPL-3.0 | C++ | 08-07 | 合成器做成 Gradle 库，EGL/GLES3 直接渲染进 `SurfaceView`，零拷贝 DMA-BUF | consumer（app 侧展示）的**现成库形态** |
| **Meapri/android-on-linux** | 17 | MIT | Python+C | 10-11 | 无 root APK，Ubuntu 24.04 glibc，**app 内 Wayland 合成器**，AHB 零拷贝上屏，Mali-G615 实测 | 与 Husk 同形态的对照；`targetSdk 28` 允许 execve 的取舍要说清 |
| **Nikitf777/libwayland-ahb** | 1 | 无 | Zig | 10-26 | 给 bionic 客户端注入 `VK_KHR_wayland_surface` / `EGL_PLATFORM_WAYLAND_KHR`，缓冲走 AHB + `android_wlegl` | 如果将来要让 bionic 应用直接进 Wayland，这是入口 |
| **She lnutt2/wldroid** | 3 | — | C | 05-26 | wlroots + proot，嵌入式库 | 备选，成熟度低 |
| **daz-9/termux-swayfx-panvk** | 0 | — | C | 11-24 | 为 Termux 打过补丁的 wlroots/SceneFX/SwayFX，Zink+PanVK | **天玑那条线的参考**（Mali/kbase） |

## 3 我们借什么（具体到文件）

| 环节 | 借谁的 | 具体位置 |
|---|---|---|
| 协议 + daemon + 生产者库 | Anland | `src/protocol/c1f3916-legacy/{common,daemon,libdisplay_*}` |
| mutter 后端 | Anland | `producers/gnome/anland_backend/mutter/src/backends/anland/` |
| 无 root 启动顺序、驱动环境 | anland-termux | `scripts/startgnome-anland.sh`（`enable_kgsl`、`prepare_*`、`wait_for_*`） |
| 单 APK 打包 / 补丁管理 | Portal | `patches/kwin/anland-6.3.6/`、`assets/*` 布局 |
| app 侧上屏（零拷贝 dmabuf → Surface） | Piperella | `piperella-compositor` C++ 核心 + `DOCUMENTATION.md` |
| app 侧上屏（AHB 直接提交，绕开 EGL） | Xtr126 | `tinywl` 模块里的 `wlr_allocator` 实现 + `ASurfaceTransaction_setBuffer` 调用点 |
| 自研合成器的窗口/输出模型（备选路线） | DroidNative | `app/src/main/cpp/compositor/{dmabuf,output,dnc_renderer}.*` |

不借的：任何把合成器搬进 bionic 的方案（B 类）——那样就再也跑不了 mutter / GNOME。

## 4 许可边界（必须先决定，否则不能发布）

Husk 是 **Apache-2.0**；上面这些可用的实现**全部是 GPL-3.0**（`libwayland-ahb` 无许可证，等于不能用）。

- 我们已经把 Anland 源码 vendor 进 `vendor/anlan`…，**含 GPL-3.0 全文与 `PROVENANCE.md`**，这一步本身没问题（保留许可与出处）。
- 但**发布**一个由 GPL-3.0 源码构建出来的 mutter / producer 库，再和 Husk 一起打包，整体必须按
  GPL-3.0 分发。Apache-2.0 与 GPLv3 兼容（可以放进 GPLv3 作品），所以可行的做法是：
  - Husk 运行时本体继续 Apache-2.0；
  - **WD 显示组件单独标 GPL-3.0**（`src/protocol/`、以及将来由它构建出的 mutter 产物）；
  - 发行包里同时带两份许可，README/发布页写明「含 GPL-3.0 组件」。
- 另一条路是把整个 Husk 改成 GPL-3.0，或自研协议（工作量等于重做 Anland）。

**这条要你定**：我不替你选许可证。在定之前，代码可以继续在仓库里推进（不发布），但发布门禁必须先卡住。

## 5 结论

- 架构：A 类（合成器在 guest）没有替代品，Anland 是唯一现成方案，继续用它。
- 上屏：可以不再自己摸索，直接照 Piperella（EGL 路线）或 Xtr126（SurfaceControl 路线）实现，
  后者与我们已有 `AHardwareBuffer → SurfaceControl` 链一致，优先。
- 天玑：同一套链，驱动面参考 `daz-9/termux-swayfx-panvk`（Zink+PanVK 的 wlroots 补丁）。
- 许可：GPL-3.0 边界需要产品决定，见 §4。
