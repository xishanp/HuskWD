# 天玑（Mali / PanVK / kbase）WD 路线记录 · 2026-11-29

> 状态记录，按时间推进追加。最终状态以 `LEDGER.md` / `docs/STATUS.md` 为准：
> 天玑已在 0.1.8 全线验收（桌面 / 输入 / XWD / 剪贴板 / 长稳，evidence 378–380）。
> 缺陷仍记在 `wd-defect-ledger.md`，编号从 W27 起追加，不改历史条目。

## 1 分流口径（用户 2026-11-29 定）

发布面：一个 tag、一个发布页、共用一个版本号，两个资产 `HuskWD-<ver>-qcom` / `HuskWD-<ver>-mtk`。
实现面：**两路同一套链，不分叉**。协议、daemon、consumer、上屏、会话脚本改写、输入通道、应用侧全部共用。

天玑照高通的流程走，差异只有三处：

| 差异点 | 高通 | 天玑 |
|---|---|---|
| `etc/husk/gpu-env` 家族 | `adreno-kgsl` | `mali-kbase` |
| 驱动与 ICD | Turnip 源码构建 + KGSL | PanVK 源码构建 + kbase，`husk_panvk_guest.json` |
| `CHIP_PATCHES` | 一条 `adreno825` → `TU_DEBUG=sysmem` | 目前无条目，有实测症状才加 |

库各自编：天玑自己出一份 `libmutter-14.so.0.0.0`，按高通同样的方式交付——APK 资产
`assets/husk/mutter-wd/` 五个 `.so`，`HuskRuntime.mutterWdLibs` 里每个文件 sha256 固定校验。

## 2 高通模板（天玑照抄的操作顺序）

宿主侧：`WdRuntime.start()` → `ensureHeadlessSize(w,h)` → `WdBridge.listen(socket,w,h,60)`
建监听与环 → 会话起来后 `attach(Surface)` + `setGeometry` → 呈现线程 `setBuffer` + `setZOrder(1)`。
监听必须早于会话，否则 mutter 连不上直接 139。

guest 侧：`husk-session.sh` 注入 gpu-env → 会话脚本被 `waylandDirect()` 改写为
`unset DISPLAY`、`HUSK_WD_SOCKET=/run/husk/display.sock`、`gnome-shell --wayland --no-x11`
→ `doro_freeze_desktop` 先禁 Tiling Assistant 并落环境快照。

判据：帧计数 > 0；连拍 6 张非黑；`dumpsys SurfaceFlinger` 里 `composition type=DEVICE`；
输入日志 `rc=0`；会话存活 ≥ 60 s 无 139/133/1。

## 3 天玑构建环境（2026-11-29 实测，FACT）

设备 `UKHMMB8PYTGECMNV`，RMX3357 / MT6893 / Mali-G77 MC9 / Android 13 / kernel 4.19.191+ / 4 KiB 页。
屏幕 `wm size` = 1080x2400，density 480 / override 408。主方向竖屏。

| 项 | 值 |
|---|---|
| meson | 1.3.2 |
| ninja | 1.11.1 |
| pkg-config | 1.8.1 |
| gcc | 13，`-dumpmachine` = `aarch64-linux-gnu` |
| 编译结果 | 634/634 通过 |
| 产物 | `rootfs/tmp/build/src/libmutter-14.so.0.0.0`，3,701,976 B，sha256 `af439c1e2fdc98f39ae91426294b40870811c8cca47b70a2c0ba0ca8ad17a85a` |
| `--wd` 自检 | `mutter --help` 命中两处 |

原状态：rootfs 只有 `gcc`/`ar`/`as`/`ld`/`nm`/`strip`/`python3.12`，没有 meson、ninja、
pkg-config、cmake、pip；`apt-get` 经 loader 跑报 `Unable to determine a suitable packaging system type`。

补法：从 ubuntu-ports 取 172 个包，只取 `usr/include`、`pkgconfig/*.pc`、`*.so` 链接、`*.a`、
gir、脚本与三个工具包（gettext、xcvt、sysprof、libpkgconf）。新增约 3500 个文件，
**全部新增，未覆盖任何原有文件**。本机留档在 `/Users/l/Documents/Codex/2026-08-10/wd-mtk-build/`。

## 4 调用口径（踩过的坑，必须带全）

```sh
R=$PWD/files/linux/distributions/ubuntu-24.04/rootfs
LD=$PWD/files/linux/husk/libld.so
LP=$R/lib/aarch64-linux-gnu:$R/usr/lib/aarch64-linux-gnu:$R/usr/lib:$R/lib
export NR_ROOTFS=$R NR_LD=$LD TMPDIR=/tmp
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
cd $R
$LD --library-path $LP usr/bin/ninja -C tmp/build
```

