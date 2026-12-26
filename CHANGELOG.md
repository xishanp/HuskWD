# 变更记录

## 1.0.0 · 2026-12-26（Mutter 原生触摸、直接触摸光标与呈现/刷新时间对齐）

HuskWD 1.0 把直接触摸统一到 Mutter 原生 Clutter/Wayland touch 链路，并把高通、天玑与 KDE 线共用的呈现时间戳、刷新率和光标状态收口。直接触摸不再经过 X11 指针仿真。

- **直接触摸改为 Mutter 原生 touch**：单指与多指都向 virtual touchscreen 提交 `META_VIRTUAL_TOUCH_EVENT_DOWN` / `MOTION` / `UP`，由 Mutter 自己产生 Clutter/Wayland `wl_touch` 与 pointer-emulation 语义；删除 Anland 侧的 `touch→pointer` 仿真和 `HUSK_WD_TOUCH_POINTER` 开关。
- **触摸结束按最终坐标收尾**：`TouchEnd` 在同一批次内先补一条最终 `MOTION` 再发 `UP`；缺坐标的旧生产者回退到该 slot 最后坐标，避免窗口拖拽/松手回到 `(0,0)`。批次上限 128 事件；100ms 超时未收尾则取消整条触摸流。
- **直接触摸隐藏宿主光标**：通过 `MetaCursorTracker` 抑制/恢复指针可见性；触摸后的 500ms 内合成右键/移动不重新显示光标，真实指针移动、按钮或滚轮恢复显示，reset 时兜底恢复。
- **呈现时间戳按实际时刻回传**：`anland_scene_legacy.c` 用 `anland_pacing_now_ns()` 作为 presented 时间，不再传 `0`；KDE/KWin Anland 输出同步用毫赫兹校验刷新率并更新 `OutputMode`，输入后端改 `steady_clock` 并把 `presented.presentation_ns` 传给 `notifyCommitPresented`（缺省回退当前时刻）。
- 同步 `mutter/mutter-46.2-huskwd.patch`、`src/protocol` 校验和门禁与 `VERSION` 到 `1.0.0`。

## 0.1.9-mtk · 2026-12-13（KDE 线：Anland 后端出画、几何按消费者、文本走 KWin 自己的入口）

天玑这条线在 KDE 上第一次出完整桌面。高通侧仍以 0.1.7-qcom 为准，本轮未改其呈现路径。

- **KDE producer 落地**。`src/protocol/producers/kde/` 新增 Anland 输出后端：
  复用 `libdisplay_producer`（dma-buf → Android Surface），KWin 侧只留最小集成点
  （输出呈现 + 输入注入），不引入上游 `/dev/dri` + kgsl 的实现。
- **输出几何按消费者真实几何初始化**。原先用固件假定的尺寸，会话起来是缩放错位、
  右侧一段区域推不动窗口；改成等 consumer 首次发布 target 后按真实几何与真实 DRM 节点
  初始化（`03ea605`）。
- **软键盘文本走 KWin 自己的文本入口**。`ANLAND_DEVICE_IN_TEXT_INPUT` 之前只做按键注入，
  中文与 IME 组合串进不去；改为 `InputMethod::commitText()`（KWin 的 text-input
  v1/v2/v3 → internalContext，键码回落走 keysym + 临时 keymap），与 Mutter 侧既有
  文本入口等价（`ede701b`，配套 `ubuntu2604_v5/kwin.patch` 两个 hunk）。
- **未验证**：软触摸真机输入文本尚未回归（此前只用 ADB 输入验证，不作数）。

## 0.1.8-mtk · 2026-11-30（天玑 WD 桌面打通：首帧 + XWD + 输入）

天玑（MediaTek / Mali）第一次出可用桌面。高通那侧这条线上没有改动，0.1.7-qcom 的产物照旧可用。

