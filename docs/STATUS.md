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
| 横屏左边缘脏块消失 | `TU_DEBUG=sysmem`（Husk `H67`，按芯片补丁下发） |

## 3 · NOT VERIFIED

- 双指/三指上滑 → 显示应用（已实现，未验收，`W23`）
- 帧率/延迟、fence（当前同步回退）、soak ≥300 s
- 天玑端：零

## 4 · UNKNOWN

- 其它 SoC / 其它 gralloc 下的 dma-buf 属性
- 16K / 64K 页