三条硬约束：

1. 程序路径必须相对 `$R`，所以 `cd $R` 之后再用 `usr/bin/xxx`。cwd 一换就成了
   `error while loading shared libraries`，报错文本指向程序本身，容易误判。
2. **`NR_LD` 必须导出**。只给 `NR_ROOTFS` 时，gcc 通过 posix_spawn 派生的 `cc1` 逃出路径层，
   表现为 `cc1: cannot open '/tmp/ccXXXX.s' for writing: No such file or directory`。
3. `TMPDIR` 要显式设为 `/tmp`，否则继承宿主 `/data/local/tmp`，无写权限。
   重定向 `> /tmp/x` 是宿主 shell 干的，日志要写到 `$R/tmp/`。

## 5 配置口径

```sh
meson setup tmp/build tmp/mutter-46.2 -Dwd=enabled -Dtests=false -Dintrospection=false \
  --prefix=/usr --buildtype=release
```

- `-Dtests=false`：测试要求 `python-dbusmock`，不装。
- `-Dintrospection=false`：`g-ir-scanner` 无法解析只有静态 `.a` 的 `sysprof-capture-4`。
  代价是不重生成 typelib，沿用 rootfs 里官方 `Meta-14` / `Clutter-14` / `Cogl-14` typelib。
  源码同为 mutter 46.2，ABI 应一致——**UNKNOWN，等真机跑通才算数**。

## 6 当时边界（2026-11-29 快照；后续已全部推进，见 §15）

- rootfs 里现用的 `libmutter-14.so.0.0.0` 未替换，仍是 14:52 那份高通构建
- 当时桌面尚未起、未上屏（该状态已于 2026-11-30 推进并验收，见 §15）
- `etc/husk/gpu-model` 不存在，所以 `CHIP_PATCHES` 在天玑不命中，符合预期
- `gpu-env` 已是 `@GPU_FAMILY=mali-kbase`，ICD 指向 `husk_panvk_guest.json`，
  `PANVK_DXVK_COMPAT=0`、`GSK_RENDERER=cairo`、`MESA_GLES_VERSION_OVERRIDE=3.2`

## 7 待办

1. 换上天玑自编的五个库，起 WD 会话，取首帧与 `composition type`
2. 起会话前先跑 EGL + dma-buf 探针 `tools/probe/wd-egl-dmabuf-probe.c`，确认 PanVK 侧可用
3. 决定 `GSK_RENDERER=cairo` 与 `MESA_GLES_VERSION_OVERRIDE=3.2` 是否保留
4. 依据实机症状决定 `CHIP_PATCHES` 是否新增天玑条目
5. 打包与门禁：`29-turnip-kgsl.sh` 之外补一份 Mali/kbase 版本

## 8 天玑 GPU 路线候选（2026-11-30 用户提供的第三方调研，USER_STATED）

> 来源：用户外部 AI 调研，原文含 14 个仓库与对比表。**本文档只做归档与判断，不宣称其中任何实测结论。**
> 所有仓库我方均未 clone、未读源码、未在 RMX3357 上跑过 → 一律 `UNKNOWN`。

### 8.1 归档：三个梯队的仓库

| 梯队 | 仓库 | 它自称解决的事 | 我方状态 |
|---|---|---|---|
| 一 | `ZenFox3/Mali_Termux-WSI` | 直接调原厂 Mali 驱动，自实现 Vulkan(XCB/Wayland/Headless) WSI、EGL(X11/Wayland/GBM)、GLX 1.4、AHardwareBuffer、DMA-BUF/DRI3、**用户态模拟 DRM/KMS（不需要真 `/dev/dri`）**、MediaCodec→VA-API；Android 14 锁 BL 无 root | UNKNOWN，未看源码 |
| 一 | `zenithblue-oss/panvk-kbase-android` | Mesa PanVK 经 `/dev/mali0` 走 kbase；Vulkan 1.4；Zink；DXVK | UNKNOWN（我方现网 PanVK 驱动来源需另行确认，见 8.4-1） |
| 一 | `ASEbrahim/MaliBridge` / `Droid-Deck/DroidDeck` | 原厂 Mali Vulkan 接入 + Buffer Bridge，KDE/KWin 合成上桌面 | UNKNOWN |
| 一 | `ravindu644/Droidspaces-Mali` | libhybris + 原厂 EGL + Mesa Zink + dma-buf + Anland KWin 完整桌面，**需 root** | UNKNOWN，只作参考 |
| 二 | PanPlay、PanProbe、virgl-angle、MaliAcceleration、DroidNative、`lfdevs/anland-termux`、Termux-Desktops 等 | 应用级加速或显示链参考 | UNKNOWN，优先级低 |
| 三 | panvk-g720-kbase-csf、panvk-mali-g52、panvk-g99-jm、malisx2、mesa-funnymdzz | PanVK kbase 的上游来源，**CSF 与 JM 提交机制不同，不可混搬** | UNKNOWN |