- **W29 天玑首帧上不去**。根因不在 GPU，不在驱动，在 fd 取错：MTK gralloc 的
  `native_handle_t` 是 `numFds=3 numInts=76`，`data[0]` 是 `anon_inode:gralloc_extra`（size 0），
  像素 dma-buf 在 `data[1]`。两处写死 `handle->data[0]` 的代码（收集、呈现）拿 size 0 的 fd，
  guest 导入必然 `KBASE_IOCTL_MEM_IMPORT failed: Cannot allocate memory`。高通只有 1 个 fd，
  所以同一行在原平台一直是对的。
  修法：新增 `pick_pixel_fd()`，按 `/proc/self/fd/N` 的 readlink 认 `/dmabuf` 前缀，
  认不到退 `data[1]`、再退 `data[0]`；`host/wd/present.rs` 同步（`pixel_fd()`）。
  真机：首帧到达、`KBASE_IOCTL_MEM_IMPORT failed` 0 条、`doro-gnome-shell.log` 里
  `runtime check failed` 0 条（高通那边是 34863）。
- **XWD 在天玑可用**。同一个 `libld.so`、同一份 mutter，`Xwayland :0` 起来并且 accept 正常，
  `xdpyinfo` 接到 `X.Org 23.2.6`，`xterm` 窗口直接出现在 WD 桌面并能交互。
  不需要为天玑再加补丁；高通 0.1.7 的 `accept→accept4` 修复是 Husk 侧改动，两边共用。
- **输入真机验收**：指针可达 x≈2399（右边缘），点击 / 双击 / 右键在左 dock、顶部时钟、
  右上状态区、左右桌面图标上都成立。横屏左边缘脏块在天玑上**没有复现**。
- **帧率**：`dumpsys SurfaceFlinger --latency` 两次采样都是 60.69 fps（frames=126 / span=2.076 s）。
- **设置页图形路线**：探测到 `ro.hardware.vulkan=mali` + `/dev/mali0` + PanVK ICD，
  判定 PANVK，页面显示「Mali · PanVK / Zink → PanVK → kbase」，与 rootfs `gpu-env`
  （`GPU_FAMILY=mali-kbase`、`VK_ICD=husk_panvk_guest.json`）一致。
- 证据：`docs/design/evidence/378-wd-mtk-first-frame-20261130.md`（首帧 + 帧率）、
  `docs/design/evidence/379-wd-mtk-xwayland-input-20261130.md`（XWD + 输入 + 探测）。
- **渲染路径订正**：先前据 mutter 一行 `Created surfaceless renderer without GPU` 误判成软件合成。
  实际 gnome-shell 进程 environ 是 `MESA_LOADER_DRIVER_OVERRIDE=zink` / `GALLIUM_DRIVER=zink`，
  maps 里有 `libgallium` + `libvulkan_panfrost_husk.so`，即 zink → PanVK → kbase 的 GPU 路径；
  那句日志指的是没有 KMS/DRM 扫描输出，不是软件渲染（证据 379 §5）。
- **长稳**：用户 2026-11-30 判定通过（会话连续运行 + 反复交互无崩溃，证据 379 §6，USER_STATED）。
- **剪贴板双向（天玑）**：安卓 → 桌面已实测，系统剪贴板内容 `HUSKCLIP-A2` 11 字节、
  logcat `剪贴板：安卓 → 桌面 11 字节 ret=0`（证据 380 §2）；桌面 → 安卓在上一会话实测（证据 380 §3）。
- **W30 安卓复制回桌面拿不到新内容**：Android 10+ 只允许前台应用读剪贴板，后台监听被系统拒绝
  （logcat `Denying clipboard access … application is not in focus`）。修法：`onResume` /
  `onWindowFocusChanged` 补 `syncClipboardFromAndroid()`，`WdClipboard.syncToGuest(reason)` 加去重。
- **长稳**：17:04 起连续运行 ≥30 分钟，反复切前后台、开合设置窗口、读写剪贴板，无崩溃
  （证据 380 §5，USER_STATED）。
- 直接触摸 mode 3、帧率长测：真机验收通过。

## 0.1.7-qcom · 2026-11-29（Xwayland 接入 + 软键盘文本通道）

