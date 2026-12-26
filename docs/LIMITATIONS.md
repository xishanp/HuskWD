# LIMITATIONS · HuskWD

> 与 Husk 的 `docs/LIMITATIONS.md` 同构：写清楚**这条链做不到什么**，避免被当成 bug 反复查。

## 1 · 能力边界

- **直接触摸走 Mutter 原生 touch**：单指、多指都经 Anland 的 `MetaVirtualTouchEvent` 进入
  Clutter/Wayland `wl_touch`，点击、拖动、滚动由 Mutter、GTK、Qt 与 XWayland 按原生 touch 语义处理；
  Anland 不再合成 X11 指针，也不把触摸伪装成鼠标按下。
- **结束坐标由发送端与 slot 双重兜底**：新版在 `TouchEnd` 前补最终坐标；旧生产者未提供坐标时，
  Anland 使用该 slot 最后记录的位置。
- 输入只能走协议：应用域没有 `/dev/input`、没有 `/dev/uinput`。
- fence 当前是**同步回退**，没有 async fence。

## 2 · 环境依赖

- 需要 Ubuntu 24.04 glibc 2.39 + 我们打过补丁的 libc（否则 guest 无法 fork）。
- 需要 mutter 46.2 打 `mutter-46.2-huskwd.patch`（`-Dwd=enabled`）。
- Tiling Assistant 会接管拖窗贴边（`W24`），会话里必须禁用。

## 3 · 明确不做

- 不把 X11 的旧结论贴到 WD 上。
- 不用 PRoot / 软件渲染冒充 WD。
- 不把「编译成功」当「真机跑通」。