### 8.2 判断（JUDGMENT）：路线不换，只把「驱动实现」留成可替换位

用户 2026-11-29 定的「两路同一套链、不分叉」不变。天玑侧可变的部分只有一处：**mutter 拿到的 OpenGL 从哪来**。

三条候选：

1. **PanVK + zink** — 现网 `gpu-env` 已是这个口径（FACT，见 §6）。这是当前唯一有实物的一条，先跑它。
2. **原厂 Mali Vulkan + 自制 WSI/DRM 模拟** — 最激进，价值最高，但它是 bionic/Termux 环境产物，我们是 glibc rootfs（INFERENCE，需读源码确认是否依赖 bionic 专有符号）。
3. **libhybris + 原厂 EGL** — 需 root，与「不 root」前提冲突，只能当失败处理与补丁的参考读物。

顺序：先 1 拿基线，1 失败再评估 2；3 不进候选。

不做的事：现在不 clone 这三个仓库、不改 `gpu-env`、不动 `CHIP_PATCHES`。先把 634/634 那份库起会话。

### 8.3 这份调研里必须实测的 5 条（不能引用、只能自己测）

| # | 待验事实 | 测法 | 为什么是硬门槛 |
|---|---|---|---|
| 1 | `/dev/mali0` 对**本 App UID**可读写 | 会话内以 husk uid `open()` + 一次 ioctl | 现有「可读写」是在 shell/root 下测的，不能代表 app 进程 |
| 2 | PanVK 驱动的真实来源与版本 | 驱动 `.so` 的 sha256 与 build-id，比对 `panvk-kbase-android` 发布物 | 决定出问题该找谁的上游 |
| 3 | PanVK 能否给出 mutter 46 所需的 GL/EGL 能力面 | `tools/probe/wd-egl-dmabuf-probe.c` + `eglinfo`，看 EGL 版本、`EGL_EXT_image_dma_buf_import`、`EGL_KHR_fence_sync` | zink 起不来就整条链不成立 |
| 4 | dma-buf 能否跨进程交给宿主并 `ASurfaceTransaction_setBuffer` 上屏 | 探针出的 fd 走 WD 环，看 `composition type=DEVICE` | 这是零拷贝的唯一判据 |
| 5 | fence 能否双向传递 | 提交 buffer 后的 acquire/release fence 是否真的等到 | 无 fence 就会撕裂或卡帧 |

### 8.4 与现有记录冲突/待澄清的两点

1. 我方 rootfs 里的 `libvulkan_panfrost_husk.so` 16,056,304 B（FACT，见 §6）**来源未知**：
   是 Mesa 官方 PanVK 自编，还是 `panvk-kbase-android` 的产物，账本没写。这决定能不能向该上游报 issue。
2. 第三方调研说 `Mali_Termux-WSI` 不需要真 `/dev/dri`、用户态模拟 KMS。我方的 WD 后端本来也**不需要 DRM 节点**：
   后端只出 dma-buf，上屏走 Android Surface，不经 KMS（FACT，协议与 `meta-anland-*.c` 里没有 DRM 依赖）。
   所以它解决的痛点与我们不同——它要跑 X11/KWin 那套 `<drm>` 路径，我们已经在更上层绕开了。
   **推论：它对我方的最大价值是 WSI 与 AHardwareBuffer 的桥接细节，不是 DRM 模拟。**

### 8.5 归档结论

调研方向有价值，但不改变第 1 步。下一步照旧：换上天玑自编的五个库、跑 EGL/dma-buf 探针、起 WD 会话取首帧。
探针四条任一不过，再回头讨论 `Mali_Termux-WSI` 的原厂 EGL 路径。

## 9 备选计划（2026-11-30 记录，**已作废**，见 §14）

> 作废原因：本节第 1 步依赖 `AHardwareBuffer_createFromHandle`，§11 实测在 MTK 上
> 返回 -22 不通；第 3 步需要 root，超出约束。现行方案见 §14。
> 原文保留，仅作记录，不要再按本节执行。