- **W27 Xwayland 起不来**。根因不在 WD、不在 mutter：aarch64 上 `accept(2)` 存在，但 Android 对本应用的
  seccomp 直接返回 `ENOSYS`，Xwayland 的 xtrans 只调 `accept`，第一个客户端就死，Shell 跟着退出。
  修法在 Husk 侧 `runtime/crates/path-shim/src/lib.rs`：`accept` 落到 `accept4`（nr 242），
  与 PRoot 的做法一致。Husk 提交 `2aac7f3`。
  产物 `libld.so` 1,263,104 B，sha256 `0c55ff383bc4e3d1891b997ca2a134aca47e25d87598a66f1bf5d773766c744d`。
  真机验收：`X0`/`X1` socket 建出、`X Wayland crashed` 计数 0、xterm 窗口正常出现在 WD 桌面并能交互。
- **W28 安卓软键盘文字进不了桌面**。补 `INPUT_TYPE_TEXT_INPUT` 的应用侧接线：
  `WdIme.kt` 挂 1×1 透明 `EditText`，`BaseInputConnection.commitText/setComposingText`
  增量转 UTF-8 → `WdBridge.textInput` → `nativeTextInput` → `INPUT_TYPE_TEXT_INPUT`；
  退格/回车转 evdev 14/28。不抢焦点、不弹键盘，唤醒逻辑一行不加。
- 文档口径订正：`wd-interface-parity.md` 的 `INPUT_TYPE_KEY` / `INPUT_TYPE_CLIPBOARD` / `INPUT_TYPE_TEXT_INPUT`、
  `wd-settings-parity.md` 的 `clipboardEnable` 与三指手势，原先标未接，与代码和真机验收冲突，已改。
- 证据：`docs/design/evidence/377-wd-xwayland-accept4-ime-20261129.md`。

## 0.1.6-qcom · 2026-11-29（剪贴板打通）

> 验收补充（2026-11-29 真机验收）：剪贴板**双向实测通过**（桌面→安卓、安卓→桌面）；
> 三指/双指上滑出「显示应用」通过；键盘可用；触摸板长按右键 + 震动通过；
> 长稳与 60 fps 经日常连续使用确认。
> 下面 0.1.0 条目里「仍未接：键盘/IME、剪贴板」是当时的历史状态，已在 0.1.6 关闭。

- **W26 剪贴板双向桥**。之前两个方向都不通，根因在两侧：
  - 客人侧：`meta-backend-anland.c` 里剪贴板是桩，注释写着「第一阶段未接；先丢弃」，
    编译树里连 `meta-anland-clipboard.c` 都没有；
  - 应用侧：没有任何剪贴板代码，连 producer 发的 `OUTPUT_EVENT` 都没有线程去读。
- 客人侧已按上游补回：新增 `meta-anland-clipboard.c/.h` 并入 `backends/anland/meson.build`，
  后端接 7 处（include、字段、`meta_anland_clipboard_new`、把丢弃桩换成
  `meta_anland_clipboard_set_from_consumer`、`deactivate_consumer` 解绑、
  consumer 激活时 `set_device`、`dispose` 释放）。
- 应用侧：事件线程读 `OUTPUT_TYPE_CLIPBOARD` → JNI 回调写系统剪贴板；
  `nativeSendClipboard` 用 `push_input_event_with_length` 发 `INPUT_TYPE_CLIPBOARD`；
  `WdClipboard` 监听系统剪贴板变化回推；会话连接时做一次初始同步。
- `mutter/mutter-46.2-huskwd.patch` **重新生成**：由 pristine `mutter-46.2-src.tar.gz`
  对比打好补丁的源码树得到，54 个文件、11k 行，已包含 `meta-anland-clipboard.c/.h`。
  校验：`git apply --stat` 通过；相对 0.1.5 的补丁无文件丢失，仅 +2 个剪贴板文件。
- 构建环境记录：本机 rootfs 的 `usr/lib/aarch64-linux-gnu/libc.so` 原是直连 `libc.so.6`
  的软链，缺 Debian 链接脚本，导致 `__stack_chk_guard` 链接失败；已按 Debian 原样写成
  `GROUP ( libc.so.6 libc_nonshared.a AS_NEEDED ( ld-linux-aarch64.so.1 ) )`。
