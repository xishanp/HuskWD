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
| W12 | 双指滚动时**指针乱闪**：①抬起一根手指后剩下那根被当单指拖动；②指针位置状态存在手势对象里，本次手势没走绝对定位就"未知"，被重新拽到屏幕中心 | 现场手测复现（用户报告），代码核对出两处状态归属错误 | **FIXED** ①第二指落下后到全部抬起前冻结指针（上游 `mSuppressCursorMovement`）；②指针位置改为跨手势保持 | 待手测确认 |
| W13 | 双指左右滑没反应：只发了 `AXIS_VERTICAL`，横向轴（axis=1）从未发过 | 代码核对 | **FIXED** 横竖轴都发，方向按"内容跟手"取负 | 待手测确认 |
| W14 | 滚动速度比 X11 快约 6 倍：自拟 0.5 单位/px，上游是 `value / 120` 一格 | 上游 `cmdentrypoint.c` `case 4: // BUTTON_SCROLL` → `valuator = value / 120` | **FIXED** 按上游标定 120px ≈ 一格 = 10 单位 | 待手测确认 |

| W15 | 呈现线程裸读 `surface_control`，detach/attach 另一条线程释放它 → use-after-free；`nativeStop` 持锁 join 呈现线程 → 死锁 | 改设置/转屏后应用与 guest 一起没（139） | **FIXED** 呈现循环持锁访问图层；`nativeStop` 只持锁置标志，再在锁外 teardown | 转屏与改设置不再崩 |
| W16 | 从未设置 `setGeometry`，缓冲按自身尺寸摆放，竖屏只出上半屏；`surfaceChanged` 同 Surface 直接被跳过 | 竖屏下半黑、随后退出 | **FIXED** 视口=View 尺寸、源=客人尺寸（等价 X11 viewport 铺满）；同 Surface 尺寸变化也重算目标矩形 | 竖屏铺满 |

## 附录：责任面

- 协议/语义（W1 契约、W2、W10、W11）：`src/protocol/`。
- 环与上屏策略（W3–W6）：宿主侧消费端（本仓库 `host/wd/` 参考实现 + 应用侧 C 重写）。
- 会话与打包（W7–W9）：运行时/应用侧，登记在此以免丢失因果。
- 输入实现（W12–W14）：应用侧手势状态机，语义来自 X11 上游，见 `wd-input-map.md`。