主线尝试：把上游已验证的「kbase ioctl 多布局重试」搬进 FristOneRR PanVK（Mesa 26.3.0-devel），
让 guest 侧 dma-buf 导入成立，于是高通与天玑共用同一套 HuskWD 0.1.7 资产，不分叉。

若主线失败，按下面这条原计划执行，不再改驱动器：

| # | 步骤 | 判据 |
|---|---|---|
| 1 | 换方向：guest 用 PanVK 分配并导出 dma-buf（探针已 PASS），host 侧用 AHardwareBuffer_createFromHandle 导入后 queueBuffer | 能出首帧即成立；需改协议与控制面 |
| 2 | 若导入仍不通，退回 shm 通道：CPU 拷贝一帧，先让桌面可用 | 可用性优先，性能另算 |
| 3 | 两者都不成立，再考虑 libhybris 接原厂 Mali EGL（需 root，超出无 root 约束，只作最后手段） | 不承诺 |

原计划不变的部分：一旦桌面能起，仍按 §7 收尾（首帧、composition type、输入、CHIP_PATCHES、打包）。

## 10 主线尝试：借上游「kbase 多布局重试」修 dma-buf 导入（2026-11-30）

背景：WD 链在天玑能起到 gnome-shell 舞台映射，死在第一个缓冲导入：
`Failed to import Anland buffer 0 (2400x1080, stride 9600, modifier 0)`。
`KBASE_IOCTL_MEM_IMPORT` 返回 ENOMEM，连 PanVK 自己分配再导出的缓冲也导不回来。

| 项 | 结果 | 依据 |
|---|---|---|
| 源码定位 | ✅ | 设备驱动 `libvulkan_panfrost_husk.so` 为 FristOneRR PanVK 1.2.0 / Mesa 26.3.0-devel；源码 `FristOneRR-Admin/FristOneRR-Panvk-Source`，`src/panfrost/lib/kmod/kbase_kmod.c:1668 kbase_kmod_import_dmabuf` |
| 上游同类修法 | ✅ 已存在 | `zenithblue-oss/panvk-kbase-android` worklog：MTK kbase 的 ioctl 结构体布局与 Arm 不同，`MEM_IMPORT` 失败时用 40 字节 MTK SLC 布局重试；另有多处 32/112 字节布局与 gralloc mapper 差异 |
| 设备内自编 meson | ⚠️ 绕过 | 设备 meson 1.3.2，源码要求 >=1.4.0；已把 meson 1.5.1 源码推到 `tmp/meson15`，可用 |
| 设备内 configure | ❌ 阻塞 | `meson setup` 报 `Feature llvm cannot be disabled: CLC requires LLVM`，panvk 依赖 CLC 编译着色器 |
| 现成件替代 | 待验 | `panvk-kbase-v26.3.1` 提供 `libvulkan_panfrost-glibc-aarch64.so`，可直接替换验证 |

结论：自编 panvk 的成本被 CLC/LLVM 依赖抬高；先拿上游 glibc 现成件验证导入是否已修好，
成立再决定要不要自编。
### 10.1 现成件验证结果（2026-11-30，FACT，未通过）

把 `panvk-kbase-v26.3.1` 的 `libvulkan_panfrost-glibc-aarch64.so`
（33,917,432 B，sha256 `063bcf0cacd6605458f01530e7fc4f4d…`）替换进
`usr/lib/aarch64-linux-gnu/libvulkan_panfrost_husk.so`，旧的 1.2.0 先备份为 `.bak-frist120`。

探针结果：

```text
PASS  dlopen libEGL/libGLESv2/libvulkan
PASS  client advertises EGL_MESA_platform_surfaceless
MESA: error: ZINK: vkCreateInstance failed (VK_ERROR_INCOMPATIBLE_DRIVER)
FAIL  eglInitialize on surfaceless display
WD_EGL_PROBE PASS=2 FAIL=1
```

判读：这份 26.3.1 在本机（MT6893 / Mali-G77 / Android 13 / kernel 4.19）连 Vulkan 实例都建不起来，
比 1.2.0 更差。已回滚到 1.2.0 备份，设备恢复到原来的状态。

到此主线尝试暂停，按 §9 原计划继续只在需要时推进。

## 11 AHB 闸门实测：宿主 app 进程的三条硬边界（2026-11-30）

目的：验证「guest 导出 dma-buf → 宿主 App 包成 AHardwareBuffer 直接上屏」是否成立。
在此之前不动任何现有代码，只用三个独立探针取证。