- 门禁修复：`src/protocol/SHA256SUMS` 停在 0.1.2，`display_producer.c` 与
  `meta-anland-input.c` 在 0.1.4/0.1.5 被改过却没刷新，导致 `audit-wd-bundle` 一直是红的。
  本轮按当前树重算这两条，`make check` 恢复 PASS（vendored 61 files，pin 不变）。
- 库在设备内原生 aarch64 重编：468/468 目标通过，`libmutter-14.so.0.0.0` 3,701,968 字节。
- 双向粘贴真机验收通过（上表 W26 条目；2026-11-30 复验见 evidence 380）。

## 0.1.5-qcom · 2026-11-29（高通端收官 + 发布命名）

- 发布命名确定：**按 SoC 后缀出两个产物，不用分支** ——
  `HuskWD-<ver>-qcom`（高通）、`HuskWD-<ver>-mtk`（天玑，0.1.8 起已发布）。
  两线共用协议与 daemon，只差 GPU profile 与驱动侧补丁。

## 0.1.5 · 2026-11-29（高通端 WD 桌面收口）

- 直接触摸改回与上游 `anland-termux` `MainActivity.handleTouchEvent()` **一行对一行**：只发
  DOWN/UP/MOVE/CANCEL + 每事件一次 `TOUCH_FRAME`，不发指针、不清 id、不补 Update（W22）。
  `mutter 46 src/` 无任何 `CLUTTER_TOUCH_BEGIN` 代码 → 触摸拖窗在 GNOME 46 不存在，标 OUT-OF-SCOPE。
- 新增 W23：双指（从底部起）/三指上滑 → 注入 `Super+A` 打开「显示应用」；真机验收通过。
- 新增 W24：Ubuntu Tiling Assistant 在 `_onMoveFinished` 接管贴边并抛异常（`Error in size change
  accounting`），是「拖窗回原位/缩最小/往左顶」的真因；已 `gnome-extensions disable` 处置，
  固化进初始化待做。
- 后端 `touch→pointer` 仿真保留但**默认关闭**（`HUSK_WD_TOUCH_POINTER=1` 才开）：实测它把每次触摸
  变成鼠标按下，会改掉点击/滚动语义。
- `LEDGER.md` §10 改写为总账：高通端 WD 桌面完成，持久化按用户决定关闭，剩余项列清。

## 0.1.4 · 2026-11-29（横屏左边缘脏块根治方向锁定）

- **W21**：横屏 2362×1080 下"最左 65px 全高脏块 + dock 被盖住"定位为 **Adreno 825 的 GMEM 路径**。
  `TU_DEBUG=sysmem`（绕开 GMEM）后症状完全消失，撤掉即复现；`noubwc` 无效。
- 依据：825 的 gmem/sysmem 参数在上游与 `whitebelyash/mesa-tu8` 中均未实机验证
  （补丁库原注释："no a825 device to test"）；lfdevs 兼容表把 825 标为实验性。
  我们的 Turnip 与其 noble 包 **md5 相同**，故"缺补丁/版本旧"排除。
- 处置：`etc/husk/gpu-env.extra` 加 `!TU_DEBUG=sysmem`；**发布门禁：仅 Adreno 825 生效，
  禁止全局下发**（其它 Adreno 会失去 GMEM 加速）。
- evidence 376；同时写入本轮 3 条被推翻的错误结论（抓帧不能排除 GPU / dconf 需正确 HOME /
  软件渲染 A/B 必须走 gpu-env.extra），防止复发。

## 0.1.3 · 2026-11-28（设置项 1:1）

- 设置键名与默认值逐条对齐上游 `Prefs.java`（`WdSettings`），尺寸/视口规则照搬
  `LorieView.getDimensionsFromSettings` 与 viewport 的 `drawW/drawH`（`WdGeometry`）：
  `displayStretch=false` 等比居中留黑边、`true` 拉伸铺满；`adjustResolution` 方向相反时交换宽高。
- 桌面尺寸改为**当前方向**（竖屏进入 = 竖屏桌面），运行中翻转则重开会话（W17，协议限制）。
- `docs/design/wd-settings-parity.md` 重写为逐键对照（含上游默认值与 WD 状态）。

## 0.1.2 · 2026-11-28（接口对齐 + 视口）

