# 385 · 桌面音频通道打通（PipeWire → AAudio）

日期：2026-12-01 · 设备：Realme RMX3357 / MT6893 / Mali-G77 MC9 / Android 13
包：`com.linuxhub.myth.husk`（debug，未发布）· 会话：GNOME 46 / mutter 46.2（WD 后端）

## 1 结论

桌面声音与麦克风两条方向都在真机上跑通，且是原生接口，没有转接进程：

```text
guest: 应用 → PipeWire 图（anland-speaker / anland-mic）
                 │  WD audio socket（SEQPACKET，hello fd slot 4）
                 ▼
app:   AAudio 输出流（播放） / AAudio 输入流（麦克风）
```

## 2 根因（两处，缺一不可）

1. **producer 侧音频引擎从没被实例化。** `meta_anland_audio_new()` 在
   `meta-anland-audio.c` 里定义并实现完整，但全仓库没有任何调用点，
   `meson.build` 也没把它编进 mutter。所以 PipeWire 图里根本没有
   `anland-speaker`，`pw-play` 报 `no target node available`。
2. **consumer 侧从没读过音频 fd。** `display_consumer.c` 在 hello 里建了
   audio socketpair 并暴露 `get_audio_fd()`，但 `wd_bridge.c` 只做显示，
   没人读、没人播。

## 3 改法

producer（husk-wd / mutter 46 端口）

- `meta-backend-anland.c`：`on_context_started` 建 `MetaAnlandAudio`；
  `activate_consumer` 调 `meta_anland_audio_set_fd(anland_device_audio_fd(device))`；
  `deactivate_consumer` 调 `set_fd(-1)`（引擎不销毁，虚拟设备常驻）；
  `dispose` 释放。
- `backends/anland/meson.build`：加 `meta-anland-audio.c/.h` 与
  `dependency('libpipewire-0.3')`。

consumer（LinuxHub / `app/src/main/cpp/wd/wd_bridge.c`）

- 新线程 `HuskWDAudio`：`get_audio_fd()` → dup → 开 AAudio 输出流
  （48 kHz / 2 ch / I16），先发一条 `AUDIO_MSG_FORMAT(playback)` 说明设备
  实际参数，之后循环收 `AUDIO_MSG_PCM` 写进流。
- 新线程 `HuskWDMic`：AAudio 输入流（48 kHz / 1 ch / I16），每 10 ms
  打包一条 `AUDIO_MSG_PCM` 写回同一个 socket。
- 静音就停流：`always-process` 的 sink 没声音时也在推静音帧，一直写会让
  系统认为「正在播放」。连续 2 s 全零就 `requestStop`，来声音再 `requestStart`。

## 4 实测

guest 图（`wpctl status`）

```text
Sinks:   * 41. Anland remote speaker      [vol: 1.00]     ← 默认 sink
Sources: * 42. Anland remote microphone   [vol: 1.00]
```

`pw-top`（播放中）

```text
R   41   2052  48000 218.8us  2.2ms  0.01 0.05  0   S16LE 2 48000  + anland-speaker
```

宿主（logcat）

```text
audio: 已接管会话音频，设备 48000 Hz / 2 ch / burst 2052
audio: 麦克风已接入，设备 48000 Hz / 1 ch（不参与图调度）
audio: 静音 2016 ms，暂停 AAudio 流（不占音频焦点）
audio: 有声音了，恢复 AAudio 流
audio: 100 个数据报 / 0.8 MB 已写入 AAudio
```

吞吐核对：100 个数据报 0.8 MB / 约 4.3 s ≈ 190 KB/s = 48000 × 2 ch × 2 B，
与协商格式一致，没有重采样黑洞。

麦克风回环（`pw-record --target anland-mic`，3 s）

```text
frames 129664  peak 413  rms 48
```

非零真实采样，说明安卓麦克风 → AAudio 输入 → socket → `anland-mic` 全程通了。

## 5 已知边界

- `pw-play` 不带 `--target` 时，本轮有一次被 WirePlumber 自动接到
  `anland-mic`（source）而不是 `anland-speaker`。这是默认节点选择问题，
  不是通道问题：`wpctl status` 里默认 sink 仍是 `anland-speaker`，桌面应用
  走默认 sink 不受影响。要复核。
- 麦克风 stream 的 quantum 必须报 0。若把 AAudio 的 burst（几百帧）报上去，
  整张图会被压到 2.7 ms，`anland-speaker` 实测 ERR 以每秒 10 次增长
  （573 → 1152）；改成 0 后 ERR 归零。
- 音视频同步未测（LEDGER §20 第 3 条）。