### 11.1 探针一：跨进程 fd + hidden API 是否可用（FACT，前半通过）

guest 侧 `gate_guest` 用 PanVK 分配 262144 B、写 0xAB、`vkGetMemoryFdKHR` 导出 fd=6，
经抽象 unix socket 用 SCM_RIGHTS 送出。宿主侧 `gate_host` 收 fd。

```text
MESA: warning: kbase: KBASE_IOCTL_MEM_EXEC_INIT failed: Operation not permitted
FristOneRR 1.2.0 (Mesa 26.3.0-devel)
wrote pattern, mapped=0x5fdffbb000 size=262144
exported fd=6
listening, waiting for host
```

```text
got fd=5 meta=256x256 stride=1024 size=262144
fstat size=262144
mmap OK pattern=MISMATCH first=00
dlopen libnativewindow.so -> ok
dlsym createFromHandle -> found
AHB createFromHandle REGISTER -> -22 (Invalid argument)
AHB createFromHandle CLONE    -> 2
```

判读：

| 项 | 结论 |
|---|---|
| 跨进程传 dma-buf fd | 通过。fd 落地、fstat 尺寸正确、mmap 不报错 |
| `AHardwareBuffer_createFromHandle` 符号 | 可用。符号不在 `libandroid.so`，在 `libnativewindow.so`，该库列在 `/system/etc/public.libraries.txt`，app 进程可 dlopen 并 dlsym |
| mmap 内容 | 不一致。宿主看到全 0，guest 写入的 0xAB 未出现 |
| `createFromHandle` REGISTER | 失败 -22 EINVAL |

同一 uid 下才传得通。shell 域连 app 域创建的抽象 socket 直接 `connect: Permission denied`，
所以后续所有跨进程探针都必须 `run-as` 起在同一 uid。

### 11.2 探针二：MTK gralloc handle 的真实布局（FACT，决定性）

用 `AHardwareBuffer_allocate` 自分配 256x256 RGBA8888，再 `getNativeHandle` 打印结构。

```text
AHardwareBuffer_allocate -> 0 (ok)
describe: 256x256 layers=1 format=1 usage=0x33 stride=256
self handle: version=12 numFds=3 numInts=76
   fd[0]=10
   fd[1]=11
   fd[2]=12
   int[0]=842094201
   int[1]=256 ... int[8]=262144 ... int[18]=51647890 ...
```

结论：MTK 的 `native_handle_t` 是 gralloc 私有布局，**3 个 fd + 76 个 int**，
首 int 是 magic。把一个裸 dma-buf 包成 `numFds=1, numInts=0` 的 handle 交给
`createFromHandle` REGISTER，gralloc 必然 EINVAL。这不是我们的调用写法错误，是 MTK 实现约束。

REGISTER/CLONE 两种方法都要过 gralloc 的 magic 校验，都走不通。

### 11.3 探针三：宿主 app 进程能否直接碰 kbase（FACT，硬阻断）

```text
/dev/mali0                   open OK mode=0666
/dev/mali0                   VERSION_CHECK rc=-1 errno=1 (Operation not permitted)
/dev/dri/renderD128          open FAILED errno=2 (No such file or directory)
/dev/dri/card0               open FAILED errno=13 (Permission denied)
/dev/kgsl-3d0                open FAILED errno=2 (No such file or directory)
uid=10265 gid=10265
```

节点是 0666，但 ioctl 被 SELinux 拦下返回 EPERM。app 进程没有 `gpu_device` 的 ioctl 授权。

这条否掉了一整类方案：**宿主进程里用 Mali 的 EGL 直接 import guest 的 dma-buf 不可能**，
因为宿主进程根本发不出 `KBASE_IOCTL_MEM_IMPORT`。

同理 `eglCreateImageKHR` 那条路在宿主侧无解。

### 11.4 三条边界汇总

| 边界 | 事实 | 影响 |
|---|---|---|
| gralloc handle 私有 | `numFds=3, numInts=76` + magic | 裸 fd 包不成 AHB，`createFromHandle` 不可用 |
| 宿主无 kbase ioctl | `/dev/mali0` ioctl EPERM | 宿主侧无法用 Mali EGL/GL import dma-buf |
| 宿主能分配 gralloc | `AHardwareBuffer_allocate` 成功，usage 0x33 | 宿主可以产出合法的 GPU buffer，方向必须反过来 |

### 11.5 由此确定的唯一可行结构

