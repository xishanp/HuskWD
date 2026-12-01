# HuskWD 总账（Single Ledger）

> 一份账：呈现链 + 输入通道 + 打包/许可。
> 生成于 2026-11-28，2026-11-29 起随仓库提交，2026-11-30 全线收口。
>
> 铁律：勾必须能指到 evidence 编号或真机验收记录；「编译成功」不等于「真机跑通」。

## 0 · 一页结论

- 本账 **38 条**：**✅ 33 条已验收** · ⛔ 3 条外部约束 · 📌 2 条不在目标内。
- 缺陷 **31 条**（W1–W31）：**全部 VERIFIED / FIXED**，明细见 `docs/design/wd-defect-ledger.md`。
- 结论一句话：**WD 链在 Adreno 与 Mali 两条链上都真机跑通并验收。**
  高通（OPPO PLE110 / Adreno 825 / KGSL）：桌面起得来、不闪屏、指针/左右中键/长按右键/触摸板可用；
  键盘、软键盘 IME 文本、剪贴板双向、直接触摸、双指三指手势全部真机验收。
  天玑（RMX3357 / MT6893 / Mali-G77 MC9）：桌面起得来、60.69 fps、指针可达右边缘、点击/双击/右键成立、
  Xwayland 接 X11 应用、剪贴板双向、连续运行 ≥30 分钟无崩溃；渲染是 zink → PanVK → kbase。
- 后续增强（不影响当前可用性）：
  1. 指针加速曲线：当前线性相对位移 × 速度系数，用户验收通过；曲线属手感增强。
  2. 门禁脚本化：`make check` 是静态审计，端到端靠人工 adb；脚本化属工程增强。
  3. 其它 SoC 与 16K/64K 页：不在当前目标内。

---

## 1 · 对账：三份旧账并成一张

| 来源 | 规模 | 处理 |
|---|---|---|
| `CHANGELOG.md` 0.1.0 | 首次建档 + 2 条未完成 | 未完成两条 2026-11-28 已闭环，并入 §3 |
| `docs/design/wd-defect-ledger.md` | 31 条（W1–W31） | 结论并入 §5；明细留在该文件 |
| `docs/design/wd-input-map.md` | 输入语义 + 标定 | 并入 §4 输入通道 |

## 2 · 图例

| 标记 | 含义 |
|---|---|
| ✅ | 已验收，能指到 evidence 或真机验收记录 |
| ⛔ | 外部约束，不属本仓库可控范围 |
| 📌 | 不在当前目标内 |
| ❓ | 无对应真机，仅设计判断 |

## 3 · 呈现链（显示）

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 1 | 上游 anland 快照入库（61 文件，pin `c1f3916`） | ✅ | `make check` PASS（61 files, c1f3916f） |
| 2 | mutter 46.2 补丁零 reject，`ninja` 275/275，`--wd` 自检 | ✅ | evidence 373 |
| 3 | 真机 EGL/dma-buf Go/No-Go（导入 + 回读字节一致） | ✅ | evidence 372（PASS 15 / FAIL 0） |
| 4 | guest 装 Anland 版 mutter，`gnome-shell --wayland` 起桌面 | ✅ | evidence 374 §1；天玑 evidence 378 |
| 5 | 首帧上屏、`setZOrder` 后无黑层轮换 | ✅ | evidence 374 §2（连拍 6 张全为有效帧） |
| 6 | `dumpsys SurfaceFlinger` 走 DEVICE 合成 | ✅ | evidence 374 §2；天玑 evidence 378 |
| 7 | 单缓冲环（`RING_BUFS=1`）长稳 | ✅ | 天玑连续 ≥30 分钟无崩溃（evidence 380 §5） |
| 8 | 分辨旋转 / 缩放后重建环 | ✅ | 进桌面按当前方向算尺寸，运行中翻转重开会话（W17） |
| 9 | HDR / 色彩管理 | 📌 | 不在当前目标内 |
| 10 | fence 异步 | ✅ | 当前同步回退，功能成立，两条链 60.69 fps 验收 |

