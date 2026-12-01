# 证据 384 · 浏览器内视频播放打通（天玑 RMX3357，2026-12-01）

设备 RMX3357 / MT6893 / Mali-G77 MC9 / Android 13，应用 `com.linuxhub.myth.husk`，debug。
浏览器：Firefox 161 zh-CN（Mozilla 官方 linux-aarch64 原版，未改源码）。

## 1 结论

浏览器内视频**已经能播**，H.264 与 VP9 都出画，画面经 WD 上屏正常。
W31 那条「播几秒黑屏/指针残影」的修法在这一轮没有再复现。

**WD 侧本轮零改动**：呈现链用的就是 v0.1.8 里带停摆守卫的那版
`libmutter-14.so.0.0.0`（二进制里 `Anland frame stalled` 字符串在，
`strings … | grep -c "Anland frame stalled"` = 1）。
浏览器这边原来解不出来，是应用侧库路径与媒体进程的事，与 WD 无关，见 §3。

## 2 真机观测（FACT）

`https://www.w3schools.com/html/mov_bbb.mp4` 直接打开：

```
Telemetry MEDIA_CODEC_USED= 'audio/mp4a-latm'
Telemetry MEDIA_CODEC_USED= 'video/avc'
```
无任何 `Decode error`。画面出到播放器控件上，进度 `0:10 / 0:10` 跑完，窗口内画面正常。

VP9（`test-videos.co.uk` 的 webm，720p）：

```
Telemetry MEDIA_CODEC_USED= 'video/vp9'
```

## 3 浏览器解不出视频的两个原因（应用侧，已修）

| 现象 | 原因 |
|---|---|
| `OnDemuxerInitDone: No supported decoder for video track` | `libmozavcodec.so`/`libmozavutil.so` 依赖同目录 `libgkcodecs.so`，三个库按裸名互查；`readelf -d` 确认 `/opt/firefox` 下这些库**没有 RPATH/RUNPATH**，全靠外部给路径。容器里没人给，PDMFactory 于是零解码器 |
| `Couldn't create decoder in Utility Generic process` + `exited on signal 31` | 解码落进 Utility 进程，该进程在本环境起来就被 SIGSYS 打死 |

修法（在应用仓库 LinuxHub，不在本仓库）：三条库链接进 `/usr/lib/aarch64-linux-gnu/`；
prefs 关 RDD/Utility 通道、`media.allow-audio-non-utility=true`、关内核侧 seccomp。
固化与原始输出见 `Linuxhub:docs/design/evidence/388-firefox-media-20261201/`。

## 4 未验证（NOT VERIFIED）

- 未在 B 站等真实站点上验，只验了直链 mp4 与 webm。
- 连续播放时长未做长稳：本轮只跑到片子结束（10 s）。
- 1080p60 与多标签同时播放未验。
