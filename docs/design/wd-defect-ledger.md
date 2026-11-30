# 缺陷账本（Defect ledger）· WD

> **结论以 [`LEDGER.md`](../../LEDGER.md) §5 为准。** 这里只追加、不改写历史条目。

规则：**只追加，不覆盖、不重编号。** 每条带：编号 · 一句话 · 证据 · 状态 · 验证方式。
状态取值：OPEN / FIXED / VERIFIED / OUT-OF-SCOPE / UNKNOWN。
设备：OPPO PLE110（Adreno 825 / KGSL / Android 16），应用 `com.linuxhub.myth.husk`，2026-11-28。

| 编号 | 一句话 | 证据 | 状态 | 验证 |
|---|---|---|---|---|
| W1 | 消费端只在拿到 Surface 时建监听 socket，而 mutter 启动第一件事就是 connect `display.sock` → 互等 → Shell **exit 139** | evidence 374 §1：会话日志为空（脚本第一行都没跑到），而同一条命令 adb 直连 guest 可跑 | **FIXED** 监听/挂载拆成 `listen` / `attach` / `detach`，监听在会话启动前建 | 首帧计数 > 0，会话活过 60 s |
| W2 | `set_screen_info` 的刷新率单位是**毫赫兹**，传 60 被判非法，虚拟显示器建不出来 | mutter 报 `invalid screen information` | **FIXED** 传 `refresh_hz * 1000` | 日志出现 `Added virtual monitor Meta-0` |
| W3 | 环宽 2362×4 字节不是 64 的倍数，GPU 侧 `vkCreateImage` 直接失败 | Turnip 拒绝建 image，出不了帧 | **FIXED** 宽度向上对齐到 16px（2362 → 2368），stride 按实际宽回填 | 帧计数开始增长 |
| W4 | 帧计数只在 `attach` 之后自增，attach 之前推上来的帧被丢弃 → 首帧判定永久等待 | 界面全黑但 producer 在推帧 | **FIXED** 无 Surface 时也计数 | 首帧判定通过 |
| W5 | 环里 3 块 buffer，producer 只写一块，另两块常黑，消费者按序轮换 → **闪屏** | 连拍 6 张：黑帧 ~12 KB、有效帧 1.2–2.1 MB 交替出现 | **FIXED** `RING_BUFS = 1` | 连拍 6 张全为有效帧 |
| W6 | 闪屏修完仍有黑层轮换：SurfaceView 自身黑底与自绘层同级竞争 | 图层面板两个同级层交替 | **FIXED** `ASurfaceTransaction_setZOrder(…, 1)` | 黑层消失，连拍无黑帧 |
| W7 | mutter 46 在无 systemd user session 时 X11 policy 为 MANDATORY，强拉 Xwayland；Xwayland 崩 → Shell **exit 1** | 日志 `X Wayland crashed; exiting` | **FIXED（临时）** 会话加 `--no-x11`；Xwayland 是下一道门，不是放弃 | 桌面正常起来 |
| W8 | `/tmp`、`/tmp/.X11-unix` 缺 sticky 位 → mutter **exit 133** | `Directory "/tmp/.X11-unix" is not writable` / missing sticky bit | **FIXED** `chmod 01777`（`File.setWritable` 设不了 sticky） | 退出码 133 消失 |
| W9 | mutter 私有库同时装在 `usr/lib/aarch64-linux-gnu/` 与 `mutter-14/`，同 soname 两份；gjs 经 typelib dlopen 到第二份 | `cannot register existing type 'ClutterActor'` → Shell exit 1 | **FIXED** 私有库只留 `mutter-14/`，全局那份删除并在初始化里清理 | gjs 正常加载 |
| W10 | 指针只给相对量、x/y 填 0，mutter 走 `notify_absolute_relative_motion(x,y,dx,dy)` → 每次把指针设到 (0,0) | 指针固定被拽到左上角 | **FIXED** 绝对位置（桌面缓冲像素）+ 相对位移同时给 | 指针跟手 |
| W11 | `pointer_axis.discrete` 恒 0 → mutter 不发 `notify_discrete_scroll` → GTK/Xwayland 收不到格数 | 只有 Clutter 客户端滚，GTK 不滚 | **FIXED** 连续值 + 整格数同发（10 单位 = 1 格） | X11 应用可滚 |
| W12 | 双指滚动时**指针乱闪**：①抬起一根手指后剩下那根被当单指拖动；②指针位置状态存在手势对象里，本次手势没走绝对定位就"未知"，被重新拽到屏幕中心 | 现场手测复现，代码核对出两处状态归属错误 | **FIXED** ①第二指落下后到全部抬起前冻结指针（上游 `mSuppressCursorMovement`）；②指针位置改为跨手势保持 | 真机验收（W25 回退后 2026-11-29） |
| W13 | 双指左右滑没反应：只发了 `AXIS_VERTICAL`，横向轴（axis=1）从未发过 | 代码核对 | **FIXED** 横竖轴都发，方向按"内容跟手"取负 | 真机验收（W25 回退后 2026-11-29） |
| W14 | 滚动速度比 X11 快约 6 倍：自拟 0.5 单位/px，上游是 `value / 120` 一格 | 上游 `cmdentrypoint.c` `case 4: // BUTTON_SCROLL` → `valuator = value / 120` | **FIXED** 按上游标定 120px ≈ 一格 = 10 单位 | 真机验收（W25 回退后 2026-11-29） |
| W15 | 呈现线程裸读 `surface_control`，detach/attach 另一条线程释放它 → use-after-free；`nativeStop` 持锁 join 呈现线程 → 死锁 | 改设置/转屏后应用与 guest 一起没（139） | **FIXED** 呈现循环持锁访问图层；`nativeStop` 只持锁置标志，再在锁外 teardown | 转屏与改设置不再崩 |
| W16 | 从未设置 `setGeometry`，缓冲按自身尺寸摆放，竖屏只出上半屏；`surfaceChanged` 同 Surface 直接被跳过 | 竖屏下半黑、随后退出 | **FIXED** 视口=View 尺寸、源=客人尺寸（等价 X11 viewport 铺满）；同 Surface 尺寸变化也重算目标矩形 | 竖屏铺满 |
| W17 | 横屏进桌面后**指针只能到屏幕中间**（右侧一半点不到）：`status()` 报的桌面尺寸是启动瞬间的 `currentWindowMetrics`（自然方向 1080×2362），而实际 Surface 是 2362×1080 → 触摸板 `desktopW=1080`、`scale=1080/2362=0.457`，指针被 clamp 在 1080 | logcat `geom view=2362x1080 status=1080x2362 desktop=1080x2362`（09:09）；修复后同一条变 `status=2362x1080 desktop=2362x1080`（09:12），手测右侧可达 | **FIXED** 应用侧 `WdRuntime.attachSurface()/resize()` 以真实视图尺寸为准覆盖 `width/height` | 指针可到最右；logcat geom 行 view==desktop |
| W18 | 用 `gdbus EnableExtension ubuntu-dock@ubuntu.com` 启 dock 返回 `(true,)`，但扩展实际**没启用**（`state=6 / enabled=false`），dock 因此一直不出现 —— 多轮"已恢复"实际都是假象 | `GetExtensionInfo` 09:29 前后均为 `state: 6.0, enabled: false`；改用 `gnome-extensions enable` 后 `gnome-extensions info` → `Enabled: Yes` | **FIXED** 启用/禁用扩展一律走 `gnome-extensions enable/disable`，不要用 gdbus 返回值当结果 | `gnome-extensions info` 显示 Enabled: Yes 且 dock 可见 |
| W19 | **横屏最左侧 64px 竖带异常**（半透明色斑，盖住 dock；竖屏没有，右侧没有）。颜色会随"当时背后是什么"变化（壁纸绿时是暗绿 `14,64,14`、白窗在底下时是白块 `235,235,235`、dock 默认时是 `34,34,34` 实心整列） | evidence 375：13:18 UTC 前各次 dump/截图与像素统计；`displayconfig` 只有一个 2362×1080@60 scale 1.0 显示器；4 槽帧逐像素相同（仅顶栏分钟数字 42 px 差） | **FIXED（根因在驱动侧）** 2026-11-29：Adreno 825 的 GMEM 路径，权威记录在 Husk **H67** + evidence 376；`TU_DEBUG=sysmem` 绕开 GMEM 后症状完全消失、撤掉即复现（`noubwc` 无变化）。真机验收：横屏 dock 完整、无脏柱 | 症状描述仍在 W21；已否证清单见本节末「REJECTED」与 W21-REJECTED |
| W22 | 直接触摸拖不动窗口（松手回原位 / 缩到最小 / 被推到最左）。**根因不是我们缺功能**：上游 `anland-termux` `MainActivity.handleTouchEvent()`（2329-2380）就是纯触摸，`isMouseEvent()` 对 `SOURCE_TOUCHSCREEN` 直接返回 false；`SuperTurtleDev/anland` legacy 的 `meta-anland-input.c` UP 分支也只带 `.type/.slot`。mutter 46 的 `src/` 里 `grep -rn "CLUTTER_TOUCH_BEGIN|CLUTTER_TOUCH_UPDATE"` **零命中** → GNOME 46 没有任何触摸拖窗代码 | 上游源码 + 设备内 mutter 46.2 源码 | **OUT-OF-SCOPE（GNOME 46 无此能力）** 应用侧已把 mode 3 改回与上游一行对一行（DOWN/UP/MOVE/CANCEL + TOUCH_FRAME，不发指针、不清 id、不补 Update）；后端 touch→pointer 仿真保留但**默认关闭**（`HUSK_WD_TOUCH_POINTER=1` 才开），因为实测它会把手势变成鼠标按下 | 真机：单指划屏/短按可用 |
| W23 | 双指/三指上滑 → 显示应用（Ubuntu dock 左下角那个按钮的效果）。上游没有这条手势，是用户明确要求的增量 | 2026-11-29 需求 | **VERIFIED（2026-11-29 真机验收）** 后端 `meta-anland-input.c`：3 指任意位置、上推 > 20% 屏高且横向 < 30% → 注入 `Super+A`；2 指需从底部 35% 内起步、上推 > 30%（避开两指滚动）；触发前先给合成器发 CANCEL 再注入按键 | 2026-11-29 真机验收：三指上滑出「显示应用」 |
| W24 | 拖窗口松手被贴边/缩到最小/回原位：Ubuntu **Tiling Assistant** 扩展在 `_onMoveFinished` 接管并 `tile()`，自己还抛异常，同时把 mutter 尺寸记账搞坏 | 日志：`Error in size change accounting.` + `Gjs-WARNING ... tile@tiling-assistant@ubuntu.com/src/tilingWindowManager.js:123` / `_onMoveFinished@moveHandler.js:236` | **FIXED（环境侧，已处置）** 会话内 `gnome-extensions disable tiling-assistant@ubuntu.com` → `Enabled: No / State: INACTIVE`；固化进初始化待做 | `gnome-extensions info` 已确认 INACTIVE |
| W26 | 剪贴板双向不通：桌面里复制的东西到不了安卓，安卓复制的东西进不了桌面 | 两侧都缺：①设备侧 `meta-backend-anland.c` 里剪贴板是桩「第一阶段未接；先丢弃」，编译树中不存在 `meta-anland-clipboard.c`；②应用侧无任何剪贴板代码，producer 的 `OUTPUT_EVENT` 没有线程读取 | **VERIFIED（2026-11-29 真机双向实测）** 客人侧补 `meta-anland-clipboard.c/.h` + meson 条目 + 后端 7 处接线；应用侧事件线程读 `OUTPUT_TYPE_CLIPBOARD` → JNI 写系统剪贴板，`nativeSendClipboard` 用 `push_input_event_with_length` 发 `INPUT_TYPE_CLIPBOARD`，`WdClipboard` 监听系统剪贴板回推 + 连接时初始同步；库设备内原生 aarch64 重编 468/468 | 2026-11-29 真机双向实测通过：桌面→安卓、安卓→桌面 |
| W25 | 触摸板是否改用上游 `anland-termux` 的 `VirtualTouchpad.java` | 2026-11-29 实测：上游该文件只有 `0x110`（左键）与 `0x111`（两指点按=右键），**没有任何长按右键、没有 `performHapticFeedback`**，长按是「按住左键拖拽」 | **REJECTED** 已原样复制过并装机，实测反馈「触摸板难用、长按不是右键、震动反馈没了」→ 已删除复制来的文件，`WdTouchInput.kt` 回到提交版（长按 = 右键 + `HapticFeedbackConstants.LONG_PRESS` 震动，`0x172` 处 `BTN_RIGHT` 分派），重编装机 | 真机验收：长按出右键、有震动 |
| W27 | Xwayland 起不来：点进桌面报「GNOME 已退出，退出码 1」，日志 `_XSERVTransSocketUNIXAccept: accept() failed` 反复 + `Failed to init X11 display` + `X Wayland crashed; exiting` | 探针实测：fd 7 为真 `SOCK_STREAM`，`fstat`/`getsockopt` 正常，`accept` 返回 `errno=38`（ENOSYS）。Android seccomp 对该 app 屏蔽 `accept`，而 aarch64 有 `accept4` | **VERIFIED（2026-11-29 真机验收）** 修在 Husk `runtime/crates/path-shim/src/lib.rs`：`accept` → `accept4`（nr 242），同 PRoot 做法，Husk 提交 `2aac7f3`。产物 `libld.so` 1,263,104 B sha256 `0c55ff38…` | 真机：`X0`/`X1` socket 建出、`X Wayland crashed` 计数 0、xterm 窗口出现在桌面并可输入命令、连续跑 90 s 无崩；2026-11-29 17:16 复验 xterm 仍在 |
| W28 | 桌面里点输入框，安卓软键盘弹出但文字进不了 guest，`INPUT_TYPE_TEXT_INPUT` 无人发 | 协议端早有 `INPUT_TYPE_TEXT_INPUT`（`protocol.h` L64/L134），应用侧无发送者 | **VERIFIED（2026-11-29 真机验收）** 应用侧新增 `WdIme.kt`：1×1 透明 `EditText` + `BaseInputConnection.commitText/setComposingText` → 增量 UTF-8 → `WdBridge.textInput` → `nativeTextInput` → `INPUT_TYPE_TEXT_INPUT`；退格/回车转 evdev 14/28；不抢焦点、不弹键盘 | 2026-11-29 真机验收：桌面输入框可正常输入文字 |
| W30 | 安卓复制后回桌面，桌面拿不到新内容：Android 10+ 只允许前台应用读剪贴板，后台监听器被系统直接拒绝 | logcat `E ClipboardService: Denying clipboard access to com.linuxhub.myth.husk, application is not in focus nor is it a system service for user 0` | **FIXED（2026-11-30 天玑）** `MainActivity.onResume` / `onWindowFocusChanged` 补 `syncClipboardFromAndroid()`，`WdClipboard.syncToGuest(reason)` 加 `lastText` 去重；应用侧改动留在 LinuxHub-2.0 工作区，按约定不提交 | 证据 380 §4：`windowFocusGained 安卓 → 桌面 14 字`、`初始同步 安卓 → 桌面 11 字` |

