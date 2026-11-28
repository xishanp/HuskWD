# 设置项对照（X11 → WD）

设置页键名与 X11（Lorie / Termux:X11）一致，WD 下按下表生效。
"应用侧"= 不经过 WD 协议，直接作用在 Android 窗口/View 上，两种后端行为相同。

| 设置键 | 含义 | WD 下的行为 | 状态 |
|---|---|---|---|
| `displayResolutionMode` | 原生 / 缩放 / 精确 / 自定义 | 决定 `listen` 时的环尺寸（客人桌面分辨率）；**下次进入桌面生效** | ✅ |
| `displayScale` / `displayResolutionExact` / `displayResolutionCustom` | 同上细化 | 同上，参与环尺寸计算 | ✅ |
| `displayFilteringMode` | 最近邻 / 双线性 | 缩放由 SurfaceFlinger 合成器做，宿主无法选滤波 | ⛔ 不适用（已记账） |
| `adjustResolution` / `displayStretch` | 自动调整 / 拉伸显示 | WD 固定「视口铺满」= X11 的 viewport 规则（`setGeometry` 源=客人尺寸、目标=View 尺寸） | ✅ 恒开启 |
| `forceOrientation` | 自动 / 横屏 / 竖屏 | 应用侧 `requestedOrientation`；转屏只更新目标矩形，不重启会话（W16） | ✅ |
| `fullscreen` / `hideCutout` / `keepScreenOn` | 全屏 / 挖孔 / 常亮 | 应用侧窗口标志（与 X11 相同代码路径） | ✅ |
| `Reseed`（键盘压缩）/ `PIP` | 键盘弹出压缩 / 画中画 | 应用侧布局与 PiP，与后端无关 | ✅ |
| `touchMode` | 1 触摸板 / 2 模拟触摸 / 3 直接触摸 | 手势层：1=相对位移+轻点左键，2=绝对跟手+轻点左键，3=原样转发触摸事件 | ✅ |
| `scaleTouchpad` | 触摸板缩放 | 开：按 视图→桌面 比例放大位移；关：1:1 像素 | ✅ |
| `capturedPointerSpeedFactor` | 指针速度 | 乘到触摸板相对位移上（20–400%） | ✅ |
| `tapToMove` | 轻触移动 | 与 X11 同义：长按后不移动=右键，移动=左键拖拽 | ✅ |
| `stylusIsMouse` | 手写笔当鼠标 | 协议侧 `INPUT_TYPE_TABLET_*` 已提供；应用侧未接 | 🟡 |
| `pointerCapture` / `transformCapturedPointer` | 捕获指针 / 变换 | 只在「捕获指针」模式有意义，WD 未启用捕获 | ⛔ 不适用 |
| `preferScancodes` / `hardwareKbdScancodesWorkaround` / `dexMetaKeyCapture` / `pauseKeyInterceptingWithEsc` / `enforceCharBasedInput` | 键盘相关 | 键盘桥未接，这些无消费者 | ⬜ 未接 |
| `clipboardEnable` | 同步剪贴板 | 协议 `INPUT_TYPE_CLIPBOARD` 已提供，应用未接 | 🟡 |
| `swipeUpAction` / `swipeDownAction` | 三指上/下滑 | 三指手势映射未接（协议层无此概念，需应用侧实现） | ⬜ |
| `backButtonAction` | 返回键 | 应用侧 | ✅ |

## 口径

- 「✅ 恒开启」不是"没实现"，而是**与 X11 同一规则**：Lorie 的视口就是把客人画面铺满 View
  （`LorieView.setViewport(0, 0, viewW, viewH, srcW, srcH)`），WD 用 `ASurfaceTransaction_setGeometry`
  表达同一件事。
- 「⛔ 不适用」= 该设置在 WD 链路里没有对应物，不是漏做。
- 「🟡 / ⬜」= 协议或宿主已经就绪，缺的是应用侧接线；不写成已完成。
