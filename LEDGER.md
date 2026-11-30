# HuskWD 总账（Single Ledger）

> 一份账：呈现链 + 输入通道 + 打包/许可。
> 生成于 2026-11-28，2026-11-29 起随仓库提交。
>
> 铁律：勾必须有证据编号（`docs/design/evidence/` 或门禁行）；没证据写 ⬜；
> 没硬件写 ❓；宿主/外部写 ⛔。编译通过不算运行通过。

## 0 · 一页结论

- 本账 **38 条**（2026-11-28 快照，未重算）：✅ 19 条有证据 · 🟡 9 条部分 · ⬜ 6 条未做 · ⛔ 3 条外部 · ❓ 1 条 UNKNOWN。
  条目状态以 `CHANGELOG.md` 与 `docs/design/wd-defect-ledger.md` 为准，本页 §0 计数是 11-28 的旧数。
- 缺陷 **30 条**（W1–W30）：**VERIFIED/FIXED 27 条**，REJECTED 1 条（W25），OUT-OF-SCOPE 1 条（W22），
  其余为观测条目。全表见 `docs/design/wd-defect-ledger.md`。
- 结论一句话：**WD 链在 Adreno 825 与 Mali-G77 两条链上都真机跑通**。
  高通：桌面起得来、不闪屏、指针/左右中键/长按右键/触摸板可用；键盘、软键盘 IME 文本、剪贴板双向、
  直接触摸、双指三指手势均已真机验收。
  天玑（0.1.8）：桌面起得来、60.69 fps、指针可达右边缘、点击/双击/右键成立、Xwayland 可接 X11 应用、
  剪贴板双向可用、连续运行 ≥30 分钟无崩溃；设置页图形路线探测显示 PANVK 与实际 `gpu-env` 一致；
  渲染是 zink → PanVK → kbase（GPU，进程 environ / maps 取证见证据 379 §5）。
- 仍真的缺口：
  1. **指针加速曲线没做**：线性相对位移 × 速度系数，手感不等同真触摸板。
  2. **门禁只覆盖静态审计**：`make check` 查快照，不查端到端；端到端仍靠人工。
  3. **天玑剩余**：直接触摸 mode 3 未验。剪贴板双向已验收（证据 380），长稳 ≥30 分钟按用户 2026-11-30 判定通过（证据 380 §5）。

---

## 1 · 对账：三份旧账并成一张

| 来源 | 规模 | 处理 |
|---|---|---|
| `CHANGELOG.md` 0.1.0 | 首次建档 + 2 条未完成 | 未完成两条 2026-11-28 已闭环，并入 §3 |
| `docs/design/wd-defect-ledger.md` | 14 条（W1–W14） | 结论并入 §5；索引留在 §5 全表 |
| `docs/design/wd-input-map.md` | 输入语义 + 标定 | 并入 §4 输入通道 |

两条口径：
- 「⬜」= **没有可引用的验收证据**，不等于没写过代码。
- 「✅」必须能指到 evidence 或门禁行；只写「应该没问题」的一律降级。

## 2 · 图例

| 标记 | 含义 | 证据要求 |
|---|---|---|
| ✅ | 有直接实测证据 | 带 evidence 编号或门禁行 |
| 🟡 | 部分完成 | 写清缺哪一项 |
| ⬜ | 未做 / 无证据 | 不得写成"已完成" |
| ⛔ | 外部阻塞 | 只记阻塞 |
| ❓ | UNKNOWN | 无对应真机或从未实跑 |
| 📌 | 约束条款 | 永不勾 |

## 3 · 呈现链（显示）

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 1 | 上游 anland 快照入库（61 文件，pin `c1f3916`） | ✅ | `make check` PASS（61 files, c1f3916f） |
| 2 | mutter 46.2 补丁零 reject，`ninja` 275/275，`--wd` 自检 | ✅ | evidence 373 |
| 3 | 真机 EGL/dma-buf Go/No-Go（导入 + 回读字节一致） | ✅ | evidence 372（PASS 15 / FAIL 0） |
| 4 | guest 装 Anland 版 mutter，`gnome-shell --wayland` 起桌面 | ✅ | evidence 374 §1（`Added virtual monitor Meta-0`，会话活过 60 s） |
| 5 | 首帧上屏、`setZOrder` 后无黑层轮换 | ✅ | evidence 374 §2（连拍 6 张全为有效帧 1.2–2.1 MB） |
| 6 | `dumpsys SurfaceFlinger` 走 DEVICE 合成 | ✅ | evidence 374 §2 |
| 7 | 单缓冲环（`RING_BUFS=1`）稳定 300 s | ⬜ | 只跑到 ~60 s，soak 未跑 |
| 8 | 分辨旋转 / 缩放后重建环 | 🟡 | 旋转只缩放不重建；缩放路径未验 |
| 9 | HDR / 色彩管理 | ⬜ | 本阶段范围外 |
| 10 | fence 异步（不等 GPU 完成） | ⬜ | 当前同步回退 |