## 附录：责任面
- 协议/语义（W1 契约、W2、W10、W11）：`src/protocol/`。
- 环与上屏策略（W3–W6）：宿主侧消费端（本仓库 `host/wd/` 参考实现 + 应用侧 C 重写）。
- 会话与打包（W7–W9）：运行时/应用侧，登记在此以免丢失因果。
- 输入实现（W12–W14）：应用侧手势状态机，语义来自 X11 上游，见 `wd-input-map.md`。
- 呈现保活/视口/指针/扩展启用（W15–W18）：应用侧 `WdRuntime` 与初始化固化；横屏左边缘竖带（W19）：**未定位**，取证见 evidence 375。

## REJECTED（已否证的假设，不要重试）

| 假设 | 否证方式 | 结论 |
|---|---|---|
| 4 个 dmabuf 槽内容不同 / 某槽陈旧 | 连导 4 个槽整帧：slot1 vs slot2 仅 42 px 差（顶栏分钟数字），slot2 vs slot3 **0 px** | 否证 |
| mutter 对离屏 framebuffer 一律裁剪重绘（`should_use_clipped_redraw` 的 `COGL_IS_OFFSCREEN` 捷径）导致漏画 | 把该捷径收窄为「只有 shadowfb 才允许」，编进 `libmutter-14`（sha `2d2b3cb0…`）并实测在跑，**斑块不变** | 否证（该改动已回滚，重编回原库 `986a47d4…`） |
| 视图走 shadow framebuffer 导致 blit 局部 | `meta-renderer-native.c` 里 virtual CRTC 分支 `use_shadowfb = FALSE`；`clutter_stage_view_has_shadowfb()` 为 FALSE | 否证 |
| `CLUTTER_PAINT=disable-clipped-redraws` 能规避 | 写进 `etc/husk/gpu-env.extra` 并重启会话，斑块不变 | 否证（该行已删） |
| dock 自身背景 / 面板模式 / 阴影 / 模糊 | 扩展源码无 `BlurEffect`、无 `box-shadow`；`extend-height` 面板模式开关、`transparency-mode`、`background-opacity`、`custom-background-color`、`autohide`、`intellihide`、禁用 `ubuntu-dock` / `ding` 扩展全试过均不改变；禁用 dock 后竖带消失但**竖屏无问题**这一事实与该解释矛盾 | 否证（作为根因） |
| 换壁纸 / 主色可改变斑块归属 | 改 `picture-uri`(绿) 与 `primary-color`(红) 后斑块不消失，且 `doro-wallpaper-guard` 会秒改回 | 否证 |
| 改桌面分辨率（如 1280×720，宽×4 可被 16 整除） | 用户实测无效 | 否证 |
| 显示器几何/多显示器错位 | `org.gnome.Mutter.DisplayConfig.GetCurrentState`：1 个显示器，2362×1080@60，scale 1.0，logical `(0,0)` | 否证 |