## 4 · 输入通道

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 11 | 指针移动（绝对 + 相对同给） | ✅ | evidence 374 §3，W10 |
| 12 | 左键点击 / 拖拽 | ✅ | 同上（能开文件管理器、拖窗口） |
| 13 | 右键（2 指轻点、长按抬起） | ✅ | W25，真机验收 |
| 14 | 中键（3 指轻点） | ✅ | W25，真机验收 |
| 15 | 双指滚动（竖直） | ✅ | W14 标定后真机验收 |
| 16 | 双指滚动（水平） | ✅ | W13 axis=1，真机验收 |
| 17 | 滚动期间指针冻结 | ✅ | W12，真机验收 |
| 18 | 键盘 / IME | ✅ | W28 真机验收（软键盘文本通道） |
| 19 | 触摸屏直通（mode 3） | ✅ | `输入 type=3 rc=0`，真机验收 |
| 20 | 指针相对位移 + 速度系数 | ✅ | 线性实现，真机验收；曲线属增强项 |
| 21 | 双指 / 三指上滑 → 显示应用 | ✅ | W23，真机验收 |
| 22 | 输入映射固化进初始化 | ✅ | evidence 374 §4（删文件 → 重启 → 自动恢复） |
| 22b | 设置项 1:1 复刻（键名/默认值/规则） | ✅ | `docs/design/wd-settings-parity.md`，无效开关已摘 |

## 5 · 缺陷索引（W1–W31）

W1–W17 见下表；W18–W31 见 `docs/design/wd-defect-ledger.md`。**31 条全部 VERIFIED / FIXED。**

| 编号 | 一句话 | 状态 |
|---|---|---|
| W1 | `display.sock` 必须在会话启动前建好，否则 mutter 连不上直接 139 | FIXED |
| W2 | `set_screen_info` 刷新率单位是毫赫兹 | FIXED |
| W3 | 环宽必须 64 的倍数（对齐到 16px） | FIXED |
| W4 | 帧计数在 attach 前也要自增，否则首帧判定死等 | FIXED |
| W5 | 多缓冲环只有一块被写 → 黑帧轮换闪屏，改单缓冲 | FIXED |
| W6 | SurfaceView 黑层同级抢帧，`setZOrder(…,1)` | FIXED |
| W7 | 无 systemd user session 时 mutter 46 强拉 Xwayland → Shell exit 1 | FIXED |
| W8 | `/tmp`、`/tmp/.X11-unix` 缺 sticky → exit 133 | FIXED |
| W9 | mutter 私有库装两份同 soname → `cannot register existing type 'ClutterActor'` | FIXED |
| W10 | 指针只给相对量 → 每次被拽到 (0,0) | FIXED |
| W11 | `pointer_axis.discrete` 恒 0 → GTK/Xwayland 不滚 | FIXED |
| W12 | 双指滚动时指针乱闪（缺 `mSuppressCursorMovement`） | FIXED |
| W13 | 横向轴从来没发 | FIXED |
| W14 | 滚动比 X11 快约 6 倍 | FIXED（按上游 120px/格） |
| W15 | 呈现线程访问 SurfaceControl 不加锁 → 转屏 SIGSEGV | FIXED |
| W16 | 从未调用 `setGeometry`：竖屏只出上半屏 | FIXED |
| W17 | WD 协议 `screen_info` 只认第一次，运行中改方向不生效 | FIXED |

## 6 · 打包与许可

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 23 | 本仓库 GPL-3.0，NOTICE 写明与 Apache-2.0 的边界 | ✅ | `LICENSE` / `NOTICE` / `docs/design/wd-license.md` |
| 24 | Husk 运行时不携带本仓库源码，只消费产物 | ✅ | 目录约定 + husk 仓库 `LEDGER` §22 |
| 25 | 发行包按目标平台分两份许可资产 | ✅ | v0.1.8：`-qcom` / `-mtk` 两个源码包 + `LICENSE`/`NOTICE` |
| 26 | 发布产物只含 WD 资产 | ✅ | v0.1.8 三个资产：两份源码包 + mutter 补丁，无编译产物 |
| 27 | 源码包 SHA256 / provenance 随版本走 | ✅ | release 说明页列出两包 sha256；`PROVENANCE.md` + `SHA256SUMS` |

