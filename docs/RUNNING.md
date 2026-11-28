# 在真机上跑起来

前置：设备已 root 无关（走 `run-as`），rootfs 在应用私有目录；宿主应用已编入 `libhusk_wd.so`。

## 1 宿主侧

```sh
# 监听必须早于会话：mutter 启动第一件事就是 connect display.sock
libhusk_wd.so  →  listen(socket, w, h, refresh_hz)   # 建监听 + 缓冲环
                →  attach(Surface)                    # 会话起来后再挂 Surface
```

`attach` 可重复调用（旋转、Surface 重建）；**不要用 `stop()` 做 detach**，会把 mutter 正连着的 socket 抽走。

## 2 guest 侧

```sh
mutter --wd --wd-socket=/run/husk/display.sock        # 46.2 + 本仓库补丁
gnome-shell --wayland --no-x11
```

- `--no-x11`：mutter 46 在没有 systemd user session 时 X11 policy 是 MANDATORY，会强拉 Xwayland，
  Xwayland 一崩就把 Shell 带走（W7）。Xwayland 是后续要接的，不是永久放弃。
- `/tmp`、`/tmp/.X11-unix` 必须 01777（sticky），否则 exit 133（W8）。
- mutter 私有库只能待在 `usr/lib/aarch64-linux-gnu/mutter-14/`，全局目录里再放一份会撞 soname（W9）。

## 3 判据（别看"能起来"就当通过）

| 判据 | 命令 |
|---|---|
| 首帧 | 帧计数 > 0；连拍 6 张，黑帧约 12 KB / 有效帧 ≳ 1 MB |
| 合成类型 | `dumpsys SurfaceFlinger | grep -A12 husk-wd` → `composition type=DEVICE` |
| 输入落地 | 日志 `输入 type=<n> rc=0`，并在桌面看到指针/点击效果 |
| 会话存活 | ≥ 60 s 无 139 / 133 / 1 |

## 4 固化到初始化

两个文件是"设备上跑的是哪份"的自证物，每次启动幂等重写 / 按 sha256 校验重装：

- `rootfs/etc/husk/runtime-freeze.txt`（环数、传输、输入映射、会话参数）
- `rootfs/etc/husk/input-map.txt`（手势语义与标定）
- `rootfs/usr/lib/aarch64-linux-gnu/mutter-14/libmutter-*.so.0.0.0`（WD 版私有库）

反证：删掉 → 重启应用 → 自动恢复。