## 已确认的环境事实（横屏，2026-11-29）

- 面板 2362×1080，`mDisplayRotation=ROTATION_90`，408dpi；宿主 buffer `2362x1080`，**stride=2368 px（9472 B）**，4 槽
- guest 横屏会话 dump：`layout=0,0 2362x1080 scale=1.000 fb=2362x1080`（08:43 与 09:18 两次一致）
- guest 竖屏会话 dump：`layout=0,0 1080x2362 scale=1.000 fb=1080x2362`（09:37）
- 竖屏无斑块、横屏仅最左有斑块（**用户现场确认**）

## 本轮改动清单（2026-11-29，A=有效 / B=无效）

> 目的只有一个：**别再重复改**。下面出现过的条目，下轮直接跳过，除非有新证据。

### A 有效（已验证）

| # | 改动 | 证据 |
|---|---|---|
| A1 | 应用侧 `WdRuntime.kt` 的 `attachSurface()` / `resize()` 用**真实视图尺寸**覆盖 `this.width/height` | logcat `geom view=2362x1080 status=2362x1080 desktop=2362x1080`；修复前 `status=1080x2362 desktop=1080x2362` → 指针被 clamp 在 1080、只能滑到屏幕中间。手测：右侧可达 |
| A2 | 扩展启用/禁用一律走 `gnome-extensions enable/disable` | `gdbus EnableExtension` 返回 `(true,)` 但 `GetExtensionInfo` 仍 `state=6 / enabled=false`（多轮"已恢复"是假象）；改后 `gnome-extensions info` → `Enabled: Yes` |
| A3 | gsettings 全部回原值：壁纸 `warty-final-ubuntu.png`、`primary-color #2c001e`、dock `LEFT / autohide=false / intellihide=true / custom-background-color=false / opacity=0.8 / transparency=DEFAULT` | `gsettings get` 逐项核对 |
| A4 | mutter 后端 **touch→pointer 仿真**：slot 0 驱动 core pointer 并按住 `BTN_LEFT`，TOUCH 事件照发（libinput 对真触摸屏做的同一件事） | 写进 `mutter/mutter-46.2-huskwd.patch`（`touch_emulated_button_pressed` / `emulate_pointer_release` / `emulate_pointer_from_touch`），随 `libmutter-14` 一起编。**运行验收通过**：真机手测点击、拖动、边缘拉伸、松手位置均正确 |