宿主分配 AHB → 取出完整 handle（3 fd + 76 int）→ 原样交给 guest →
guest 侧把这个 handle 包成 MTK gralloc 格式后 import 成 Vulkan 外部内存 → guest 渲染 →
宿主把同一 AHB 直接送 Surface。

这条结构里 guest 要做的事，与 `ZenFox3/Mali_Termux-WSI` 的
`API/EGL/GBM/Scripts/libgbm_ahb.c`、`API/EGL/Include/mali_sphal.h` 是同一件事：
把 Android AHardwareBuffer 伪装成 Linux GBM/DRM 设备。该项目自述的测试机就是 Mali-G77 MC9，
与本机 GPU 同型号。

结论：不再自研 AHB 导入，直接搬 Mali_Termux-WSI 的 AHB→GBM 适配层，
接到我们现有 WD 协议上做反向上屏。

### 11.6 探针源码位置

`/tmp/gate/`：`gate_guest.c`、`gate_host.c`、`gate_ahb_selftest.c`、`gate_mali.c`，
均已编出 aarch64 产物并在本机跑过。宿主侧二进制走 NDK 交叉编，guest 侧走
`aarch64-linux-gnu` + `libld.so` 加载。

## 12 反向上屏打通：§10 的根因是一个 fd 下标（2026-11-30）

§11 排掉三条路之后换成反向结构做闸门，一次跑通。

### 12.1 宿主 AHardwareBuffer 的真实内容（FACT）

`gate_host_ahb 2400 1080`，usage 含 CPU 读写：

```text
allocate 2400x1080 -> 0 ok
describe 2400x1080 stride=2400 format=1 usage=0x333
expect bytes w*h*4 = 10368000
handle version=12 numFds=3 numInts=76
fd[0]=10 -> anon_inode:gralloc_extra  size=0
fd[1]=11 -> /dmabuf:G:pid [11334]    size=10371072
    mmap ok first16=0000000000000000... wrote 0x5C x64, readback=5c
fd[2]=12 -> /dev/ashmem...-...        size=0
int[8]=10368000  int[35]=9600
```

像素 dma-buf 是 `fd[1]`。`fd[0]` 是 gralloc 元数据通道，size 为 0。

### 12.2 guest 导入宿主 buffer：PASS（FACT）

宿主 AHB 的 `fd[1]` 经 SCM_RIGHTS 交给 guest，guest 用 PanVK 导入：

```text
device: Mali-G77 MC9 api 1.3.354
got fd=7 2400x1080 stride=2400 nints=76 usage=0x333
vkCreateBuffer 0
mem req size=2592000 align=64 bits=0x7
vkAllocateMemory(import) -> 0 SUCCESS
vkBindBufferMemory -> 0
GATE_IMPORT: PASS
```

`VK_KHR_external_memory_fd` + `VK_EXT_external_memory_dma_buf` 在 PanVK 1.2.0 上对宿主 gralloc buffer 有效。

### 12.3 双向与 GPU 写入都通（FACT）

CPU 写：

```text
guest: wrote 0xAA x1024 into imported buffer
host : host readback first16=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
```

GPU 写，`vkCmdFillBuffer` 填 0xBBBBBBBB，不经过 CPU map：

```text
guest: vkQueueSubmit 0 / vkQueueWaitIdle 0 / GPU filled 0xBBBBBBBB
host : host readback first16=bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb
```

纯 GPU usage `0x300` 分配时 stride 变 2432，依然导入成功、GPU 填充成功。AFBC 不是失败原因。

### 12.4 §10 的真实根因

`host/wd/present.rs` 第 152 行附近：

```rust
// native_handle_t: { int version; int numFds; int numInts; int data[]; }
let (num_fds, fd) = unsafe { (*native, *native.add(3)) };
```

`native.add(3)` 是 `data[0]`，取到的是 `anon_inode:gralloc_extra`，size 0。
像素在 `data[1]`。guest 拿一个 size 0 的 fd 去 import，`KBASE_IOCTL_MEM_IMPORT`
自然报 ENOMEM。这与 §10 记录的报错逐字吻合，也与早期探针 `mmap pattern=MISMATCH first=00` 吻合。

结论：§10 不是架构不通，是一个下标写错。

### 12.5 由此确定的修法

1. `present.rs` 取像素 fd 改为 `data[1]`，并且不写死下标：按
   `/proc/self/fd/N` 的 readlink 找 `/dmabuf:` 前缀那个，取不到再退回 `data[1]`。
   上游 `Mali_Termux-WSI` 的 `libgbm_ahb.c: gbm_bo_get_fd` 就是这么做的。
