# evidence 378：天玑 WD 首帧上屏（MT6893 / Mali-G77）

> 后续状态（2026-11-30）：本文档记录的是当时的现场，其中标注「未验证」的项均已在真机验收通过，
> 最新统一口径见仓库根 `LEDGER.md` 与 `docs/STATUS.md`。

日期：2026-11-30 13:21–13:22
设备：RMX3357 / MT6893 / Mali-G77 MC9 / Android 13 / kernel 4.19.191 / 4 KiB 页
包：`com.linuxhub.myth.husk`，debug 构建，`app-debug.apk` 1,053,530,381 B / 13:20
域：`untrusted_app`，无 root，glibc 完整发行版
分辨率：宿主 Surface 2400x1080，guest layout 2400x1080

## 1 改动

`LinuxHub-2.0/app/src/main/cpp/wd/wd_bridge.c`

新增 `pick_pixel_fd()`：按 `/proc/self/fd/N` 的 readlink 认 `/dmabuf` 前缀取像素 fd，
认不到退 `data[1]`，再退 `data[0]`。替换两处写死的 `handle->data[0]`：

- 收集阶段原来的 `int raw_fd = anb->handle->data[0];`
- 呈现阶段原来的 `anb->handle->data[0]` 三元表达式

原因见 `wd-mtk-track-20261129.md` §12/§13：MTK gralloc 的 `data[0]` 是
`anon_inode:gralloc_extra`，size 0，像素在 `data[1]`。高通只有 1 个 fd，所以同一行
在原平台一直正确，在天玑必然让 guest 导入失败。

## 2 宿主日志（FACT）

```text
13:21:30.211 HuskWD  : WD 监听已就绪 socket=.../run/husk/display.sock 请求尺寸=2400x1080@60
13:21:30.213 HuskWD  : WD 已挂上 SurfaceView 2400x1080（BufferQueue 方向由系统管理）
13:21:30.213 HuskWD  : SurfaceView ring target=5 (min_undequeued=3)
13:21:30.213 HuskWD  : collecting 5 dma-bufs via SurfaceView dequeue/queue
13:21:30.219 HuskWD  :   buf[0] anb=0x73bf168610 raw_fd=164 dup=130 2400x1080 stride=2400 px=9600 B anb_format=2
13:21:30.221 HuskWD  :   buf[1] anb=0x73bf168710 raw_fd=168 dup=133 2400x1080 stride=2400 px=9600 B anb_format=2
13:21:30.222 HuskWD  :   buf[2] anb=0x73bf168810 raw_fd=175 dup=140 2400x1080 stride=2400 px=9600 B anb_format=2
13:21:30.223 HuskWD  :   buf[3] anb=0x73bf168910 raw_fd=179 dup=166 2400x1080 stride=2400 px=9600 B anb_format=2
13:21:30.228 HuskWD  :   buf[4] anb=0x73bf168a10 raw_fd=183 dup=173 2400x1080 stride=2400 px=9600 B anb_format=2
13:21:30.228 HuskWD  : collected 5 SurfaceView dma-bufs
13:21:30.228 HuskWD  : consumer 已连接 .../run/husk/display.sock (2400x1080@60)
13:21:30.228 HuskWD  : 已交付 5 个 dmabuf 给 producer
13:21:43.451 HuskWD  : 首帧已到达 fence=-1，SurfaceView queueBuffer 上屏
```

`KBASE_IOCTL_MEM_IMPORT failed`、`Failed to import Anland buffer`、`no usable fd`
这三条在本次会话中一条都没有出现。

## 3 画面（FACT）

`378-media/mtk-gnome-desktop-1322.png`，1080x2400 截屏，13:22。

- 顶栏完整，时钟「11月30日 13:22」正常渲染
- 左侧 dock 完整，5 个图标无遮挡、无色斑
- 壁纸为 Ubuntu 皇冠默认壁纸
- 桌面图标「新建文件夹」「回收站」「主目录」正常

对比高通侧长期存在的「最左 62px 竖带色斑」：本机这张图上没有复现。

## 4 稳定性（FACT，短窗口）

间隔 10 秒两次截屏 md5 相同：`6ce23ee2d194de1ecd392aa2b1276d59`。
画面无闪烁、无残影、无交替重绘。

## 5 输入（FACT）

`input tap` 后宿主侧日志出现 `输入 type=4 rc=0` 两条，截屏 md5 变为
`9b86e2c989cb69201cc190ddc2858709`，画面响应。

## 6 未验证项（NOT VERIFIED）

- 帧率、帧时间、延迟均未量化
- 连续运行超过 10 分钟的长稳未做
- 打开应用后的 surface 切换未测
- 横竖屏切换未测
- 输入映射的完整语义（长按右键、拖拽、滚轮）未测
- fence 仍是同步回退，未做异步
- 只在这一台 MT6893 上验过，其它 MTK SoC 未验

## 7 复现方式

```sh
cd LinuxHub-2.0 && sh gradlew assembleDebug
adb -s UKHMMB8PYTGECMNV install -r app/build/outputs/apk/debug/app-debug.apk
adb shell am start -n com.linuxhub.myth.husk/com.java.myapplication.MainActivity
# 点「进入桌面」
adb logcat -s HuskWD
```