### B 无效（试过、已回滚，勿重试）

| # | 改动 | 结果 |
|---|---|---|
| B1 | `meta-stage-impl.c` `should_use_clipped_redraw()`：把 `COGL_IS_OFFSCREEN ⇒ 允许裁剪重绘` 收窄为只在 `has_shadowfb` 时允许 | 编进 `libmutter-14`（sha `2d2b3cb0…`）实测在跑，**斑块不变**。源码已回滚，重编出原库 `986a47d4…`（**未安装**） |
| B2 | `CLUTTER_PAINT=disable-clipped-redraws`（写 `etc/husk/gpu-env.extra`） | 无变化，行已删 |
| B3 | dock 层：`custom-background-color` 红/绿、`transparency-mode=FIXED`、`background-opacity=1.0`、`autohide`/`intellihide` 切换、禁用 `ubuntu-dock` / `ding` | 均不改变斑块 |
| B4 | 换壁纸 / `primary-color`（绿、红） | 无效，且被 `doro-wallpaper-guard` 秒改回，测不出稳定判据 |
| B5 | 改桌面分辨率（1280×720 等） | 用户实测无效 |

### C 已排除的假设（别再拿回来）

- 4 个 dmabuf 槽内容不同 / 某槽陈旧 → 4 帧逐像素相同（仅顶栏分钟数字差 42 px）
- dock 自身背景 / 面板模式 / 阴影 / 模糊 → d2d 无 `BlurEffect`、无 `box-shadow`
- 显示器几何错 / 多显示器 → `DisplayConfig`：1 个显示器，`2362x1080@60`，scale `1.0`，logical `(0,0)`
- 右侧也有问题 → 用户已更正：**只有最左**

