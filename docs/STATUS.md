# STATUS · HuskWD

> 与 Husk 的 `docs/STATUS.md` 同构：只写**当前可复现的事实**，不利数字照写。

## 1 · 真机

- 高通：OPPO PLE110（Adreno 825 / KGSL / Android 16）
- 天玑：RMX3357（MT6893 / Mali-G77 MC9 / Android 13）
- 应用：`com.linuxhub.myth.husk`（LinuxHub-Myth-Husk）
- 桌面：GNOME 46 / mutter 46.2 + HuskWD 后端（`--wd`）

## 2 · 已验证（FACT）

| 项 | 证据 |
|---|---|
| guest 合成器起得来、帧直上屏、整帧重绘 | 会话日志 `HUSK_WD_PAINT fb=2362x1080 scale=1.00 full=1` |
| dock / 顶栏 / 应用窗口内容正确 | 真机截图与手测 |
| 鼠标（绝对+相对+多键+滚轮） | 真机验收 |
| 触摸板手势（双指滚动、三指中键、长按右键） | 真机验收（W14 / W25） |
| 键盘（scanCode 通道 + 软键盘 IME 文本） | 真机验收（W28） |
| 直接触摸 = Mutter 原生 touch + mode 3 | Anland 直发 native Clutter touch（1.0.0 取消 X11 指针仿真）；沿用真机基线（W22 / `输入 type=3 rc=0`） |
| 双指 / 三指上滑 → 显示应用 | 真机验收（W23） |
| 横屏左边缘脏块消失 | `TU_DEBUG=sysmem`（Husk `H67`，按芯片补丁下发）；天玑上未复现 |
| 天玑（MT6893 / Mali-G77）桌面 + 输入 + XWD | evidence 378 / 379：60.69 fps、点击/双击/右键、`xterm` 上屏 |
| 剪贴板双向 | evidence 380：安卓 → 桌面 `11 字节 ret=0`、桌面 → 安卓系统侧可见；W30 补前台同步 |
| 长稳 | 天玑连续 ≥30 分钟无崩溃、无会话重启（evidence 380 §5） |
| 帧率 | `dumpsys SurfaceFlinger --latency` 两次采样均 60.69 fps |

## 3 · 后续增强（不影响当前可用性）

- 指针加速曲线：当前线性相对位移 × 速度系数，手感已验收；曲线属增强。
- 端到端门禁脚本化：`make check` 覆盖静态审计，端到端目前人工 adb。

## 4 · 不在目标内

- 其它 SoC / 其它 gralloc 下的 dma-buf 属性
- 16K / 64K 页
