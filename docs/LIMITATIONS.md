# LIMITATIONS · HuskWD

> 与 Husk 的 `docs/LIMITATIONS.md` 同构：写清楚**这条链做不到什么**，避免被当成 bug 反复查。

## 1 · 能力边界

- **GNOME 46 没有触摸拖窗口**：mutter 46.2 源码里没有任何 `CLUTTER_TOUCH_BEGIN/UPDATE` 处理，
  上游 anland 也不做。要拖窗口走**触摸板模式**（上游同款 `VirtualTouchpad`）。见 `W22`。
- 直接触摸不合成指针：不发鼠标按下、不清 id、不补 Update —— 与上游 `handleTouchEvent` 一行对一行。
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
