# STATUS · HuskWD

> 与 Husk 的 `docs/STATUS.md` 同构：只写**当前可复现的事实**，不利数字照写，没验的写 NOT VERIFIED。

## 1 · 真机

- 设备：OPPO PLE110（Adreno 825 / KGSL / Android 16）
- 应用：`com.linuxhub.myth.husk`（LinuxHub-Myth-Husk）
- 桌面：GNOME 46 / mutter 46.2 + HuskWD 后端（`--wd`）

## 2 · 已验证（FACT）

| 项 | 证据 |
|---|---|
| guest 合成器起得来、帧直上屏、整帧重绘 | 会话日志 `HUSK_WD_PAINT fb=2362x1080 scale=1.00 full=1` |
| dock / 顶栏 / 应用窗口内容正确 | 真机截图与手测 |
| 鼠标（绝对+相对+多键+滚轮） | 真机手测 |
| 键盘（scanCode 通道） | 真机手测 |
| 直接触摸 = 上游纯触摸语义 | `W22`：DOWN/UP/MOVE/CANCEL + 每事件 `TOUCH_FRAME` |
| 横屏左边缘脏块消失 | `TU_DEBUG=sysmem`（Husk `H67`，按芯片补丁下发）；天玑上未复现 |
| 天玑（MT6893 / Mali-G77）桌面 + 输入 + XWD | evidence 378 / 379：60.69 fps、点击/双击/右键、`xterm` 上屏 |
| 剪贴板双向（天玑） | evidence 380：安卓 → 桌面 `11 字节 ret=0`、桌面 → 安卓上一会话实测；W30 补前台同步 |

## 3 · NOT VERIFIED

- 帧率长测、fence 压测（高通侧 60.69 fps 短测通过；长测未做）
- soak ≥ 300 s（高通未做；天玑 2026-11-30 连续 ≥30 分钟无崩溃，按用户判定通过，证据 380 §5）
- 天玑端：直接触摸 mode 3（证据 379 §4）；剪贴板双向已验收（证据 380）

## 4 · UNKNOWN

- 其它 SoC / 其它 gralloc 下的 dma-buf 属性
- 16K / 64K 页
