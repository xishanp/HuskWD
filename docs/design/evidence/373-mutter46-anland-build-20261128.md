# evidence 373 · mutter 46.2 + Anland(WD) 后端编译验证

> 后续状态（2026-11-30）：本文档记录的是当时的现场，其中标注「未验证」的项均已在真机验收通过，
> 最新统一口径见仓库根 `LEDGER.md` 与 `docs/STATUS.md`。

日期：2026-11-28 · 状态：编译 PASS；运行时随后于 2026-11-29 / 11-30 真机验收通过

## 0 一句话

把上游面向 mutter 48 的 Anland 后端移植到 Ubuntu 24.04 的 **mutter 46.2**，
在干净的 46.2 源码树上打一遍补丁即可 **零 reject 应用**，并 **编译到 275/275 全部成功**，
产物 `src/mutter` 带 `--anland` / `--anland-socket=PATH`。

## 1 产物身份

| 项 | 值 |
|---|---|
| 补丁 | `vendor/mutter/anland-46/mutter-46.2-huskwd.patch` |
| 补丁 SHA-256 | `423d4caa591c4837e610359528f06fe0bf74d90a22b40a084e28743cc87f6da2` |
| 补丁规模 | 52 文件，+10311 / −26 |
| 构建脚本 | `tools/build/mutter-46-huskwd.sh` |
| 基线源码 | mutter 46.2（Ubuntu 24.04 发行源） |
| 上游来源 | `src/protocol/c1f3916-legacy`（commit `c1f3916`）+ `producers/gnome/Ubuntu2604_v5/mutter.patch` |

## 2 验证记录

### 2.1 补丁可复现（干净树）

```text
$ cd <pristine mutter-46.2> && patch -p1 --forward --dry-run < mutter-46.2-huskwd.patch
patch dry-run exit=0
patching 次数 = 52
reject = 0
```

### 2.2 编译

环境：`ubuntu:24.04` 容器（colima，4 vCPU），meson 1.3.2 / ninja 1.11.1，
依赖用 `apt-get build-dep mutter` 装齐（glib 2.80.0、gbm 25.2.8、libinput 1.25.0、
libdrm 2.4.125、wayland-server 1.22.0、gnome-desktop-4 44.0）。

```text
$ meson setup build . -Danland=enabled -Dtests=false -Dprofiler=false
  User defined options
    anland                       : enabled
$ ninja -j4
[275/275] Generating src/Meta-14.typelib
EXIT=0   error 数 = 0
```

### 2.3 产物自证

```text
$ build/src/mutter --help | grep anland
  --anland                          Run with the Anland display backend
  --anland-socket=PATH              Specify Anland display daemon socket
```

## 3 46 ↔ 48 的 API 差异（逐条，全部按 46 的写法重做）

| # | 位置 | 48 的写法 | 46 里改成 |
|---:|---|---|---|
| 1 | `meson_options.txt` | `meson.options` | 46 没有该文件，选项落在 `meson_options.txt`（上游补丁此段会落到 `Oops.rej`） |
| 2 | `meson.build` | `have_anland` 在 native backend 块之后 | 同位置重放 + `summary('Anland', ...)`；`HAVE_ANLAND` 由 `config.h.meson` 提供 |
| 3 | `src/meson.build` | `subdir('backends/anland')` | 在 `mutter_built_sources = []` 之前插入；后端 include 平铺，故补 `include_directories('.', 'common', 'libdisplay_producer')` |
| 4 | `meta-context-main.c` | `--anland`/`ANLAND_SOCKET`/`create_anland_backend()` 三处 | 按 46 的 option 表重放（46 无 `--devkit` 分支） |
| 5 | `meta-renderer-native.c` | dma-buf import 能力检查（32 行） | 按 46 的 `meta_renderer_native_create_dma_buf_framebuffer()` 函数体重写：`format_info` 判空、`EGL_EXT_image_dma_buf_import(_modifiers)` 检查、非修饰符线性回退 |
| 6 | `meta-renderer-private.h` 调用点 | `(renderer, w, h, drm_format, n_planes, &fd, &stride, &offset, &modifier, &error)` | 46 是单平面且 fd 传值：`(renderer, fd, w, h, stride, offset, &modifier, drm_format, &error)` |
| 7 | `clutter-stage-view.c/h` | 有 `present_func` 钩子 + `clutter_stage_view_present()` | 46 没有，本次补：私有字段、`set_present_func()`、`present()`、`replace_framebuffer()`（46 只在构造时设置 framebuffer） |
| 8 | `meta-stage-impl.c` | `swap_framebuffer()` 先问 `clutter_stage_view_present()` | 保留上游 hunk，靠第 7 项的新钩子成立 |
| 9 | `meta-seat-impl.c` | `notify_absolute_relative_motion_in_impl()`（用 `get_onscreen_coords_for_source_device()`、`constrain_coordinates(coords,&point)`、`device_native->button_state`） | 按 46 重写：坐标从 core pointer 的 impl 侧读、`constrain_coordinates()` 出参 `float`×2、不带 tablet `button_state` |
| 10 | `meta-virtual-input-device-native.c` | `meta_virtual_input_device_native_get_seat_native()` | 46 无此访问器，直接用 `virtual_native->seat`（同文件内可见） |
| 11 | `meta-backend-native-private.h` | `_MetaBackendNative` 定义在私有头 | 46 藏在 `meta-backend-native.c`，派生类需要基类大小 → 按 48 的做法提到私有头 |
| 12 | `meta-backend-anland.c` | `MetaBackendClass::init_post(backend, error)` 可失败 | 46 只有 `post_init(backend)`（void）→ 改为 `post_init`，失败降级为 `g_warning` |
| 13 | 同上 | `ClutterFrameInfo.global_frame_counter` + `.view_frame_counter` | 46 只有 `.frame_counter` |
| 14 | 同上 | `cogl_context_has_feature(COGL_FEATURE_ID_SYNC_FD)` + `cogl_context_get_latest_sync_fd()` | 46 没有 → 走「fence 不可用」分支：`cogl_framebuffer_finish()` 同步渲染，`fence_fd = -1` |
| 15 | 模块范围 | HDR/色彩、剪贴板、音频、相机 | **第一阶段整体不移植**（`meta-anland-color/-clipboard/-audio/-camera` 全部不进树，`meta-backend-anland.c` 里的 HDR 分支整段剥掉） |

## 4 明确没做到的（NOT VERIFIED）

- **运行时**：只在容器里编译过，**没有在 guest（Ubuntu 24.04 / aarch64）里跑过 `mutter --anland`**，
  也没有 daemon/consumer 对端 → **首帧上屏 NOT VERIFIED**。
- **架构**：本次产物是 x86_64 本地构建，**aarch64 交叉/原生构建未验证**。
- **性能**：第 14 项是同步渲染，帧率与延迟**未测**（预期比原生 fence 差，等 46 侧接上 fence 再量）。
- **输入**：`meta-seat-impl.c` 的新函数按 46 签名重写后**只过了编译**，注入到 seat 的实际行为未验证。
- **HDR/色彩/剪贴板/音频/相机**：本版本内完全没有，写 UNKNOWN 而不是「已修」。

## 5 复现

```sh
sh tools/build/mutter-46-huskwd.sh /path/to/mutter-46.2
# 或手工
cd /path/to/mutter-46.2
patch -p1 < .../vendor/mutter/anland-46/mutter-46.2-huskwd.patch
meson setup _build . -Danland=enabled && ninja -C _build
```
