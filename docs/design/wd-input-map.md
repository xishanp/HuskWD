# WD 输入映射（与 X11 上游同语义）

WD 会话里 guest **没有** `/dev/input`、也没有 `/dev/uinput`（应用域造不出字符设备），
指针只能走 anland 协议自带的虚拟输入设备：

```
Android 触摸 → 应用侧手势状态机 → push_input_event → daemon → producer
            → mutter MetaVirtualInputDevice（pointer / keyboard / touchscreen）
```

## 手势语义（照搬 Termux:X11 Lorie 上游）

上游：`lorie/src/main/java/com/termux/x11/input/TouchInputHandler.java`
（`GestureListener` + `InputStrategyInterface`）。

| 手势 | 结果 | 上游出处 |
|---|---|---|
| 1 指轻点 | 左键单击 | `onTap(1)` → `BUTTON_LEFT` |
| 2 指轻点 | 右键单击 | `onTap(2)` → `BUTTON_RIGHT` |
| 3 指轻点 | 中键单击 | `onTap(3)` → `BUTTON_MIDDLE` |
| 1 指长按不动、抬起 | **右键单击** | `onLongPress(1)` + `ACTION_UP` 的 `mPendingLongPressRightClick` |
| 1 指长按后移动 | 按住左键拖拽 | 同上，移动时 `onPressAndHold(BUTTON_LEFT)` |
| 2 指拖动 | 滚轮（横竖都算） | `onScroll` → `mInputStrategy.onScroll(distanceX, distanceY)` |
| 2 指滚动期间 | 指针**冻结** | `mSuppressCursorMovement = true` |
| 双击 | 第二下回到第一下坐标再点 | `SimulatedTouchInputStrategy.onTap` 的 `mLastTapPoint` |
| 1 指拖动 | 移动指针 | 触摸板 = 相对位移×速度系数；模拟触摸 = 绝对跟手 |

## 单位与标定

- 滚轮一格 = **10** 个 `wl_pointer` 连续单位（clutter continuous scroll）。
- 上游 X11 的换算是 `valuator = value / 120`（`cmdentrypoint.c` `case 4: // BUTTON_SCROLL`），
  即 **120px 手指位移 ≈ 一格**；本项目沿用同一标定。
- `pointer_axis` 必须连续值与 `discrete` 同发，否则 GTK / Xwayland 侧不滚（见 W11）。
- 指针移动必须**绝对位置 + 相对位移**同时给（见 W10）。
- 轴号：0 = 竖直，1 = 水平（mutter `handle_pointer_axis`）。

## 现状

| 项 | 状态 |
|---|---|
| 指针移动 / 左键 / 右键 / 中键（触摸板 + 模拟触摸） | 真机可用（anland 虚拟输入通道） |
| 长按 = 右键 | 真机可用 |
| 双指滚动（竖 / 横） | 已实现，滚动时指针冻结 |
| 指针速度系数 | `capturedPointerSpeedFactor`（20–400，默认 100） |
| 键盘 | **可用**（真机验收）：`KeyEvent.scanCode` → `WdBridge.key`，keycode 表照上游；已随初始化固化 |
| IME / 输入法 | **可用**（真机验收，W28）：`WdIme` + `INPUT_TYPE_TEXT_INPUT`，点输入框即出软键盘并能输入 |
| 真实鼠标（USB/BT） | 指针、多键、滚轮可用（真机验收）；系统光标由 mutter touch-mode 自动隐藏（真机验收） |
| 直接触摸（mode 3） | **直接进入 Mutter 原生 touch 链路**：Anland 将 DOWN/MOVE/UP 转成 `MetaVirtualTouchEvent`（DOWN/MOTION/UP）；`TouchEnd` 前补同坐标 MOTION，UP 缺坐标用 slot 最后位置。单指、多指都由 Mutter 产生 Clutter/Wayland `wl_touch`，pointer-emulation 由 Mutter 决定，Anland 不做 X11/鼠标指针仿真 |
| 拖窗口 | 走 Mutter 原生触摸语义（由 Mutter 的 pointer-emulation 策略处理），不再依赖 Anland 侧 X11 指针仿真 |

手势语义固化在运行时初始化里：guest 侧 `etc/husk/input-map.txt` 由 App 每次启动按
资产版本重写，删掉会自动恢复。