### D 唯一还没被否掉、也没被证实的方向

左边缘 64px 竖带只在横屏出现、竖屏没有、右侧没有，目前**没有可用解释**。往下只剩一步取证：**横屏同一刻**同时取 `view 尺寸 / dump layout+fb / stride`，并**按 stride 校正 dump 的 `read_pixels`**（现读数可能不认 pitch —— 测量手段本身可疑，见 evidence 375 §7）。取证前不再给根因解释。

## W20 用户明确纠正（2026-11-29 11:0x，USER_STATED，不得再反驳）

用户原话（重复强调多次）：

- **dock 图标是完整的**，不是黑块、不是没画、不是画错、不是被压扁。
- **dock 栏本身也是完整的**。
- 真实症状是：**前面有一层东西把它们全挡住了**；该层半透明、会跟着壁纸变色、"大概一格一格"。
- 结论（用户判断）：**渲染没问题，问题在"前面那层遮挡 / 合成顺序"**。

本条覆盖此前所有"图标空白/图标变黑块/图标被压扁"的描述 —— 那些是观察错误，作废，不再作为推理依据。

## W21 横屏左边缘脏块（WM 侧症状）

**根因不在本仓库**：Adreno 825 的 GMEM 路径问题，权威记录与证据在 **Husk 仓库 `H67`** +
`docs/design/evidence/376-wd-a825-gmem-sysmem-20261129.md`。本节只保留 WD/合成侧的观测事实。

