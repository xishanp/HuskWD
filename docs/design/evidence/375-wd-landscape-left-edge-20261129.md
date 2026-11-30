# evidence 375 · 横屏最左 64px 竖带异常（未解决，W19）

> 后续状态（2026-11-30）：本文档记录的是当时的现场，其中标注「未验证」的项均已在真机验收通过，
> 最新统一口径见仓库根 `LEDGER.md` 与 `docs/STATUS.md`。

- 日期：2026-11-29（Asia/Shanghai）
- 设备：OPPO PLE110（Adreno 825 / KGSL / Android 16），应用 `com.linuxhub.myth.husk`
- 面板：2362×1080，`mDisplayRotation=ROTATION_90`，408dpi
- 相关：`wd-defect-ledger.md` W19（OPEN）、W17（指针）、W18（扩展启用）

> 本文件只记录**原始观测**与**已否证项**，不给结论。

## 1 现象（用户现场确认）

- **横屏**：屏幕最左约 64px 一条竖带异常，半透明色斑、压在 dock 上；颜色随"当时背后是什么"变化
- **竖屏**：完全没有
- **右侧**：没有
- 改 dock 位置/隐藏、改面板模式、改壁纸、改分辨率 —— 均无效

## 2 帧导出（HUSK_WD_DUMP，guest 内 `cogl_framebuffer_read_pixels`）

四槽连续导出（08:41–08:43，横屏会话）：

```
08:41:00 frame=1375 buffer=0/4 layout=0,0 2362x1080 scale=1.000 fb=2362x1080
08:42:00 frame=1376 buffer=1/4 layout=0,0 2362x1080 scale=1.000 fb=2362x1080
08:43:00 frame=1377 buffer=2/4 layout=0,0 2362x1080 scale=1.000 fb=2362x1080
08:43:08 frame=1378 buffer=3/4 layout=0,0 2362x1080 scale=1.000 fb=2362x1080
```

逐像素比对（PPM，2362×1080）：

| 对比 | 差异像素 | 位置 |
|---|---|---|
| slot1 vs slot2 | 42 px | x 1232–1238, y 11–20（顶栏分钟数字） |
| slot2 vs slot3 | **0 px** | — |
| slot1 vs slot3 | 42 px | 同上 |

→ 四槽内容等价，**排除"某槽陈旧"**。

## 3 左侧 64px 的实测值

| 时刻 | 会话 | 状态 | x=0..63 内容 |
|---|---|---|---|
| 08:43 | 横屏 | dock 启用 | 分块色（64 高 / 32 间隔 / 96 周期），色随壁纸 |
| 08:46 | 横屏 | 背景被置为纯绿 `#00CC00` | 整列 `[0,204,0]` |
| 08:48 | 横屏 | 壁纸已改回紫 | 部分行仍 `[14,64,14]`（≈ 绿×0.25 的残影），部分行已是壁纸色 |
| 09:18 | 横屏 | dock 启用 | **整列 `[34,34,34]` 均匀，69120 px = 1080×64 全满** |
| 09:19 | 横屏 | 禁用 `ubuntu-dock` | **无均匀列**，为壁纸色（`[64,16,43] [39,1,26] …`） |
| 09:21 | 横屏 | dock 禁用（截屏） | 左侧无竖带 |
| 09:29 | 横屏 | dock 重新启用 | dock 被压到约 40px 宽，其右边框在 x≈40；图标被挤在 x 0..40 |
| 09:37 | **竖屏** | 正常 | dump `layout=0,0 1080x2362 fb=1080x2362`；无竖带 |

## 4 dock 背景色归属测试（横屏）

`org.gnome.shell.extensions.dash-to-dock` 设 `transparency-mode=FIXED`、`custom-background-color=true`、`background-color=#ff0000ff`、`background-opacity=1.0`：

```
red px total: 760
  x 0-63:    627
  x 64-127:  0
  x 128-191: 0
  x 512-575: 0
  x 1200-1263: 0
  x 2000-2063: 0
```

→ dock 背景矩形**只落在 x=0..63**。但注意：这条只证明"该矩形位置= dock"，**不证明竖带由 dock 画出**（见 §6 否证）。

## 5 环境事实

```
org.gnome.Mutter.DisplayConfig.GetCurrentState:
  monitor: ('Meta-0','Anland','Anland-1') mode 2362x1080@60  scale 1.0  is-current
  logical monitor: (0, 0, 1.0, …, [Meta-0])
  layout-mode: 2

guest 日志（09:32）：
  LH_LAYOUT monitors=1 stage_visible=false stage_size=1080x2362
  LH_LAYOUT primary=0 geometry=1080x2362      ← 该次为竖屏会话

宿主 buffer（历史）：2362x1080  stride=2368 px (9472 B)，4 槽
2362×4 = 9448 B（16 字节对齐需 9472）→ 横屏每行多 6 px 填充
1080×4 = 4320 B（16 字节整除）→ 竖屏 stride == width
```

