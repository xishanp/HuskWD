# 证据 381 · 呈现停摆守卫（W31）+ 1080p60 连播验收（2026-11-30）

设备 RMX3357 / MT6893 / Mali-G77 MC9 / Android 13，应用 `com.linuxhub.myth.husk`。
桌面 2400×1080。改动只在 `src/backends/anland/meta-backend-anland.c`，高通与天玑共用同一份。

## 1 先纠正上一轮的错误结论

上一轮把「播几秒黑屏 + 指针残影」判成帧所有权断言和 EOS 空帧。本轮先验证，两条都站不住：

| 观测 | 数据 | 结论 |
|---|---|---|
| `clutter_frame_has_result` | 0 次 | 断言没触发 |
| `clutter_frame_set_result` | 0 次 | 同上 |
| `gst-launch` 播放 | `Execution ended after 0:00:10.001`，退出码 0 | 播放器不崩 |
| 播放结束前后截图 | 结束帧与壁纸基线同尺寸 | 不是「EOS 提交空帧」 |

真实根因见 `docs/design/wd-defect-ledger.md` W31：传输层一次只允许一帧在飞，
`PRESENTED` 只在消费者重新抬起 buffer-ready 时才报；那条边沿丢了就永久停摆，
帧时钟一直 inhibit，输出停在最后一帧，客户区被清掉时就是黑屏。

## 2 改动

`meta-backend-anland.c`：

- 结构体新增 `frame_pending_since_us`、`stalled_frame_count`、`stall_guard_source_id`；
- `on_stage_view_present()` 交付成功后记录时间戳；
- `complete_pending_frame()` / `deactivate_consumer()` / `COMMIT_DROPPED` 分支清零；
- 新增 `stall_guard_cb()` 250 ms 轮询，在飞帧超过 1500 ms 无 ack → 打告警并
  `invalidate_consumer()`，由既有 200 ms 重连 tick 重建会话。

## 3 编译（设备内原生 aarch64，未用任何交叉工具链）

```
产物  rootfs/tmp/build/src/libmutter-14.so.0.0.0   3702008 字节
readelf -h  →  Class: ELF64   Machine: AArch64
```

构建入口 `files/linux/mkwd.sh`：`libld.so --library-path <rootfs 库路径> rootfs/usr/bin/ninja -C rootfs/tmp/build`。
本轮重建前修好了被还原掉的工具链包装：`rootfs/usr/libexec/gcc/aarch64-linux-gnu/13/{cc1,cc1plus,collect2,lto1}`
改成指向 `.real` 的软链，搜索路径用 `rootfs/tmp/bfind`（各二进制软链）配合
`COMPILER_PATH` / `LIBRARY_PATH` / `C_INCLUDE_PATH`。

## 4 固化：随应用初始化装进 rootfs

新库进入应用资产，由初始化按 sha256 校验后覆盖安装，不再靠手工拷贝：

```
资产    app/src/main/assets/husk/mutter-wd/libmutter-14.so.0.0.0
大小    3702008 字节
sha256  c8b7e6ea265731cea183e9351af19dc23ceedeac563e4f2529d13772944a1453
落点    rootfs/usr/lib/aarch64-linux-gnu/libmutter-14.so.0.0.0
校验    HuskRuntime.kt 的 mutterWdLibs 期望值同步改成上面的 sha256
```

**踩到的坑（重要）**：先手工把新库拷进 rootfs 跑了一轮，随后从应用里点「进入桌面」，
初始化按旧资产的 sha256 又把旧库覆盖回去，那一轮等于白测。因此本文件第 5 节的数字
是在**应用重新装机并跑过初始化之后**取的，取数前先核对了落地文件的 md5：

```
20:47 前  rootfs/.../libmutter-14.so.0.0.0   md5 b02ed8c2c90c3be3d9cdb555eac1bfee  （旧）
20:47 后  rootfs/.../libmutter-14.so.0.0.0   md5 690bb3467b2e48a45f9e8a6e4ea62a1b  （新）
```

旧库另存 `libmutter-14.so.0.0.0.bak-20261130`。

## 5 验收：1080p60 连播 3 遍（新库）

测试片 `bbb.mp4`（1920×1080 60fps，10 秒），
`gst-launch-1.0 playbin ... video-sink="videoconvert ! waylandsink"`。

| 项 | 数据 |
|---|---|
| 第 1 遍 | `Execution ended after 0:00:10.0013`，退出码 0 |
| 第 2 遍 | `Execution ended after 0:00:10.0014`，退出码 0 |
| 第 3 遍 | `Execution ended after 0:00:10.0020`，退出码 0 |
| 停摆告警 `Anland frame stalled` | 0 次 |
| `clutter_frame_has_result` / `set_result` | 0 / 0 次 |
| 会话日志 | 195 行，无新增错误 |

采样截图 24 张，约 1.9 s 一张：前 16 张是播放中的画面（3.45–3.54 MB，约 30 秒，
正好覆盖三遍），播放器窗口关掉之后 8 张全部是壁纸基线（1.4966 MB，逐张一致）。
没有黑屏帧（纯黑 PNG 会远小于 1 MB）。

## 6 未验证（NOT VERIFIED）

- 停摆守卫的**触发路径**没有人为制造过：本轮 3 遍连播中一次都没停摆，
  所以「丢会话重连后继续出帧」只有代码路径，没有真机触发记录。
- 高通机（OPPO PLE110）本轮未连，未在新库上跑过；改动与芯片无关，但按规矩记未验证。
- 浏览器内播放（B 站一类）未验。本轮只把 Chrome 拉起来到 ToS 界面（Wayland + panvk 正常起窗），
  页面没加载完就中止了，视频播放在浏览器这条链上没有数据。
  → **2026-12-01 收口**：浏览器内视频已跑通（Firefox，H.264 与 VP9 均出画，WD 上屏正常，
  本轮 WD 无改动），见 evidence 384。真实站点与长稳仍未验。
