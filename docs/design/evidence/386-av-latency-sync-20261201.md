# 386 · 音视频延迟测量与压缩（A/V 同步）

日期：2026-12-01 · 设备：RMX3357 / MT6893 / Android 13 · 会话：GNOME 46（WD 后端）
前置：evidence 385（音频通道打通）

## 1 结论

音频端到端延迟从 **约 192 ms 压到约 107 ms**，视频侧约 17 ms（一帧）。
声音仍比画面晚 **约 90 ms**，剩下的部分被 Android HAL 卡住，宿主侧改不动。

| 阶段 | 测量值 | 怎么来的 |
|---|---|---|
| guest PipeWire 攒帧 | 43 ms → **21 ms** | `AUDIO_MSG_FORMAT.quantum` 从 AAudio 的 burst（2052 帧）改成 1024 帧 |
| 宿主 AAudio 缓冲 | 149.3 ms → **85.3 ms** | `setBufferSizeInFrames(burst)` + 试 EXCLUSIVE 打开 |
| 音频合计 | ~192 ms → **~107 ms** | 上面两项相加 |
| 视频呈现 | ~17 ms | 一帧 60 fps + 同步 fence |

## 2 怎么量的（不需要外部设备）

宿主侧每次写 AAudio 都用 `AAudioStream_getTimestamp()` 拿硬件的呈现帧号，
`written - pos` 就是「已经写进去但还没放出来」的帧数：

```text
audio: 缓冲深度 85.3 ms（written=2764800 pos=2760704）
```

这个数在整个播放过程中是常量（多个采样点都是 85.3 ms），说明没有累积漂移，
只有一个固定垫片——正是我们要压的那个。

## 3 压延迟的四个来回

| 配置 | 缓冲深度 | guest ERR | 判定 |
|---|---:|---:|---|
| burst×2 容量，quantum=2052 | 149.3 ms | 0 | 起点 |
| burst×1.25，quantum=1024 | 106.7 ms | 0 | 好，但还有余量 |
| burst×1，quantum=512 | 74.7 ms | 每 7 s 一次 | ERR 说明 guest 图跟不上 10.7 ms 节拍 |
| burst×1，quantum=1024 | **85.3 ms** | **0（48 s 连播）** | **采用** |

`quantum` 的三个边界都实测过：128 帧时 ERR 每秒涨 10 次（桌面渲染给不出 2.7 ms
节拍）；512 帧约 7 秒一次小爆音；1024 帧（21.3 ms）刚好比 60 fps 的 16.7 ms 松，
48 秒连播 ERR 恒定 0。

`AAUDIO_SHARING_MODE_EXCLUSIVE` 在这台机器上能开出来（日志 `EXCLUSIVE 流`），
但 burst 仍是 2052 帧——MTK 没有暴露 MMAP 快通道，所以延迟下限还是
「一个 burst + HAL 的 1024 帧 mixer」。

## 4 剩下的 90 ms 是什么

`dumpsys media.audio_flinger`：所有输出线程都是 `type 0 (MIXER)`，没有 FastMixer；
Normal frame count 768~2048。也就是说这台机器根本没有低延迟快速通道，任何
应用走 AAudio 都至少有「1 burst + 1 mixer 周期」的固定垫片。宿主侧再往下压只会
换来爆音，不会更准。

## 5 下一步（不建议用「延迟视频」去凑）

正确做法是**让虚拟设备把真实延迟报给 PipeWire**：producer 侧通过
`SPA_PARAM_Latency` 把「这部分音频还要多久才出声」写进节点。播放器（Firefox /
GStreamer / mpv）本来就是按音频时钟对视频做补偿，只要它知道真实延迟，就会自己
把画面往后压到对齐——不需要我们去 delay 每一帧视频，也不影响桌面输入的响应。

这一条要动协议（`AUDIO_MSG_FORMAT` 里目前没有「实测延迟」字段）和 producer，
单独一轮做。