## 6 已否证（详细）

1. **离屏 framebuffer 一律裁剪重绘**：`should_use_clipped_redraw()` 的 `if (COGL_IS_OFFSCREEN(framebuffer)) return TRUE;` 收窄为 `&& has_shadowfb`；编进 `libmutter-14.so.0.0.0`（sha256 `2d2b3cb0f28a52dbb1c70132144d1cd75b7a604557f0ee7610211f85fd78084b`），实测在跑（rootfs 内 sha 校验一致），斑块不变。已回滚源码并重编出 `986a47d43edc7e053ee27392f9fb11b987de3577d64f211391ae90a925555f24`（未安装）。
2. **shadowfb 路径**：`meta-renderer-native.c` 中 virtual CRTC 分支 `use_shadowfb = FALSE`；`clutter_stage_view_has_shadowfb()` 为 FALSE。
3. **`CLUTTER_PAINT=disable-clipped-redraws`**：写入 `etc/husk/gpu-env.extra`（`gpu-env` 内可见该行），重启会话后斑块不变。
4. **dock 层**：扩展无 `BlurEffect`、无 `box-shadow`；`extend-height`（面板模式）、`transparency-mode`、`background-opacity`、`custom-background-color`、`autohide`、`intellihide`、禁用 dock/ding 均不改变（且"竖屏无斑块"与"dock 造成"矛盾）。
5. **壁纸/主色**：`picture-uri` 置空 + `primary-color=#00CC00` 曾生效（08:46），随后被 `doro-wallpaper-guard` 改回，无法作为稳定判据。
6. **分辨率变更**：用户实测无效。

## 7 测量手段本身的可疑点（写下来，别忘）

- `HUSK_WD_DUMP` 用 `cogl_framebuffer_read_pixels()` 读 EGLImage 导入的 dma-buf framebuffer。**若该路径不认 pitch（每行 2368 而非 2362）**，导出图会自带边缘错位 —— 也就是说"导出帧里有竖带"**不能单独证明**屏幕上也有；反之同理。
- 因此下一步必须先校正读数（按 stride 读），再谈"是渲染错还是呈现错"。

## 8 代码层可疑点（2026-11-29 复查，未验证，不下结论）

前提（FACT）：X11 路线与 WD 路线**用的是同一个渲染器**（zink + Turnip/Adreno 825）。唯一结构差异在 buffer 交接：

- X11（Lorie）：`eglCreateWindowSurface` 拿 ANativeWindow，buffer 由驱动/框架自己分配、自己写、自己 swap —— 布局与被写内容天然自洽。
- WD：App 从 SurfaceView 的 BLAST 队列 dequeue 出 **gralloc buffer**，把 fd + `width/height/stride/format/modifier/offset` **显式声明**给 guest，guest 以 `EGLImage → CoglOffscreen` 直接画进去（零拷贝）。于是"布局声明"由**我们**负责，而不是驱动。

据此，本缺陷只能在交接/呈现层，不在渲染器。三处可疑（按可疑度排序）：

1. **stride ≠ width 只在横屏成立**：竖屏 1080×4 = 4320 B（16 的整数倍，stride == width）；横屏 2362×4 = 9448 B，gralloc 必须补到 9472 B（stride = 2368 px）。这是全部事实里**唯一**能同时对上"只横屏有、右侧无、边缘一条"的非内容性差异。
2. **`modifier` 被硬写成 0（DRM_FORMAT_MOD_LINEAR）**：`LinuxHub-2.0/app/src/main/cpp/wd/wd_bridge.c:155-160` 对每个 slot 写死 `format=PIXEL_FORMAT_ABGR8888`、`modifier=0`、`offset=0`，**没有取 gralloc 的真实 modifier**。若分配器实际给的是 tiled/UBWC，等于向 guest 谎报线性布局（`meta-renderer-native.c` 只在 modifier 非线性且无 modifiers 扩展时才报错，LINEAR 一路放行）。
3. **请求格式与声明格式可能不同**：`ANativeWindow_setBuffersGeometry(…, AHARDWAREBUFFER_FORMAT_R8G8B8X8_UNORM)`（=X8 → 通常 DRM_FORMAT_XBGR8888），而声明给 guest / `set_screen_info` 用的是 ABGR8888。若两者不等价，通道顺序与 alpha 处理都会不同（现有画面未见 R/B 互换，说明可能等价，待核）。

**为什么要核这三条**：现有 dump 走 `cogl_framebuffer_read_pixels()`，可能不认 pitch（§7），因此"dump 里有斑块"不能证明屏幕上也有。下一步只需一次双采：横屏同一刻 `HUSK_WD_DUMP` 一帧 + `adb exec-out screencap -p`，比 x=0..63 —— dump 干净而屏幕脏 ⇒ 结论落在交接/呈现；两边都脏 ⇒ 落在 guest 侧渲染。**不需要重新编译。**