2. usage 已含 `CPU_READ_OFTEN | CPU_WRITE_OFTEN`，保证 gralloc 给线性布局，无需改。
3. guest 侧把 §10 那条 `eglCreateImageKHR(dma-buf)` 换成 PanVK
   `vkImportMemoryFdKHR`，已实测可行。
4. 上屏方向不变：guest 渲染进宿主给的 AHB，宿主 `ASurfaceTransaction_setBuffer` 直接提交，
   全程零拷贝。

不需要 shm 兜底，不需要 AHardwareBuffer_createFromHandle，不需要把 bionic gralloc 拉进 guest。

### 12.6 探针源码

`/tmp/gate/gate_host_ahb.c`、`gate_host_send.c`、`gate_import_guest.c`、`gate_mali.c`、
`gate_ahb_selftest.c`、`gate_guest.c`、`gate_host.c`，全部已编 aarch64 并在本机实跑。
`run_import_guest.sh` 是 guest 侧启动脚本。

## 13 修复落点：fd 下标写死为 data[0]（2026-11-30）

### 13.1 高通与天玑的差别就在这里

`AHardwareBuffer_allocate` 与 SurfaceView `dequeueBuffer` 拿到的都是 MTK gralloc 的
`native_handle_t`，本机实测 `numFds=3`：

| 下标 | 内容 | size |
|---|---|---|
| `data[0]` | `anon_inode:gralloc_extra` | 0 |
| `data[1]` | `/dmabuf:` | 10371072 |
| `data[2]` | `/dev/ashmem` | 0 |

高通 gralloc 只给 1 个 fd，`data[0]` 就是像素，所以同一行代码在高通上一直是对的。
天玑上 `data[0]` 是元数据通道，size 0，guest 拿去 import 必然 ENOMEM。

### 13.2 已改：`host/wd/present.rs`（husk-wd）

- 新增 `is_pixel_dmabuf()`：readlink `/proc/self/fd/N` 认 `/dmabuf` 前缀。
- 新增 `pixel_fd()`：按 readlink 挑，取不到退 `data[1]`，再退 `data[0]`。
- 分配处从 `(*native, *native.add(3))` 改为 `pixel_fd(native)`。
- 顺带修 usage 常量：`CPU_READ_OFTEN` 从 `1<<1` 改为 `3`，
  `CPU_WRITE_OFTEN` 从 `1<<5` 改为 `3<<4`。原值是 RARELY，语义不对。

**未编译**。`host/wd/` 在 husk-wd 里没有 Cargo.toml，不参与任何构建，
是参考实现，真机运行由应用侧 `wd_bridge.c` 承担，已验收。

### 13.3 待改：`LinuxHub-2.0/app/src/main/cpp/wd/wd_bridge.c`（未动）

真正生效的宿主实现在这里，用的是 SurfaceView 的 BufferQueue。两处同一个毛病。

第 141 行附近，收集阶段：

```c
int raw_fd = anb->handle->data[0];
```

第 307 行附近，呈现阶段：

```c
int dequeued_fd = (anb->handle && anb->handle->numFds > 0)
                      ? anb->handle->data[0] : -1;
```

两处都要改成「按 readlink 认 /dmabuf，找不到退 data[1]，再退 data[0]」。
写死下标在两平台不能同时成立；按 readlink 认对高通零影响，因为高通只有 1 个 fd 且它就是像素。

### 13.4 验证路径

改完重装 App，启动天玑桌面，判据三条：

1. 宿主日志 `collecting N dma-bufs` 之后 `已交付 N 个 dmabuf 给 producer`，N 等于环大小
2. guest 侧不再出现 `KBASE_IOCTL_MEM_IMPORT failed` 与 `Failed to import Anland buffer`
3. 屏幕上出现 GNOME 桌面首帧

三条都满足才算修好。只有第 1 条不满足就是在收集阶段，只有第 3 条不满足要回去看 guest 侧上屏。

## 14 可移植方案：一套资产通吃各种天玑 SoC（2026-11-30 用户定案）

目标不是「这台机器能跑」，是「一套 HuskWD 资产在不同 MTK SoC 上都不需要改代码」。
本节的取舍都以这条为准。

### 14.1 核心决策

把对 SoC 的依赖压到只剩 **PanVK 一个**，其余全部抽象掉。

PanVK 是开源驱动，它的分支按 GPU 架构走，不按手机型号走。Mali 只有两大类：
JM 与 CSF。只要某个 SoC 的 Mali 能跑 PanVK，我们的方案就能跑，一行不改。

### 14.2 四条路线的可移植性