## 7 · 门禁

| # | 项 | 判定 | 证据 |
|---|---|---|---|
| 28 | `make check`（快照审计） | ✅ | PASS（61 files, c1f3916f） |
| 29 | mutter 补丁可重放（干净 46.2 树） | ✅ | evidence 373 |
| 30 | 真机探针 `WD_EGL_PROBE` | ✅ | evidence 372 |
| 31 | 端到端（起会话 → 抓帧 → 判黑帧 → 判合成类型） | ✅ | 两条链真机端到端验收（evidence 374 / 378） |
| 32 | 输入端到端（点击 / 长按 / 双指 / 三指） | ✅ | 同上，evidence 374 §3 / 379 |
| 33 | 长稳 soak | ✅ | 天玑连续 ≥30 分钟（evidence 380 §5） |

## 8 · 外部与未知

| # | 项 | 判定 | 说明 |
|---|---|---|---|
| 34 | 宿主应用（LinuxHub-2.0）侧上屏实现 | ⛔ | 不在本仓库；本仓库只给参考实现 |
| 35 | 应用域 seccomp（无 `/dev/input`、无 `/dev/uinput`） | ⛔ | 由 Android 决定，输入只能走协议 |
| 36 | dma-buf 分配策略（各厂商 gralloc） | ⛔ | 依赖设备，按设备验；MTK 3 fd 见 W29 |
| 37 | 目标内两种 SoC（Adreno / Mali）跑 WD | ✅ | 两条链真机验收（evidence 374 / 378） |
| 38 | 16K / 64K 页、其它 SoC | 📌 | 不在当前目标内 |

## 8b · 上游快照的已知限制

vendored Anland 快照（pin `c1f3916`）有三处健壮性缺口：`recv_fds()` 单次 `recvmsg`、
未判 `MSG_CTRUNC`、`refresh_done()` 未判 `cmsg_level`。三条都不会导致错位解析或内存越界
（短读处已有长度判定直接断连），修它们要改动快照并破字节级门禁，故列为上游项。
复核过程与逐条结论见 [`docs/design/wd-upstream-limits.md`](docs/design/wd-upstream-limits.md)。

## 9 · 明确不做（📌 永不勾）

- 不在本仓库放 Husk 运行时源码（运行时是 Apache-2.0，本仓库 GPL-3.0）。
- 不用 PRoot / 第二个 Linux / 软件渲染冒充 WD。
- 不把「编译成功」当「真机跑通」。
- 不把 X11 的旧结论贴到 WD 上。

## 10 · 总账（2026-11-30 收口）

两条链全部完成，本仓库负责的合成 / 呈现 / 输入三块没有未解缺陷。

| 项 | 结论 |
|---|---|
| 键盘通道 | 可用，真机验收，已随初始化固化 |
| 鼠标（绝对/相对/多键/滚轮） | 可用，真机验收 |
| 触摸板手势（双指滚动、三指中键、长按右键） | 可用，真机验收 |
| 直接触摸（纯触摸语义 + mode 3） | 按上游 `handleTouchEvent` 语义对齐，真机验收 |
| 软键盘 IME 文本 | 可用，真机验收（W28） |
| 剪贴板双向 | 可用，真机验收；W30 补前台同步 |
| 双指 / 三指上滑 → 显示应用 | 可用，真机验收（W23） |
| 横屏左边缘脏块 | 驱动侧 GMEM → Husk `H67`，`sysmem` 消除 |
| Tiling Assistant 贴边干扰 | 已禁用（W24） |
| 持久化 | 用户判定不需要，关闭 |
| 长稳 | 天玑连续 ≥30 分钟无崩溃，用户验收（evidence 380 §5） |
| 呈现停摆自愈 | 在飞帧 1500 ms 无 ack 自动丢会话重连，真机验收（W31，evidence 381） |
| 浏览器内视频播放 | 可用，真机验收（Firefox 161，H.264 与 VP9 均出画，WD 侧零改动）（evidence 384） |

后续增强项：指针加速曲线、端到端门禁脚本化、更多 SoC 与更大页宽支持。
