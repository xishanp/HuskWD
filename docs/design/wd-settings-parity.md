# 设置项 1:1 对照（X11 → WD）

权威来源（不改键名、不改默认值、不改取值集合）：

- 键名/默认值：`termux_x11_source/lorie/build/generated/java/com/termux/x11/Prefs.java`
- 可见性/可用性：`LoriePreferences.java`
- 尺寸规则：`LorieView.getDimensionsFromSettings()` + `applyViewport` 的 `drawW/drawH`
- 手势语义：`input/TouchInputHandler.java` + `input/InputStrategyInterface.java`

WD 侧落点：应用 `com.doro.terminal.shell.wd.WdSettings`（键常量）/ `WdGeometry`（尺寸与视口）/
`WdTouchInput`（手势）/ `WdRuntime`（视口套用）。

## 显示输出

| 键 | 上游默认 | 上游语义 | WD 实现 |
|---|---|---|---|
| `displayResolutionMode` | `native` | native=视图尺寸；scaled=视图×100/scale；exact/custom 取设定值 | ✅ `WdGeometry.desktopSize` 逐行照搬 |
| `displayScale` | `100` | 仅 scaled 模式生效 | ✅ 同上 |
| `displayResolutionExact` | `1280x800` | exact 模式尺寸 | ✅ 同上 |
| `displayResolutionCustom` | `1280x800` | custom 模式尺寸，非法回 1280×1024 | ✅ 同上 |
| `displayFilteringMode` | `nearest` | 纹理滤波（最近邻/双线性） | ⛔ WD 由 SurfaceFlinger 合成，宿主无权选滤波 |
| `adjustResolution` | `false` | 视图方向与桌面方向相反时交换宽高 | ✅ `WdGeometry.desktopSize` |
| `displayStretch` | `false` | 假=等比缩放居中留黑边；真=拉伸铺满 | ✅ `WdGeometry.viewportRect` → `setGeometry` |
| `Reseed` | `true` | 键盘弹出时压缩显示 | ✅ 应用侧布局 |
| `PIP` | `false` | 画中画 | ✅ 应用侧 |
| `fullscreen` | `false` | 全屏 | ✅ 应用侧窗口标志 |
| `forceOrientation` | `auto` | 自动/横屏/竖屏 | ✅ 应用侧；转屏会重开会话（见下） |
| `hideCutout` | `false` | 延伸到挖孔区域 | ✅ 应用侧窗口标志 |
| `keepScreenOn` | `true` | 保持常亮 | ✅ 应用侧 |

## 指针输入

| 键 | 上游默认 | 上游语义 | WD 实现 |
|---|---|---|---|
| `touchMode` | `2` | 1 触摸板 / 2 模拟触摸 / 3 直接触摸 | ✅ 三模式都实现 |
| `scaleTouchpad` | `true` | 触摸板位移按 视图→桌面 比例放大 | ✅ |
| `stylusIsMouse` | `false` | 手写笔当鼠标 | 🟡 协议 `INPUT_TYPE_TABLET_*` 就绪，应用未接 |
| `showStylusClickOverride` / `stylusButtonContactModifierMode` / `showMouseHelper` | false | 手写笔细节 | 📌 开关已摘（无手写笔桥，不在目标内） |
| `pointerCapture` | `false` | 捕获指针 | ⛔ WD 未启用指针捕获 |
| `transformCapturedPointer` | `no` | 捕获指针的旋转 | ⛔ 同上 |
| `capturedPointerSpeedFactor` | `100` | 指针速度（20–400%） | ✅ 乘在相对位移上 |
| `tapToMove` | `false` | 轻触移动；长按不动=右键，长按后移动=拖拽 | ✅ 与上游同义 |
| `ignoreGamepadEvents` | `false` | 忽略手柄事件 | 📌 开关已摘（无手柄桥，不在目标内） |

## 键盘 / 剪贴板 / 手势动作

| 键 | 上游默认 | WD 实现 |
|---|---|---|
| `preferScancodes` / `hardwareKbdScancodesWorkaround` / `dexMetaKeyCapture` / `pauseKeyInterceptingWithEsc` / `enforceCharBasedInput` | false/true/false/false/false | 🟡 键盘设备已接（见 `wd-input-map.md`）；这些开关未逐项接线 |
| `clipboardEnable` | `true` | ✅ 已接（W26，双向真机验收） |
| `swipeUpAction` / `swipeDownAction` | `no action` | ✅ 3 指上滑出「显示应用」（W23，真机验收）；2 指上滑同效；下拉动作未接 |

## 记号

- ✅ 已按上游规则实现（规则来自源码，不是"我觉得应该这样"）。
- 🟡 协议/宿主已就绪，缺应用侧接线。
- ⛔ 该设置在 WD 链路里没有对应物（不是漏做）。
- 📌 不适用（开关已摘，运行时无对应物）。

## 一个必须知道的差异（W17）

X11 下改方向/分辨率是 **RandR 热改**，会话不重启；WD 协议里 `screen_info` 只认第一次
（`display_producer.c: receive_screen_info()` 见到 `have_screen_info` 直接返回），
所以方向变化必须**重开桌面会话**才能得到真正的竖屏桌面。这不是偷懒，是协议限制：
- 进入桌面时按当前方向算桌面尺寸（竖屏进入 = 竖屏桌面）；
- 桌面运行中翻转屏幕 → 应用侧停会话再起，然后重新挂 Surface。
