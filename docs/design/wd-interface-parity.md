# 协议接口全集（与上游 anland / X11 一一对应）

上游权威：`src/protocol/common/protocol.h`（pin `c1f3916`）。
宿主侧包装：`host/wd/interfaces.rs`（方法名与 C 接口一致）+ `host/wd/ffi.rs`（ABI 镜像）。
X11 对照：Termux:X11 Lorie `lorie/src/main/java/com/termux/x11/input/*`（`InputStub` / `InputEventSender`）。

## 消费端 → 生产者

| 接口 | 协议字段 | X11（Lorie）对应 | 状态 |
|---|---|---|---|
| `set_screen_info` | `width/height/format/refresh`（**毫赫兹**） | `LorieView` 的 screen size / headless size | ✅ 已接（W2） |
| `push_dmabufs` | `buf_info[]` + SCM_RIGHTS fd | Surface BufferQueue | ✅ 已接（W3） |
| `select_dmabuf` | `idx` | 取用一帧 | ✅ 已接 |
| `refresh_done` | 返回 fence | 归还一帧 | ✅ 已接（W4） |
| `INPUT_TYPE_TOUCH` | `action/x/y/pointer_id` | `InputStub.sendTouchEvent` | ✅ 已接 |
| `INPUT_TYPE_TOUCH_FRAME` | — | 触摸批提交 | ✅ 已提供 |
| `INPUT_TYPE_KEY` | `action/keycode`（evdev） | `InputStub.sendKeyEvent` | ✅ 已接（`wd-input-map.md`，真机验收） |
| `INPUT_TYPE_POINTER_MOTION` | `x/y/dx/dy`（绝对+相对） | `sendMouseEvent(..., relative)` | ✅ 已接（W10） |
| `INPUT_TYPE_POINTER_BUTTON` | `button/pressed`（BTN_LEFT 0x110…） | `sendMouseEvent(button, down)` | ✅ 已接 |
| `INPUT_TYPE_POINTER_AXIS` | `axis/value/discrete` | `sendMouseWheelEvent` | ✅ 已接（W11/W14） |
| `INPUT_TYPE_DISPLAY_REFRESH` | `refresh_mhz` | `LorieView.setFrameRate` | 🟡 宿主已提供，运行时未动态上报 |
| `INPUT_TYPE_CLIPBOARD` | `size` + 载荷 | 剪贴板同步 | ✅ 已接（W26，双向真机验收） |
| `INPUT_TYPE_TEXT_INPUT` | `size` + UTF-8 | IME 文本提交 | ✅ 已接（W28，`WdIme`） |
| `INPUT_TYPE_ACTION` | `action/value` | `EVENT_ACTION` | 🟡 宿主已提供，未使用 |
| `INPUT_TYPE_RESOURCE` | `type/fdnum` + fd | 相机等服务 fd 回传 | 🟡 宿主已提供，服务未接 |
| `INPUT_TYPE_TABLET_*` | tool / position / tilt / frame | `sendStylusEvent` | 🟡 宿主已提供，应用未接 |

## 生产者 → 消费端

| 接口 | 语义 | 状态 |
|---|---|---|
| `OUTPUT_TYPE_CLIPBOARD` | 剪贴板载荷回传 | ✅ 已接（W26） |
| `OUTPUT_TYPE_RESOURCES_REQUEST` | 请求服务 fd（相机） | 🟡 未接 |
| `OUTPUT_TYPE_SET_CONSUMER_VAR` | 请求宿主侧瞬时行为（如刷新率） | 🟡 未接 |
| 退避/退出回调 | producer 断开 / 需要回落 | ✅ 已提供（`set_fallback_callback` / `set_exit_fallback_callback`） |

## 约定（真机上撞出来的，不是猜的）

1. 刷新率一律毫赫兹（W2）；宿主包装 `ScreenInfo::refresh_mhz()` 已经做了换算。
2. 指针必须绝对 + 相对（W10）；`Interfaces::pointer_motion` 就要求四个参数。
3. 滚轮连续值 + `discrete`（W11）；10 单位 = 一格。
4. 视口只改目标矩形，不重连会话（W15/W16）。
