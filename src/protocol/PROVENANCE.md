# Anland（第三方源码，vendor 快照）

Husk 的 Wayland(WD) 呈现链直接使用上游 Anland 的 C 实现，不重写。

| 项 | 值 |
|---|---|
| 上游 | https://github.com/SuperTurtleDev/anland |
| 分支 | `legacy` |
| commit | `c1f3916fc10f1c13b862e0672b7d2ed5c7d7b80d` |
| 许可证 | GPL-3.0（见同目录 `LICENSE`） |
| 抓取日期 | 2026-11-28 |
| 上游 README | `README.upstream.md`（协议说明，含通道/fd 顺序/消息表） |

## 为什么取 `legacy` 而不是 `main`

- `main` 起是协议 **V3**：剪贴板改成双向，事件变长，**ABI 与 API 都不兼容 V2**；V2 的生产者只调
  `poll_input_event()`（只读一个定长 `InputEvent`）会把变长事件的剩余字节留在 socket 里，后续
  消息全部错位。
- `legacy` 是 `lfdevs/anland-termux`（无 root 参考实现）在跟的分支，且带 **Ubuntu 26.04 的 mutter
  生产者补丁**，是我们端口到 mutter 46 的直接参照。
- 我们第一阶段只要「显示 + 输入」，不接剪贴板，所以先用 `legacy`；V3 等这条链跑稳后再评估。

## vendor 了什么

```text
common/                      protocol.h（消息号、结构体、MAX_BUFS=20）、socket_utils（send/recv fd）
daemon/daemon.c              rendezvous broker（对 fd 语义不透明，只搬运）
libdisplay_daemon/           daemon 侧库
libdisplay_consumer/         消费者侧库（分配 buffer 的一端用）
libdisplay_producer/         生产者侧库（合成器链接这个）
producers/gnome/anland_backend/   mutter 的 anland 后端源码（C，含 input/clipboard/audio/camera/color）
producers/gnome/Ubuntu2604_v5/    参考构建：mutter.patch、build.sh、startup.sh
LICENSE, README.upstream.md
```

**没有** vendor：`consumers/`（他们的 Android App）、`magisk_module/`、其它生产者
（kde / hyprland / niri / mango / gamescope / denial）、`doc/`。这些只作参考，不进树。

## 重新生成这份快照

```sh
git clone --depth 1 --branch legacy https://github.com/SuperTurtleDev/anland.git /tmp/anland-legacy
cd /tmp/anland-legacy && git rev-parse HEAD   # 必须是 c1f3916fc10f1c13b862e0672b7d2ed5c7d7b80d
# 按上面的清单拷贝，然后重算校验和：
shasum -a 256 <每个文件> > SHA256SUMS
```

升级上游时：换目录名（`vendor/anland/<新sha>-<分支>/`），不要就地覆盖；`tools/ci/audit-anland-bundle.sh`
会核对 `SHA256SUMS` 与协议常量，混版本会在 `make check` 阶段就红掉。

## 已知的 SoC 痕迹

`producers/gnome/anland_backend/mutter/src/backends/anland/` 里有 `MtkRegion` 一类命名（上游在
MediaTek 设备上开发留下的）。端口到 mutter 46 时按 mutter 的类型系统改回，不保留 SoC 分支。