- 新增 `host/wd/interfaces.rs`：把上游 `protocol.h` 的**每个**接口都包了一层同名方法
  （screen info / dmabufs / select / refresh_done / touch / key / pointer motion·button·axis /
  display refresh / clipboard / text input / action / tablet tool·position·tilt·frame），
  `ffi.rs` 补齐同族构造器与 `push_input_event_with_length` / `poll_output_event` / 两个回调。
- 视口按 X11 规则铺满：`ASurfaceTransaction_setGeometry`（源=客人桌面尺寸、目标=View 尺寸）。
- 修 W15（呈现线程与 detach 竞争 → SIGSEGV）与 W16（竖屏只出上半屏）。
- 新增 `docs/design/wd-interface-parity.md`、`docs/design/wd-settings-parity.md`。

## 0.1.1 · 2026-11-28（真机跑通）

WD 链在 OPPO PLE110（Adreno 825 / Android 16）上端到端跑通：桌面起得来、画面不闪、
指针与滚轮可用。过程里撞到的 14 个缺陷全部记账，见 `docs/design/wd-defect-ledger.md`；
输入语义与标定单独成篇，见 `docs/design/wd-input-map.md`。

要点：

- 消费端 API 拆成 `listen` / `attach` / `detach`：监听必须在会话启动前建好（W1）。
- `set_screen_info` 用毫赫兹；环宽对齐 16px；`RING_BUFS = 1`（W2/W3/W5）。
- 上屏层 `setZOrder(..., 1)`，否则 SurfaceView 黑层同级抢帧（W6）。
- 输入：绝对+相对同时给（W10）、连续值+discrete 同发（W11）、
  双指手势期间冻结指针（W12）、横轴也要发（W13）、按上游 120px/格 标定（W14）。

文档按 Husk 仓库的账目格式补齐：`LEDGER.md`（总账 38 条）、
`docs/{ARCHITECTURE,RUNNING,STATUS,LIMITATIONS,COMPATIBILITY,RESULTS}.md`、
`docs/design/wd-input-map.md`、evidence 374。

仍未接：键盘/IME、剪贴板、HDR、音频、相机。

## 0.1.0 · 2026-11-28

### 首次建档（从 husk 仓库拆出）

WD 呈现链原本长在 husk（运行时）仓库里，许可和职责都混淆了。本版本把它独立成库：

- `src/protocol/`：上游 `SuperTurtleDev/anland` 分支 `legacy` @ `c1f3916` 快照，61 文件，GPL-3.0，
  带 `PROVENANCE.md` 与 `SHA256SUMS`。
- `mutter/mutter-46.2-huskwd.patch`：Anland 后端移植到 Ubuntu 24.04 的 mutter 46.2
  （52 文件、+10311/−26、SHA-256 `423d4caa…`）；干净 46.2 树零 reject，`meson -Danland=enabled`
  + `ninja` 275/275，产物 `mutter --help` 出现 `--wd` / `--wd-socket`。
  第一阶段只接显示 + 输入；HDR/色彩、剪贴板、音频、相机不移植；fence 走同步回退。
- `host/wd/`：宿主侧参考实现（`libdisplay_consumer` 封装、进程内 daemon、AHardwareBuffer 环 +
  `ASurfaceTransaction_setBuffer` 上屏）。同一份逻辑已按 C 重写进应用侧 `app/src/main/cpp/`。
- `tools/probe/wd-egl-dmabuf-probe.c`：真机 PASS 15 / FAIL 0。
- `tools/ci/audit-wd-bundle.sh`：进 `make check`，实跑 `PASS (61 files, c1f3916f)`。
- `docs/design/`：社区实现清点、46↔48 逐文件差异、许可边界、落地总账、两份 evidence。

### 未完成（→ 0.1.1 已闭环）

- ~~guest 侧 Anland 版 mutter 未装进 runtime，`gnome-shell --wayland` 端到端未跑~~（2026-11-28 已补上并真机验收）
  → 0.1.1 真机跑通，evidence 374。
- ~~宿主侧输入尚未接 anland 的 `push_input_event`（仍走 uinput → libinput）~~
  → 0.1.1 已接：指针 / 按键 / 滚轮 / 触摸全部走协议通道。