| 路线 | 硬依赖 | 换 SoC 要改什么 |
|---|---|---|
| `AHardwareBuffer_createFromHandle` | gralloc 的 handle 魔数布局 | 每代都可能变，等于每机型一套 |
| libhybris 接原厂 EGL | 闭源 libGLES_mali 的版本 | 每 SoC 一套，且要 root |
| VirGL / ANGLE 转译 | 几乎无 | 不用改，但帧率差，且桌面合成常仍是软件 |
| **反向上屏** | **PanVK 能不能跑** | **按 GPU 架构分，不按机型分** |

结论：反向上屏不只是性能最优，也是最可移植的。选它不是因为快，是因为依赖最少。

### 14.3 三处必须抽象掉的地方

**一、fd 下标不能写死。** 高通 gralloc 给 1 个 fd，MTK 给 3 个，像素在 `data[1]`。
取法按 `/proc/self/fd/N` 的 readlink 认 `/dmabuf` 前缀，认不到退 `data[1]`，再退 `data[0]`。
这样 1 个、3 个、5 个 fd 的 gralloc 都能正确取到。

**二、handle 元数据整条透传。** MTK 带 76 个 int，别家数量不同。宿主不解释这些 int 的含义，
原样传给 guest，谁需要谁自己读。宿主一旦开始假设布局，就等于绑死机型。

**三、启动做能力探测。** guest 起来先跑最小探针，四项：

1. 能建 Vulkan 实例
2. 能 import 宿主给的 buffer
3. 能 GPU 填充
4. 宿主能读回

四项全过才走零拷贝路径。任何一项不过，带着明确原因降级，不黑屏。

### 14.4 降级路径

PanVK 在个别 SoC 上可能因 kbase ioctl 布局对不上而跑不起来。这不是我们能修的。

兜底退到 shm：CPU 拷贝，两次全屏，慢但能出画面。

这条路径的意义不是性能，是不让用户看到无声黑屏。探针判定失败就明确报
"这台机器的 GPU 路径不通，已降级软件合成"。

### 14.5 真正会卡住的两个地方

**PanVK 的 kbase 布局。** MTK 的 kbase ioctl 结构体有 32、40、112 字节三种布局，
`panvk-kbase-android` 挂在下面的按 GPU 型号分的子仓库就是为了这个。撞上没覆盖的布局，
只能等上游修或自己打补丁。这一层我们控制不了。

**SELinux。** 实测 `/dev/mali0` 节点 0666 但 ioctl 直接 EPERM，各家宽紧不同，
高通松、MTK 紧。没法提前适配，只能探针跑到那步发现后报错降级。

这两者之外，其余差异都在我们这层吃掉。

### 14.6 落地顺序

| # | 内容 | 目的 |
|---|---|---|
| 1 | `wd_bridge.c` 按 readlink 取像素 fd | 让链路出首帧，验证整条路成立 |
| 2 | 三处抽象 + 能力探测 + 降级 | 做到一套资产跨 SoC |
| 3 | fence 异步、环深 4、按 damage 局部更新 | 帧率优化，放在可移植之后 |

第 1 步对高通零影响：高通只有 1 个 fd 且它就是像素，readlink 认不到时退回 `data[0]` 结果相同。

### 14.7 现状

目标内 MT6893 / Mali-G77 MC9 已真机验收；跨 SoC 通吃是设计判断，不在当前目标内。

## 15 首帧上屏（2026-11-30 13:21，FACT）

按 §14.6 第 1 步改完 `wd_bridge.c` 的两处 fd 取法，重编装机，天玑 GNOME 桌面首次完整上屏。

```text
collecting 5 dma-bufs via SurfaceView dequeue/queue
buf[0] raw_fd=164 2400x1080 stride=2400 px=9600 B
...
collected 5 SurfaceView dma-bufs
已交付 5 个 dmabuf 给 producer
首帧已到达 fence=-1，SurfaceView queueBuffer 上屏
```

`KBASE_IOCTL_MEM_IMPORT failed`、`Failed to import Anland buffer`、`no usable fd` 全部消失。

画面：顶栏完整、左侧 dock 完整无遮挡、Ubuntu 皇冠壁纸、桌面图标正常。
间隔 10 秒两次截屏 md5 相同，无闪烁无残影。`input tap` 有响应。

详细日志与截图见 `docs/design/evidence/378-wd-mtk-first-frame-20261130.md`。

§14.7 更新为：目标内单机已验收；跨 SoC 不在当前目标内。

下一步按 §14.6 第 2 步做三处抽象与能力探测，第 3 步做 fence 异步与帧率。
