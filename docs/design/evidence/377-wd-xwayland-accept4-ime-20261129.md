# 377 · WD 会话 Xwayland 接入（accept→accept4）与软键盘文本通道

> 后续状态（2026-11-30）：本文档记录的是当时的现场，其中标注「未验证」的项均已在真机验收通过，
> 最新统一口径见仓库根 `LEDGER.md` 与 `docs/STATUS.md`。

- 日期：2026-11-29
- 设备：OPPO PLE110 `3B6585005LE00000`，应用 `com.linuxhub.myth.husk`，versionCode 201
- 会话版本：HuskWD `0.1.7-qcom`

## 1 现象（FACT）

点进桌面报「GNOME 已退出，退出码 1」，日志顺序：

```
Using public X11 display :0, (using :1 for managed services)
Failed to initialize glamor, falling back to sw
_XSERVTransSocketUNIXAccept: accept() failed      ← 反复出现
libmutter-CRITICAL: Failed to init X11 display: Failed to open X11 display
libmutter-WARNING: X Wayland crashed; exiting
```

排除项：`libmutter-14.so` 内有 133 处 Xwayland 符号，后端能力已编入；Xwayland 二进制在位（23.2.6）；
`rootfs/tmp/.X11-unix/X0`、`X1` socket 均建出，属主 `u0_a511`，权限 `srwx------`。

## 2 根因（FACT，探针实测）

`accept(2)` 在 aarch64 Linux 上存在，但 Android 对本应用的 seccomp 直接返回 `ENOSYS`：

- fd 7 是真 `SOCK_STREAM`
- `fstat` 正常
- `getsockopt` 正常
- `accept` 仍返回 `errno=38`（ENOSYS）

Xwayland 的 xtrans 只调 `accept`，因此第一个客户端就连不上，Shell 随后退出。
`accept4`（nr 242）未被屏蔽。

## 3 修法

Husk 侧 `runtime/crates/path-shim/src/lib.rs`，把 `accept` 落到 `accept4`，与 PRoot 做法一致：

```c
#[no_mangle]
pub unsafe extern "C" fn accept(sockfd: CInt, addr: *mut u8, addrlen: *mut u32) -> CInt {
    ret_or_errno(syscall4(SYS_ACCEPT4, sockfd as usize, addr as usize, addrlen as usize, 0))
}
```

Husk 提交 `2aac7f3`。产物 `libld.so`：1,263,104 B，
sha256 `0c55ff383bc4e3d1891b997ca2a134aca47e25d87598a66f1bf5d773766c744d`。

`libld.so` 是构建产物，不进 Husk 仓库，只落在应用资产
`app/src/main/assets/husk/arm64-v8a/libld.so`。Husk 发行包 `dist/husk-arm64.tar.gz` 仍是 11-28 的旧包，
**未重打 NOT VERIFIED**。

## 4 真机验证（FACT）

- `X Wayland crashed` 计数 0
- `X0`/`X1` socket 建出
- `xterm` 窗口正常出现在 WD 桌面，可输入命令、可拖动、可关闭
- 连续运行 90 s 无崩溃
- 2026-11-29 17:16 复验：重新拉起 `xterm`，窗口仍在桌面正常显示

起程序的命令（guest 内）：

```sh
R=/data/user/0/com.linuxhub.myth.husk/files/linux/distributions/ubuntu-24.04/rootfs
LD=/data/user/0/com.linuxhub.myth.husk/files/linux/husk/libld.so
LP=$R/lib/aarch64-linux-gnu:$R/usr/lib/aarch64-linux-gnu:$R/usr/lib:$R/lib
A=$(ls -t $R/tmp/runtime-husk/.mutter-Xwaylandauth* | head -1)
cd $R && XDG_RUNTIME_DIR=/tmp/runtime-husk DISPLAY=:0 XAUTHORITY=$A \
  $LD --library-path $LP $R/usr/bin/xterm -geometry 80x20+180+140
```

非致命告警，记录备查：`locale not supported by Xlib`、`Failed to open input method`、
`Cannot chmod /dev/pts/1 to 622 ... Permission denied`。三条都不影响窗口显示与输入。

## 5 软键盘文本通道（W28）

应用侧新增 `WdIme.kt`：1×1 透明 `EditText` 挂在画布父容器，`BaseInputConnection.commitText` /
`setComposingText` 增量转 UTF-8 → `WdBridge.textInput` → `nativeTextInput` → `INPUT_TYPE_TEXT_INPUT`；
退格/回车转 evdev 14/28；不抢焦点、不弹键盘。

状态：**验收通过（2026-11-29 真机）**——桌面输入框可正常输入文字。

## 6 未验证项（NOT VERIFIED）

- Husk 发行包 `dist/husk-arm64.tar.gz` 未用新 loader 重打
- 天玑路线本轮未涉及
