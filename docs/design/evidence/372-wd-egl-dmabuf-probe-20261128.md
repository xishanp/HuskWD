# evidence 372 — WD 呈现链 Go/No-Go：surfaceless EGL + 导入 Vulkan 导出的 dma-buf 并着色成功

设备：OPPO PLE110 / SM8735 / **Adreno 825** / Android 16（SDK 36）/ kernel 6.6.118 / 4 KiB 页 /
`untrusted_app`。时间：2026-11-28（CST）。guest 树：
`files/linux/distributions/ubuntu-24.04/rootfs`，loader `files/linux/husk/libld.so`。

## 1 为什么先跑这个

Wayland(WD) 链的可行性与 compositor 无关，取决于三件事能不能在**没有 DRM 节点**的 app 域成立：

1. surfaceless EGL display 起得来；
2. EGL 能 import 一个 dma-buf（合成器只负责往里画，buffer 由别处分配）；
3. 在 import 进来的 buffer 上渲染，结果真的落在那块内存里。

这三条任一条不成立，端口 mutter 就是白做。所以先写一个 200 行探针，一次问完。

## 2 探针

源码：`tools/probe/wd-egl-dmabuf-probe.c`（无头文件依赖，全部入口走 `dlopen`/`dlsym`）。
交叉编译（macOS 主机，NDK 28.2 clang + glibc sysroot，NDK 头文件只提供类型）：

```sh
clang --target=aarch64-linux-gnu --sysroot=/tmp/nr-toolchain/root \
      -I/tmp/wdinc -O2 -fuse-ld=lld -o wd-egl-dmabuf-probe wd-egl-dmabuf-probe.c
```

跑法（guest 内，环境与桌面同一套）：

```sh
cd $ROOTFS && NR_ROOTFS=$ROOTFS NR_LD=$LD \
  GALLIUM_DRIVER=zink MESA_LOADER_DRIVER_OVERRIDE=zink \
  VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/husk_turnip_guest.json \
  $LD --library-path $ROOTFS/lib/aarch64-linux-gnu:$ROOTFS/usr/lib/aarch64-linux-gnu ./tmp/wd-probe
```

## 3 结果（原始输出，未删改）

```text
wd-egl-dmabuf-probe: surfaceless EGL + dmabuf import
  PASS  dlopen libEGL.so.1 + libGLESv2.so.2 + libvulkan.so.1
  PASS  client advertises EGL_MESA_platform_surfaceless
ATTENTION: default value of option vblank_mode overridden by environment.
  PASS  surfaceless EGL display initialised (1.5)
  info  Mesa Project
  PASS  EGL_EXT_image_dma_buf_import
  PASS  EGL_EXT_image_dma_buf_import_modifiers
  PASS  surfaceless GL context current
  info  GL_VERSION=OpenGL ES 3.2 Mesa 27.0.0-devel (git-b84f02a451)
  info  GL_RENDERER=zink Vulkan 1.4(Adreno (TM) 825 (MESA_TURNIP))
  PASS  baseline render+readback = 3399e6ff
  PASS  vkCreateInstance (Turnip ICD)
  PASS  device: Adreno (TM) 825  vendor=0x5143 device=0x44030000 api=1.4.368
  PASS  vkCreateDevice with VK_KHR_external_memory_fd + VK_EXT_external_memory_dma_buf
  PASS  Vulkan buffer + exportable memory allocated on KGSL
  PASS  vkGetMemoryFdKHR -> dma-buf fd 7
  PASS  eglCreateImageKHR imported the Vulkan dma-buf (linear)
  PASS  FBO complete on the imported dma-buf
  PASS  readback via Vulkan mapping: B=230 G=51 R=102 A=255

WD_EGL_PROBE PASS=15 FAIL=0
```

`readback` 那行是闭环证据：GL 在 import 进来的 dma-buf 上 `glClear(0.4,0.2,0.9,1.0)`，然后用
Vulkan 自己的 `vkMapMemory` 读同一块内存，拿到 `B=230 G=51 R=102 A=255`——正是清屏色的
B,G,R,A 字节序。**写入路径和读取路径确实是同一块显存，中间没有拷贝。**

## 4 判定

| 问题 | 结果 |
|---|---|
| 无 DRM 节点下能否建 EGL display | ✅ surfaceless，EGL 1.5 |
| 是否只支持线性 dma-buf | 否：`EGL_EXT_image_dma_buf_import_modifiers` 在（本次用线性，未试 tiled/UBWC） |
| 渲染走的是不是真 GPU | ✅ `zink Vulkan 1.4(Adreno (TM) 825 (MESA_TURNIP))`，`glxinfo` 同款 renderer |
| 能否 import 外部 dma-buf 并着色 | ✅ FBO complete + 回读字节正确 |
| Turnip 是否带 dma-buf 导出 | ✅ `VK_KHR_external_memory_fd` + `VK_EXT_external_memory_dma_buf` 均可启用，`vkGetMemoryFdKHR` 出 fd |

**结论：WD 呈现链的三条前提在高通 app 域全部成立**，端口 mutter 的 Go/No-Go 通过。

## 5 未覆盖（照实写）

- 只试了 **线性** modifier；Android 侧 `AHardwareBuffer` 通常给 tiled/UBWC，带 modifier 的 import
  还没测（协议里有 `EGL_DMA_BUF_PLANE0_MODIFIER_*`，探针已写好参数位）。
- 没有 fence/sync 语义测试（Anland 用 fence socketpair 传渲染完成，本次只 `glFinish()`）。
- 没有多 buffer 环形（`MAX_BUFS=8`）与并发客户端的测试。
- 探针不是合成器：它证明"能画进 dma-buf"，不证明"窗口内容正确上屏"。
