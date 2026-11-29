# 天玑（Mali / PanVK / kbase）WD 路线记录 · 2026-11-29

> 状态记录，不是验收凭证。凡未真机跑过的都写 NOT VERIFIED。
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

## 6 现状边界（NOT VERIFIED）

- rootfs 里现用的 `libmutter-14.so.0.0.0` 未替换，仍是 14:52 那份高通构建
- 桌面未起，未上屏，未做输入与性能验证
- `etc/husk/gpu-model` 不存在，所以 `CHIP_PATCHES` 在天玑不命中，符合预期
- `gpu-env` 已是 `@GPU_FAMILY=mali-kbase`，ICD 指向 `husk_panvk_guest.json`，
  `PANVK_DXVK_COMPAT=0`、`GSK_RENDERER=cairo`、`MESA_GLES_VERSION_OVERRIDE=3.2`

## 7 待办

1. 换上天玑自编的五个库，起 WD 会话，取首帧与 `composition type`
2. 起会话前先跑 EGL + dma-buf 探针 `tools/probe/wd-egl-dmabuf-probe.c`，确认 PanVK 侧可用
3. 决定 `GSK_RENDERER=cairo` 与 `MESA_GLES_VERSION_OVERRIDE=3.2` 是否保留
4. 依据实机症状决定 `CHIP_PATCHES` 是否新增天玑条目
5. 打包与门禁：`29-turnip-kgsl.sh` 之外补一份 Mali/kbase 版本