## 4 · 输入通道

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 11 | 指针移动（绝对 + 相对同给） | ✅ | evidence 374 §3，W10 |
| 12 | 左键点击 / 拖拽 | ✅ | 同上（能开文件管理器、拖窗口） |
| 13 | 右键（2 指轻点、长按抬起） | ✅ | 映射已实现；长按右键已真机验收（W25） |
| 14 | 中键（3 指轻点） | 🟡 | 仅在代码层，没有手测记录 |
| 15 | 双指滚动（竖直） | 🟡 | 实现 + 标定已完成（W14），真机手感待确认 |
| 16 | 双指滚动（水平） | 🟡 | 新增 axis=1（W13），同上 |
| 17 | 滚动期间指针冻结 | ✅ | 代码层闭合（W12），可复验 |
| 18 | 键盘 / IME | ⬜ | **完全没有桥** |
| 19 | 触摸屏直通（mode 3） | ✅ | `输入 type=3 rc=0`，真机可用 |
| 20 | 指针加速曲线 | ⬜ | 线性，无曲线 |
| 21 | 双指手势 / 三指滑动映射到 GNOME 手势 | ⬜ | 未做 |
| 22 | 输入映射固化进初始化 | ✅ | evidence 374 §4（删文件 → 重启 → 自动恢复） |
| 22b | 设置项 1:1 复刻（键名/默认值/规则） | 🟡 | `docs/design/wd-settings-parity.md`；键盘/手写笔/剪贴板仍缺应用侧接线 |

## 5 · 缺陷索引（W1–W14）

| 编号 | 一句话 | 状态 |
|---|---|---|
| W1 | `display.sock` 必须在会话启动前建好，否则 mutter 连不上直接 139 | FIXED |
| W2 | `set_screen_info` 刷新率单位是毫赫兹 | FIXED |
| W3 | 环宽必须 64 的倍数（对齐到 16px） | FIXED |
| W4 | 帧计数在 attach 前也要自增，否则首帧判定死等 | FIXED |
| W5 | 多缓冲环只有一块被写 → 黑帧轮换闪屏，改单缓冲 | FIXED |
| W6 | SurfaceView 黑层同级抢帧，`setZOrder(…,1)` | FIXED |
| W7 | 无 systemd user session 时 mutter 46 强拉 Xwayland → Shell exit 1 | FIXED（`--no-x11`，Xwayland 待接） |
| W8 | `/tmp`、`/tmp/.X11-unix` 缺 sticky → exit 133 | FIXED |
| W9 | mutter 私有库装两份同 soname → `cannot register existing type 'ClutterActor'` | FIXED |
| W10 | 指针只给相对量 → 每次被拽到 (0,0) | FIXED |
| W11 | `pointer_axis.discrete` 恒 0 → GTK/Xwayland 不滚 | FIXED |
| W12 | 双指滚动时指针乱闪（缺 `mSuppressCursorMovement` + 指针状态跨手势丢失） | FIXED（待手测确认） |
| W13 | 横向轴从来没发 | FIXED（待手测确认） |
| W14 | 滚动比 X11 快约 6 倍 | FIXED（按上游 120px/格） |
| W15 | 呈现线程访问 SurfaceControl 不加锁，detach/attach 时 use-after-free → 改设置/转屏 SIGSEGV | FIXED（持锁访问 + stop 不持锁 join） |
| W16 | 从未调用 `setGeometry`：缓冲按自身尺寸摆放，竖屏只出上半屏；`surfaceChanged` 同 Surface 被跳过 | FIXED（视口按 X11 规则：`displayStretch` 假=等比居中、真=铺满） |
| W17 | WD 协议 `screen_info` 只认第一次，运行中改方向/分辨率不会生效 | FIXED（进入桌面按当前方向算尺寸；运行中翻转则重开会话，记账见 settings-parity） |

明细（现象 / 根因 / 修法 / 证据）：`docs/design/wd-defect-ledger.md`。

