# mutter 46 端口清单（Wayland / WD 呈现链）

日期：2026-11-28 · 仓库：husk · 参考实现：`src/protocol/c1f3916-legacy/`

## 1 方法与结果

上游补丁 `producers/gnome/Ubuntu2604_v5/mutter.patch` 面向 **Ubuntu 26.04（mutter 48.x）**，
我们的 guest 是 **Ubuntu 24.04 / mutter 46.2**。做法：取 mutter 46.2 源码树，直接
`patch -p1 -N --forward` 打上游补丁，统计成功/失败 hunk。

```text
总 hunk                     65
直接应用成功                 48
失败（落在 .rej）            17
涉及文件                     11（外加 debian/rules 与 debian/*.symbols 两个我们不需要的打包文件）
```

**结论：46 与 48 的差距集中在色彩/HDR 与 Xwayland 两处，呈现主链路（headless 后端 + dmabuf
导入 + 输入）大部分能直接落地。** 端口不是重写。

## 2 逐文件

| 文件 | hunks | 失败 | 处理 |
|---|---:|---:|---|
| `src/core/meta-context-main.c` | 9 | 3 | `--anland` / `ANLAND_SOCKET` / `create_anland_backend()`，插入位置在 46 里不同（46 还没有 `--devkit` 分支），按 46 的 option 表重放 |
| `clutter/clutter/clutter-stage-view.c` | 8 | 2 | 仅 HDR copy 回调（`anland_hdr_copy`），**第一阶段整段跳过** |
| `src/backends/native/meta-renderer-native.c` | 2 | 2 | **唯一必须动脑的核心**：46 的 `meta_renderer_native_create_dma_buf_framebuffer()` 上下文不同，按 46 函数体重写那 32 行（format_info 判空 + `EGL_EXT_image_dma_buf_import` / `_modifiers` 检查 + 线性回退） |
| `src/backends/meta-color-device.c` | 3 | 2 | 46 没有 `MetaColorDevice` 的 anland 分支；**第一阶段跳过**（不做 HDR/色彩管理） |
| `src/compositor/meta-shaped-texture.c` | 4 | 2 | HDR gain 的纹理状态；**第一阶段跳过** |
| `meson.build` | 3 | 1 | `have_anland` 与 `-Danland=enabled`，插到 46 的 option 汇总处 |
| `src/meson.build` | 2 | 1 | `subdir('backends/anland')`，插到 46 的 backends 列表处 |
| `src/core/display.c` | 2 | 1 | 一个 `#include`，按 46 的头文件顺序插入 |
| `src/wayland/meta-wayland.c` | 1 | 1 | 46 没有 `SessionManager.NotInInitialization` 的容错分支，补一条同义判断 |
| `src/wayland/meta-xwayland.c` | 8 | 1 | 46 的 xwayland 启动流程不同；**第一阶段不接 Xwayland**，这段直接丢 |
| `src/backends/meta-renderer-view.c` | 2 | 1 | anland 的 view color state；**第一阶段跳过** |
| `debian/rules`、`debian/libmutter-18-0.symbols` | 2 | — | 发行版打包，我们不打包 deb，忽略 |
| 其余 12 个文件 | 30 | 0 | 直接应用：`meta-stage-impl.c`、`meta-seat-impl.c/.h`、`meta-virtual-input-device-native.c/.h`、`meta-wayland-text-input.c/.h`、`meta-wayland-keyboard.c`、`clutter-stage-view-private.h`、`config.h.meson`、`meson.options` |

## 3 新文件（不在补丁里，随源码树拷）

来自 `src/protocol/c1f3916-legacy/producers/gnome/anland_backend/mutter/src/backends/anland/`：

| 保留 | 理由 |
|---|---|
| `meta-backend-anland.c/.h` | 后端本体（headless + 虚拟监视器 + buffer 环形索引） |
| `meta-anland-input.c/.h`、`meta-anland-keyboard.*` | 输入事件进 seat |
| `meson.build` | 后端自身构建 |
| `common/`、`libdisplay_producer/` | 协议与 fd 交接 |

**第一阶段删掉**：`meta-anland-audio.c`、`meta-anland-camera.c`、`meta-anland-clipboard.c`、
`meta-anland-color.c`（HDR）。这些各自还要对 46 的对应 API，收益与风险都不划算，等显示链跑稳再说。

源码里的 SoC 痕迹（`MtkRegion` 一类）按 mutter 的类型系统改回，不留 SoC 分支。

## 3b 实现结果（2026-11-28）

端口已落地并**编译通过**（evidence 373）：

- 产物：`vendor/mutter/anland-46/mutter-46.2-huskwd.patch`（52 文件、+10311/−26，
  SHA-256 `423d4caa591c4837e610359528f06fe0bf74d90a22b40a084e28743cc87f6da2`）
- 构建脚本：`tools/build/mutter-46-huskwd.sh <mutter-46.2-src>`
- 验证：干净 46.2 树上 `patch -p1 --dry-run` **零 reject**；`meson -Danland=enabled` +
  `ninja` **275/275**；`mutter --help` 出现 `--anland` / `--anland-socket=PATH`
- 真机验收：guest 内 aarch64 原生重编 468/468，`mutter --wd` 起得来，首帧上屏、输入注入、
  60.69 fps、连续 ≥30 分钟长稳全部通过（evidence 374 / 378 / 380）

46↔48 逐条 API 差异（15 条，含 `init_post`→`post_init`、`ClutterFrameInfo` 字段、
`COGL_FEATURE_ID_SYNC_FD` 缺失、`create_dma_buf_framebuffer()` 单平面签名、
`_MetaBackendNative` 结构体位置等）见 evidence 373 §3。

## 4 构建

```sh
meson -Danland=enabled -Dnative_backend=true ...   # 其余沿用 46 的 Ubuntu 默认
mutter --anland --anland-socket /run/display.sock  # 或 ANLAND_SOCKET 环境变量
```

不打包 deb；直接把 `libmutter-14-0` 的 `.so` 替换进 rootfs，版本与 SHA-256 写进
`etc/husk/runtime-identity`。

## 5 明确不做（第一阶段）

- Xwayland：WD 阶段没有 X11 应用，需要时再单独评估。
- HDR / 色彩管理：`meta-anland-color.c`、`clutter-stage-view` 的 HDR copy、`meta-shaped-texture` 的 gain。
- 剪贴板双向（那是协议 V3）、音频转发、相机转发。

## 6 判定口径

- 编译通过 **不算** 端口完成；必须 `mutter --anland` 起得来，且首帧非黑、客户窗口内容真的出现在
  消费者 buffer 里（不是「窗口 Viewable 但根图无像素」那种假通）。
- 上述三条全部真机通过：两条链都起得来、首帧非黑、客户窗口内容真的出现在消费者 buffer 里。
