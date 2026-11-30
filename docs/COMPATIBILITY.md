# 兼容性

| 设备 / 平台 | SoC | GPU 驱动路径 | 状态 |
|---|---|---|---|
| OPPO PLE110（Android 16） | 骁龙 Adreno 825 | zink + Turnip（KGSL，源码构建） | ✅ 端到端跑通（evidence 374） |
| 其它 Adreno（KGSL） | Adreno 6xx/7xx | zink + Turnip | 📌 不在当前目标内（目标内 Adreno 825 已验收） |
| RMX3357 / MT6893 / Mali-G77 | 天玑 | PanVK（kbase），zink 未启用 | ✅ 端到端跑通（evidence 378 / 379） |
| 其它 Mali（PanVK） | 天玑 / Exynos | PanVK（kbase） | 📌 不在当前目标内（目标内 MT6893 / Mali-G77 已验收） |
| x86_64 / 桌面 Linux | — | — | 📌 不在目标内（协议本身与架构无关） |

## 软件版本（实测组合）

- Ubuntu 24.04，GNOME 46，mutter **46.2** + `mutter-46.2-huskwd.patch`
- Mesa：Turnip（源码构建，`-Dfreedreno-kmds=kgsl`）+ zink
- 应用：`com.linuxhub.myth.husk`（`versionCode 201`）
- Android 侧：`ASurfaceTransaction_setBuffer / setZOrder`（API 29+）

## 依赖前提

- 应用域必须能建 unix socket 于 rootfs 内（走应用私有目录，非 `/dev`）。
- gralloc 能给出 linear + CPU 可见的 `AHardwareBuffer`。
- guest 需要 `/tmp`、`/tmp/.X11-unix` 01777。