## 6 · 打包与许可

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 23 | 本仓库 GPL-3.0，NOTICE 写明与 Apache-2.0 的边界 | ✅ | `LICENSE` / `NOTICE` / `docs/design/wd-license.md` |
| 24 | Husk 运行时不携带本仓库源码，只消费产物 | ✅ | 目录约定 + husk 仓库 `LEDGER` §22 |
| 25 | 发行包分两份许可（Apache-2.0 主体 + GPL-3.0 组件） | ⬜ | 未做，发布门禁卡这一条 |
| 26 | `make dist` 只出 WD 资产并断言内容 | ⬜ | 未做 |
| 27 | 源码包 SHA256 / provenance 随版本走 | 🟡 | `PROVENANCE.md` + `SHA256SUMS` 有；按版本打包未做 |

## 7 · 门禁

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 28 | `make check`（快照审计） | ✅ | PASS（61 files, c1f3916f） |
| 29 | mutter 补丁可重放（干净 46.2 树） | ✅ | evidence 373 |
| 30 | 真机探针 `WD_EGL_PROBE` | ✅ | evidence 372 |
| 31 | 端到端脚本化门禁（起会话 → 抓帧 → 判黑帧 → 判合成类型） | ⬜ | 目前全靠人工 adb |
| 32 | 输入端到端门禁（点击/长按/双指） | ⬜ | 同上 |
| 33 | 长稳 soak（≥300 s） | ⬜ | 未跑 |

## 8 · 外部与未知

| # | 项 | 判定 | 说明 |
|---|---|---|---|
| 34 | 宿主应用（LinuxHub-2.0）侧上屏实现 | ⛔ | 不在本仓库；本仓库只给参考实现 |
| 35 | 应用域 seccomp（无 `/dev/input`、无 `/dev/uinput`） | ⛔ | 由 Android 决定，故输入只能走协议 |
| 36 | jank 的 dma-buf 分配策略（各厂商 gralloc） | ⛔ | 依赖设备，只能按设备验 |
| 37 | 其它 SoC（Mali / 天玑）跑 WD | ❓ | 只在 Adreno 825 验过 |
| 38 | 16K/64K 页 | ❓ | 未验 |

## 9 · 明确不做（📌 永不勾）

- 不在本仓库放 Husk 运行时源码（运行时是 Apache-2.0，本仓库 GPL-3.0）。
- 不用 PRoot / 第二个 Linux / 软件渲染冒充 WD。
- 不把「编译成功」当「真机跑通」。
- 不把 X11 的旧结论贴到 WD 上。

## 10 · 总账 / 下一步（2026-11-29 收口）

**高通端 WD 桌面已完成**（权威记账在 Husk `LEDGER.md` §22.8 + `H67`）：进桌面、dock、顶栏、
应用窗口、鼠标、键盘、直接触摸（点/划/滚动）、设置页均真机跑通；本仓库负责的合成/呈现/输入
三块没有未解缺陷。

已收口（本轮）：

| 项 | 结论 |
|---|---|
| 键盘通道 | 可用（真机验收），已随初始化固化 |
| 鼠标（绝对/相对/多键/滚轮） | 可用（真机验收） |
| 直接触摸 | 按上游 `handleTouchEvent` 纯触摸语义对齐（W22） |
| 横屏左边缘脏块 | 驱动侧 GMEM → Husk `H67`，`sysmem` 消除 |
| Tiling Assistant 贴边干扰（拖窗回原位/缩最小/往左顶） | 已禁用（W24） |
| 剪贴板（桌面 ↔ 安卓双向） | 已实现，库在设备内重编 468/468；**双向粘贴未实测**（W26） |
| 持久化（会话重启后状态保持） | **用户 2026-11-29 判定不需要，关闭** |

还剩（本仓库相关部分）：

1. **初始化自检**：Tiling Assistant 禁用状态、dock/扩展项、mutter-wd 库 sha、芯片补丁、input-map
   一次性校验并落 `runtime-freeze.txt`（当前只写了清单，没有真正断言）。
2. 双指/三指上滑 → 显示应用（`W23`）：已实现，**未验收**。
3. 帧率/延迟、fence、soak（≥300 s）、两条 GPU 链互不影响：未测。
4. 拖动窗口：GNOME 46 无触摸拖窗（`W22`），要拖走触摸板模式。
5. 键盘唤出（点输入框弹 IME）：需 guest 侧 text-input 桥 + App IME，未做。
6. 剪贴板双向粘贴实测（`W26`）：代码与库已就位，未验收。
6. 竖屏会话与竖屏 2×、A825 GMEM 根治（重编 Turnip）、发布双许可门禁：见 Husk §22.8。