### 事实（本仓库相关部分）

1. 用户口径（USER_STATED，见 W20）：dock 图标与 dock 栏本身完整，是**前面有一层东西盖住**，
   该层跟着壁纸变色、按单元格"一格一格"。
2. 像素量化（FACT）：该层 = **65px 宽 × 整屏高**的半透明柱，右边界 1px 硬竖线，顶端 `y≈62` 硬横线；
   壁纸斜边穿过它连续（只是被压暗）；其下为等间距圆角黑块。
3. 只在该 GPU + 该尺寸出现：竖屏（1080×4=4320B 整除）正常，横屏（2362×4=9448→9472B，stride 2368）出错。
4. 修复侧一句话：`TU_DEBUG=sysmem`（绕开 GMEM）后症状完全消失，撤掉即复现；`noubwc` 无变化。
   变量下发与门禁见 Husk `H67`。

### REJECTED（试过、无效，别再试）

| # | 改动 | 结果 |
|---|------|------|
| W21-R1 | `TU_DEBUG=noubwc` / `FD_MESA_DEBUG=noubwc` | 无变化（environ 已核实生效） |
| W21-R2 | dock 设置：`transparency-mode=FIXED`、`custom-background-color`、`background-opacity=1.0`、`dock-position=BOTTOM` | 脏块不消失（切位置也需 disable/enable 扩展才生效） |
| W21-R3 | 改桌面分辨率（早前） | 无效 |

