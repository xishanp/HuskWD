# KWin 6.6 端口清单（Wayland / WD 呈现链，自研后端）

日期：2026-12-12 · 仓库：husk-wd · 目标：Ubuntu 26.04 / Plasma 6.6 / 天玑 MT6893

## 0 结论

**不采用上游 `SuperTurtleDev/anland` 的 KDE 后端实现。** 它在设计上绑定
`/dev/dri/renderD128` + GBM + kgsl，天玑没有可用 DRM 节点，照搬必黑屏。
我方 KWin 后端基于**自己的协议层**（`src/protocol/libdisplay_producer`）重写，
消费方分配 dmabuf、后端渲染进缓冲、经 Android Surface 上屏，全程不经 KMS。

上游 KWin 源码只用作 API 参考，取的是 **Ubuntu resolute 的 kwin 6.6.4**：

```text
Package: kwin
Version: 4:6.6.4-0ubuntu1
kwin_6.6.4.orig.tar.xz   8894068 B   sha256 3f9439760580a977d018daf4b35b62e5a1700def7b21c8dfbfc789d21378d7ad
```

## 1 为什么上游走不通（FACT，kwin 6.6.4 源码）

KWin 自带的 `--virtual` 后端结构最接近我们要的东西（无窗口系统、直接出 dmabuf），
但它仍然要真 DRM 设备：

| 位置 | 依赖 | 天玑后果 |
|---|---|---|
| `src/backends/virtual/virtual_backend.cpp:24 findRenderDevice()` | `drmGetDevices2` → `DrmDevice::open(/dev/dri/renderD*)` | 无节点 → 返回 `nullptr` |
| `src/backends/virtual/virtual_egl_backend.cpp:initializeEgl()` | `EGL_PLATFORM_GBM_KHR` + `drmDevice()->gbmDevice()` | EGL display 建不起来 |
| `src/backends/virtual/virtual_egl_backend.cpp:doBeginFrame()` | `EglSwapchain::create(drmDevice()->allocator(), …)` | 分配器不存在 |
| 上游 KDE `anland_backend` 全部输出层 | 从 DRM EGL 后端派生 | 同上 |

所以「换一个后端」不是搬上游文件，而是**把 KWin 的输出层换成我方的
`libdisplay_producer` 数据源**。

## 2 我方替代映射

| KWin 接口（6.6.4） | 我方实现 | 数据来源 / 动作 |
|---|---|---|
| `OutputBackend`（`createOpenGLBackend` / `outputs`） | `AnlandOutputBackend` | `connect_to_deamon()` + `get_screen_info()` |
| `EglBackend`（`init` / `cleanup`） | `AnlandEglBackend` | `EGL_PLATFORM_SURFACELESS_MESA`（设备侧已由 `tests/hdr_native_test.c:231` 验证可用） |
| `OutputLayer::doBeginFrame()` | `AnlandEglLayer::doBeginFrame()` | `get_dmabuf_fd_at()` 取消费方缓冲 → `EglDisplay::importDmaBufAsImage()` → `GLFramebuffer` |
| `OutputLayer::doEndFrame()` | `AnlandEglLayer::doEndFrame()` | `glFlush` → 渲染 fence → `set_render_fence()` + `trigger_refresh()` |
| 输入 | `AnlandInput` | `poll_input_event()` → KWin 指针/键盘事件 |
| 剪贴板 / 相机 / 音频 / 色彩 | 复用 `producers/gnome/anland_backend` 已有模块 | 协议层相同，只换宿主侧胶水 |

协议层现成接口（`src/protocol/libdisplay_producer/display_producer.h`）：
`connect_to_deamon`、`get_screen_info`、`get_dmabuf_fd_at`、`get_dmabuf_info_at`、
`set_render_fence`、`trigger_refresh`、`poll_input_event`、`try_exit_fallback`。

## 3 文件计划（新目录，与 `producers/gnome/` 平行）

```text
src/protocol/producers/kde/
  anland_backend/kwin/src/backends/anland/
    anland_backend.{h,cpp}        # OutputBackend：连接/断线重连/输出枚举
    anland_output.{h,cpp}         # BackendOutput：几何/刷新率/transform
    anland_egl_backend.{h,cpp}    # EglBackend：surfaceless EGL、context、层注册
    anland_egl_layer.{h,cpp}      # OutputLayer：dmabuf 导入 + 出帧
    anland_input.{h,cpp}          # poll_input_event → KWin 输入
    CMakeLists.txt
  ubuntu2604_v5/
    kwin.patch                    # 只加挂载点：CMake + 后端选择
    build.sh                      # 容器内 apt-get source kwin → 打补丁 → 出 deb
    startup.sh                    # 会话环境契约
```

`kwin.patch` 一期只动两处（目标 ≤40 行）：

1. `src/CMakeLists.txt` 增加 `add_subdirectory(backends/anland)`；
2. `src/main_wayland.cpp` 读 `ANLAND=1` 时创建 `AnlandOutputBackend`
   （**不加新的 `--anland` 命令行选项**，避免与上游入口混淆）。

## 4 一期范围（只做能出画面的最小链）

- 单输出、固定几何（取 `get_screen_info` 的宽高/格式/刷新率）；
- 每帧导入消费方缓冲，渲染完后 `trigger_refresh`；
- 指针 + 键盘输入单向注入；
- 不做：HDR/色彩管理、多屏、Xwayland、剪贴板/相机/音频（二期按需接）。

## 5 验收门（不许跳级）

1. `kwin_wayland` 以 `ANLAND=1` 启动，日志出现 `AnlandEglBackend` 初始化成功；
2. 真机截图出现 KWin 背景/光标；
3. `plasmashell` 起来，面板 + 任务栏 + 开始菜单可见；
4. 动效实拖（魔灯/窗口晃动）；
5. 才做 App 入口与 flavor。

## 6 风险

- `EglDisplay` 在 surfaceless 平台下的 `EGL_EXT_image_dma_buf_import_modifiers` 支持需实机确认；
- 消费方缓冲的 modifier / 行跨度与 KWin `GraphicsBuffer` 要求必须对齐（`get_dmabuf_info_at` 给四平面信息）；
- 无 systemd user session 时 KWin 的 portal/logind 分支需要单独盯；
- 渲染 fence 走 `set_render_fence` 是 SurfaceFlinger 不等 CPU 的关键，漏掉会退化成 CPU 阻塞。
