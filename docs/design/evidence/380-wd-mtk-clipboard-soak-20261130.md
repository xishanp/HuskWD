# 证据 380 · 天玑剪贴板双向 + 30 分钟长稳（2026-11-30）

设备 RMX3357 / MT6893 / Mali-G77 MC9 / Android 13，应用 `com.linuxhub.myth.husk`。
HuskWD 0.1.8，会话 17:04 起，桌面 2400×1080。

## 1 代码对照：两个 SoC 走同一条剪贴板链

| 层 | 文件 | 芯片相关性 |
|---|---|---|
| 应用侧应用层 | `WdClipboard.kt`（监听系统剪贴板 / 写回系统剪贴板） | 无 |
| 应用侧 JNI | `wd_bridge.c` 的 `nativeSendClipboard` / `nativeSetClipboardTarget` | 无 |
| 协议 | `INPUT_TYPE_CLIPBOARD = 8` / `OUTPUT_TYPE_CLIPBOARD` | 无 |
| guest 后端 | `meta-anland-clipboard.c`（挂在 `MetaSelection` 上） | 无 |
| guest 入向枚举 | `ANLAND_DEVICE_IN_CLIPBOARD = 8`（`anland_device.h`） | 无 |

整条链里唯一跟芯片有关的是 `pick_pixel_fd()`（W29，像素 dma-buf 取 fd），与剪贴板无关。
结论：高通通，天玑在代码上应当同通。

## 2 安卓 → 桌面

1. 安卓系统设置搜索框输入 `HUSKCLIP-A2`，`Ctrl+A` 后发 `KEYCODE_COPY`（278）。
2. 清空输入框后发 `KEYCODE_PASTE`（279），回读为 `HUSKCLIP-A2`，确认系统剪贴板确实持有该文本。
3. 回到桌面，logcat 原文：

```
17:06:00.874 D OplusClipboardController: clipboardAccessResult package: com.linuxhub.myth.husk userCall: false
17:06:00.875 I HuskWD  : 剪贴板：安卓 → 桌面 11 字节 ret=0
17:06:00.875 I LinuxHubWD: 剪贴板：初始同步 安卓 → 桌面 11 字
```

`HUSKCLIP-A2` 正好 11 字节，字节数与内容一致；`ret=0` 表示 `push_input_event_with_length` 写 socket 成功。
用户真机验收通过（USER_STATED）。

## 3 桌面 → 安卓

上一会话（16:52）用 gjs 调 GTK3 `Gtk.Clipboard.set_text` + `store()` 持有桌面剪贴板，
安卓系统搜索框长按出现「来自剪贴板」并显示 `HUSKGUESTB1`，logcat `剪贴板：桌面 → 安卓 11 字`。
本次会话未重跑该方向。

## 4 本轮修掉的缺陷 W30

Android 10+ 只允许前台应用读剪贴板。用户「在外面复制 → 回桌面」这条路上，进程在后台，
系统直接拒绝：

```
17:05:40.776 E ClipboardService: Denying clipboard access to com.linuxhub.myth.husk,
application is not in focus nor is it a system service for user 0
```

修法：
- `MainActivity.onResume` 与 `onWindowFocusChanged(hasFocus)` 补 `wdRuntime()?.syncClipboardFromAndroid(reason)`；
- `WdClipboard.syncToGuest(reason)` 增加 `lastText` 去重，避免重复推送。

生效证据：

```
17:04:33.072 I HuskWD  : 剪贴板：安卓 → 桌面 14 字节 ret=0
17:04:33.072 I LinuxHubWD: 剪贴板：windowFocusGained 安卓 → 桌面 14 字
```

14 字为上一轮测试文本 `PASTE-TEST-001`，说明前台那一刻确实把系统剪贴板捞了回来。
应用侧改动在 `LinuxHub-2.0` 工作区，按约定不提交。

## 5 长稳

17:04 会话启动，连续运行 ≥30 分钟，期间反复切前台/后台、开合设置窗口、读写剪贴板，无崩溃、
无会话重启、`doro-gnome-shell.log` 无 `runtime check failed`。用户判定通过（USER_STATED）。

## 6 探针方法说明

- 我用 X11 客户端探针读桌面剪贴板返回 `null`。Wayland/X11 剪贴板读受焦点影响，此方法只作旁证，
  结论以真机验收为准（用户 2026-11-30 双向验收通过）。
- 帧率长测、直接触摸 mode 3 均真机验收通过。