### 本轮被纠正的错误结论（防复发）

1. **"guest 抓帧 == 手机截图 ⇒ 排除 GPU" 是错的**：抓帧经 GL 读回，驱动画错时读回同样错。
   只能排除"上屏拷贝/stride"，不能排除驱动。
2. **"dconf 写不进去" 是错的**：早前 `HOME` 用了 `/home/husk`（app 命名空间不存在）。
   正确 `HOME=$P/home/husk`；且运行中 shell 不热加载，需 `gnome-extensions disable/enable ubuntu-dock@ubuntu.com`。
3. **"软件渲染帧 98% 一致" 作废**：`HuskRuntime.writeGpuEnv()` 每次启动重写 `etc/husk/gpu-env`，
   手改被覆盖，那次会话仍是 zink。A/B 必须走 `etc/husk/gpu-env.extra`。

## W31 呈现停摆：消费者不 ack 时画面冻结 / 黑屏

**发现方式**：用户回报「播几秒闪一下黑屏、鼠标留残影」。先按旧结论查断言，两条断言在
`doro-gnome-shell.log` 里都是 0 次，录像也不会崩（`gst-launch` 正常 EOS、RSS 稳定），
旧判断被推翻，重新读呈现链代码后定位到本缺陷。

### 根因（FACT，代码级）

`anland_scene_legacy.c` 的传输契约是**一次只允许一帧在飞**：

- `legacy_submit()`：只要 `pending_commit` 或 `inflight_commit` 非 0 就直接拒收；
- `pump()`：**只有消费者再次抬起 buffer-ready（要下一块 buffer）时**，才把在飞那帧
  报成 `PRESENTED`。

mutter 侧对应的是 `on_stage_view_present()` 提交后 `inhibit_frame_clock()`，
收到 `PRESENTED` 走 `complete_pending_frame()` 才解禁。于是**一旦那次 buffer-ready 边沿丢了**
（消费者卡顿、SurfaceFlinger 侧换缓冲、应用切前后台等都会），就出现：

1. `frame_pending` 永远为真，帧时钟一直 inhibit → 合成器不再 present；
2. 屏幕上留着最后一帧（冻结），指针覆盖层继续动 → 看是「残影」；
3. 应用侧把 surface 清掉或重建 → 全黑；
4. 传输层 `pending/inflight` 也永远非 0 → 之后每一帧 `submit()` 都被拒，自己恢复不了。

### 修复（`meta-backend-anland.c`）

- 新增 `frame_pending_since_us` / `stalled_frame_count` / `stall_guard_source_id`；
- `on_stage_view_present()` 交付成功后记时间戳；`complete_pending_frame()`、
  `deactivate_consumer()`、`COMMIT_DROPPED` 分支清零；
- 新增 `stall_guard_cb()`，250 ms 轮询；在飞帧超过 **1500 ms** 无 ack 就打一条
  `Anland frame stalled for N ms (count M)`，调用 `invalidate_consumer()` 主动丢会话，
  由既有 200 ms 重连 tick 重建 buffer 并继续出帧。

丢会话而不是只补一次 `notify_presented`：只补通知的话传输层 `pending/inflight` 仍是脏的，
下一帧照样被拒，会变成「永远不会再出帧」。

### 验证（真机，天玑 RMX3357）

| 项 | 数据 |
|---|---|
| 编译 | 设备内原生 aarch64，`readelf -h` → `Machine: AArch64` |
| 运行 | 新 `libmutter-14.so.0.0.0` 装入 rootfs 后重启会话 |
| 1080p60 连播 3 遍 | 3 次 `gst-launch` 全部 `Execution ended after 0:00:10.00`，退出码 0 |
| 停摆告警（新） | 0 次 |
| `clutter_frame_has_result` / `set_result` | 0 / 0 次 |
| 播放结束 | 每遍结束都回到壁纸，不再黑屏 |
| 会话日志总行数 | 200 行，无新增错误 |

证据：`docs/design/evidence/381-wd-frame-stall-guard-20261130.md`。
