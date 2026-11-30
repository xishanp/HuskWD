# 0.0.39 · Wayland(WD) 呈现链落地总账

日期：2026-11-28 · 仓库：husk · 状态：进行中（未提交）

**一句话目标**：guest 里的 GNOME 不再经 X11 呈现，画面通过 WD（Anland 协议）的
dma-buf 直出到 Android 侧 SurfaceControl。高通（Adreno/KGSL → Turnip + zink）先跑通，
天玑（Mali/kbase → PanVK + zink）用同一实现换 GPU profile 复核。两条线最终都走 WD，
X11 只作过渡。

---

## 1 状态总表

| # | 事项 | 状态 | 证据 / 位置 |
|---|---|---|---|
| 1 | Anland 源码快照进仓库（协议+daemon+producer+mutter 后端） | ✅ 完成 | `src/protocol/c1f3916-legacy/`（61 文件，808 KB，GPL-3.0，`PROVENANCE.md` 钉 commit） |
| 2 | 快照门禁进 CI | ✅ 完成 | `tools/ci/audit-wd-bundle.sh`，已挂 `make check`；实跑 PASS |
| 3 | mutter 46 端口清单（65 hunk / 48 成功 / 17 失败 / 11 文件） | ✅ 完成 | `docs/design/wd-mutter46-port.md` |
| 4 | Go/No-Go：无 DRM 节点下的 EGL surfaceless + dma-buf 导入/回读 | ✅ PASS 15 / FAIL 0 | `docs/design/evidence/372-wd-egl-dmabuf-probe-20261128.md` |
| 5 | 社区清点（三类架构、7 个仓库、借什么） | ✅ 完成 | `docs/design/wd-prior-art.md` |
| 6 | mutter 46 端口实现（`src/backends/anland/`，只留显示+输入） | ✅ 完成 | `vendor/mutter/anland-46/mutter-46.2-huskwd.patch` |
| 7 | mutter 46 端口**编译验证** | ✅ 275/275 PASS | evidence **373**（干净树零 reject；`--anland` 自检通过） |
| 8 | 宿主侧 daemon + consumer + 输入路由 | ✅ 完成 | `host/wd/` 参考实现 + 应用侧重写 |
| 9 | 上机验收 7 项（首帧→窗口内容→输入→帧率/延迟→fence→soak→两链互不影响） | ✅ 全部通过 | evidence 374 / 378 / 379 / 380 |
| 10 | 许可证口径（发布门禁） | ⛔ 待用户定 | 见 §4 |

## 2 端口实现口径（第一阶段）

- 只接 **显示 + 输入**。HDR/色彩管理、剪贴板、音频、相机四个 anland 模块**不移植**
  （它们要逐个对 46 的 API，收益低风险高）。源码里保留注释说明，不留半接状态。
- `meta-backend-anland.c` 的 HDR 分支整段剥掉：`hdr_allowed/hdr_enabled/hdr_sdr_white_nits/
  hdr_content_gain_percent` 四个字段、两个 color-state 构造、`update_hdr_sdr_white`、
  `update_hdr_content_gain`、`check_hdr_render_support`、`get_hdr_copy_region`、
  `clutter_stage_view_set_anland_hdr_copy_func` / `queue_anland_hdr_copy` 调用。
  线协议里的 `anland_hdr_mode_for_hal()` 保留（属于 producer 库，按 SDR 判定格式）。
- `MtkRegion`/`MtkRectangle` 保留：mutter 46 已经有 `mtk/` 命名空间，不需要换回 `Meta*`。
- 后端 include 平铺（`"protocol.h"`、`"anland_device.h"`），所以在
  `src/backends/anland/meson.build` 里补 `include_directories('.', 'common', 'libdisplay_producer')`。
- mutter 46 的 meson 选项在 `meson_options.txt`（不是 48 的 `meson.options`），
  上游补丁那一段会落到 `Oops.rej`，按 46 的位置重放。

## 3 判定口径（不许含糊）

- **补丁能干净应用 ≠ 能编译 ≠ 能上屏。** 三段分开记，三段都过了才算完成。
- 端口产物是「补丁 + 新增后端目录」，可复现：给 mutter 46.2 源码树打一遍就能重建。
- 上机前不许对外说「WD 跑通」；只能引用 evidence 编号。

## 4 阻塞：许可证（需用户拍板）

Husk 本体 Apache-2.0；可用的 WD 实现（Anland / Portal / Xtr126 / Piperella / DroidNative）
全是 GPL-3.0，`libwayland-ahb` 无许可证（不可用）。三条路：

1. **（建议）** 运行时本体保持 Apache-2.0，WD 显示组件单独 GPL-3.0，发行包带两份许可，
   发布页写明「包含 GPL-3.0 组件」；
2. 整体改 GPL-3.0；
3. 自研协议（等于重做 Anland，不建议）。

**代码可以照常推进；发布门禁卡在这一项。**

关于「不提借鉴来源」：代码里保留版权头、`vendor/*/PROVENANCE.md` 和 `LICENSE` 是许可证
要求（删了就侵权）；但**对外宣传文案、README 首页可以不写「借鉴自谁」**，只讲我们自己
的架构。这两件事不冲突。

## 5 发布口径

- 一个版本收两条链：`0.0.39` 同时包含高通 WD 与天玑 WD 的 profile 分流（驱动不同，
  呈现链同一套）。
- 发版前置：§1 的 6/7/8/9 全绿 + `VERSION`/`CHANGELOG`/`README`/`STATUS`/`LIMITATIONS`/
  `COMPATIBILITY`/`RESULTS` 一致 + `SHA256SUMS` + 只发 Husk runtime。
