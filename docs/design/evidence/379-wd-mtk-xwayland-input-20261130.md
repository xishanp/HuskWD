# evidence 379：天玑 XWD 接入 + 输入真机验证（MT6893 / Mali-G77）

日期：2026-11-30 14:01–14:07
设备：RMX3357 / MT6893 / Mali-G77 MC9 / Android 13 / kernel 4.19.191
包：`com.linuxhub.myth.husk`（debug，`applicationIdSuffix=".husk"`）
会话：横屏 2400x1080，`touchMode=1`（触摸板），`displayResolutionMode=native`

本轮只做取证，没有改代码。所有数字都是本次会话现场取的。

## 1 Xwayland（XWD）在天玑是活的

进程（FACT，`/proc/2449/cmdline`）：

```text
/usr/bin/Xwayland :0 -rootless -noreset -accessx -core
  -auth /tmp/runtime-husk/.mutter-Xwaylandauth.LLUIZ3
  -listenfd 4 -listenfd 5 -displayfd 6 -initfd 7 -byteswappedclients
```

客户端握手（FACT）：

```text
$ DISPLAY=:0 XAUTHORITY=$R/tmp/runtime-husk/.mutter-Xwaylandauth.LLUIZ3 xdpyinfo
name of display:    :0
version number:    11.0
vendor string:    The X.Org Foundation
X.Org version: 23.2.6
```

X11 应用上屏（FACT）：`xterm -geometry 60x16+150+150` 起在桌面，
标题栏 + 黑底终端都在 WD 画面里，见 `379-media/mtk-xwayland-xterm-1407.png`
（相对开窗前 96,407 px 变化，bbox x 3–1290 / y 12–413）。

> 与高通 0.1.7 的差别：高通那次死在 `accept(2)` → `ENOSYS`，修在 Husk 侧
> `runtime/crates/path-shim`（`accept` 落 `accept4`）。天玑这次**不需要**这条以外的改动：
> 同一个 `libld.so`、同一份 mutter，Xwayland 直接 accept 成功。
> 只有不带 `XAUTHORITY` 时才会看到 `Authorization required`——那是正常的鉴权拒绝，不是连不上。

## 2 指针与点击（FACT，像素级）

| 项 | 方法 | 结果 |
|---|---|---|
| 指针可达最右 | 触摸拖 601 → 2150 px | 光标落在 x≈2399，右边缘只剩 2 列可见（被裁） |
| 指针相对位移 | 反向拖 1800 px | 2400 → 601，位移量 1:1 |
| 左 dock 图标 | 光标置 (34,208) 后点击 | 打开文件窗口，252,629 px 变化 |
| 顶部时钟 | 光标置 (1200,14) 后点击 | 弹出日历，452,724 px 变化 |
| 右上状态区 | 光标置 (2350,14) 后点击 | 弹出快捷设置，73,671 px 变化 |
| 桌面图标（左） | (245,510) 点击 | 选中高亮，5,687 px 变化 |
| 桌面图标（右下·回收站） | (2333,880) 单击 | 选中高亮，7,667 px 变化，见 `379-media/mtk-icon-click-trash-selected-1403.png` |
| 同上·双击 | 连点两次 | 打开「回收站」窗口（内容「回收站为空」），393,475 px 变化，见 `379-media/mtk-trash-window-opened-1403.png` |

图标真实边界（截图量）：回收站 `x 2312–2355 / y 857–934`，主目录 `x 2306–2361 / y 983–1056`。
右半边不是死区：上面最后两行就发生在 x≈2333。

## 3 设置页图形路线探测（FACT）

设备侧输入：

```text
ro.hardware.egl     = meow
ro.hardware.vulkan  = mali
ro.soc.manufacturer = Mediatek
ro.soc.model        = MT6893
/dev/mali0          = crw-rw-rw- u:object_r:gpu_device:s0
husk_panvk_guest.json + libvulkan_panfrost_husk.so 均在
```

按 `DeviceGpuProbe.select()` 的顺序（ZINK → PANVK → VIRGL）判定为 **PANVK**，
设置页应显示「Mali · PanVK / Zink → PanVK → kbase / WD 零拷贝直连」。

与运行时实际取值一致（rootfs `etc/husk/gpu-env`）：

```text
@GPU_FAMILY=mali-kbase
VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/husk_panvk_guest.json
```

即：设置页文案 = 实际驱动链，不是按机型写死的。

## 4 本轮没验的

- 天玑 soak ≥ 300 s、帧率长测（0.1.8-mtk 未带上）
- 天玑剪贴板双向实测
- 天玑直接触摸（mode 3）

## 5 渲染路径订正：天玑是 GPU 渲染，不是软件（2026-11-30 14:33 补）

**先前结论作废。** 之前只看到 mutter 日志里一行

```text
libmutter-Message: 13:50:57.240: Created surfaceless renderer without GPU
```

就判成「合成走软件」，这是误读：那句说的是 **没有 KMS/DRM 扫描输出**（mutter 拿不到
render node 做直出，只能 offscreen 渲染再把缓冲交给生产者），**不代表 GL 驱动是软件**。

真机取证（gnome-shell 进程，2026-11-30 14:33）：

```text
/proc/<pid>/environ
  MESA_LOADER_DRIVER_OVERRIDE=zink
  GALLIUM_DRIVER=zink
  VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/husk_panvk_guest.json
  VK_DRIVER_FILES=/usr/share/vulkan/icd.d/husk_panvk_guest.json
  MESA_GLES_VERSION_OVERRIDE=3.2
  GSK_RENDERER=cairo

/proc/<pid>/maps
  libgallium            ← zink 驱动在这里面
  libvulkan.so
  libvulkan_panfrost_husk.so   ← PanVK
```

即链路是 **GL → zink → Vulkan → PanVK → kbase（Mali GPU）**，与 `gpu-env` 的
`@GPU_FAMILY=mali-kbase` 一致。`etc/husk/gpu-env` 里那两行 `!MESA_LOADER_DRIVER_OVERRIDE=zink`
只是 guest 环境文件的「缺省值」，真正的会话环境由 `gpu-env::build()` 生成
（`runtime/crates/gpu-env/src/lib.rs:343-348` 在 mali 分支里 push 了 zink），
进程 environ 里已经是 `=zink`。

踩过的坑（记下来免得再犯）：用 `grep gnome-shell` 扫 `/proc/*/cmdline` 时，
**自己这条 `sh -c` 的 cmdline 也含同样字符串**，会把自己当成 gnome-shell；
必须按 `/proc/<pid>/comm == gnome-shell` 认进程，否则读到的是 shell 自己的 environ/maps。

## 6 长稳

用户 2026-11-30 判定：会话从 13:50 起连续运行并反复交互（拖指针、点图标、开窗、装包重启），
期间无崩溃、无花屏，**判定通过**（USER_STATED，非仪器化采样）。
