# WD 呈现链的许可证边界（2026-11-28 定案）

> 口径（用户 2026-11-28 决定）：**单独标识**。Husk 运行时本体继续 Apache-2.0，
> WD 呈现链组件单独按 GPL-3.0 标识，发行包里两份许可并存、逐处写明。

## 1 为什么必须分开

| 组件 | 上游 | 许可证 |
|---|---|---|
| Anland（协议/daemon/consumer/producer 库 + mutter 后端） | `SuperTurtleDev/anland` | **GPL-3.0** |
| mutter 46.2 本体 | GNOME | GPL-2.0-or-later |
| Husk 其余全部（loader、runtime、app-rs、工具链） | 本项目 | Apache-2.0 |

Apache-2.0 与 GPL-3.0 **不兼容**（Apache-2.0 带专利终止与附加条款），所以不能把 GPL 代码
「并进」Apache-2.0 的部分里宣称整体 Apache。反过来，GPL-3.0 代码**可以**和
GPL-2.0-or-later 的 mutter 合成一个 GPL-3.0 的二进制（mutter 允许升级到 v3）。
这就是本方案成立的前提：**GPL 的那一坨自成一个边界，Husk 本体碰不到它。**

## 2 边界（哪些文件是 GPL-3.0）

**GPL-3.0（仅这些）：**

```text
src/protocol/c1f3916-legacy/**                      上游快照（含 LICENSE = GPL-3.0）
vendor/mutter/anland-46/mutter-46.2-huskwd.patch  我们对 mutter 的移植补丁（含 anland 后端）
tools/build/mutter-46-huskwd.sh                      构建脚本（调用上面的补丁）
app-rs/wd/**（新增）                                  宿主侧消费者封装 + 桥
```

**仍是 Apache-2.0（不受影响）：** 仓库里其他所有内容，包括 loader、`runtime/`、
`app-rs/` 的其他模块（除 `app-rs/wd/`）、`tools/` 中与 WD 无关的脚本、文档。

## 3 发行包怎么标

发布 runtime / APK 时：

1. 包内附两份许可：`LICENSE`（Apache-2.0）与 `LICENSE-WD-GPL-3.0`（GPL-3.0 全文）；
2. `NOTICE` 里逐条列出 GPL 组件与其来源 commit（见 NOTICE 第 6 条）；
3. 发布页写明「本发行包包含 GPL-3.0 组件（WD 呈现链）」；
4. **对应源码义务**：GPL 组件必须能拿到源码 —— 我们给的就是本仓库里的
   `src/protocol/`（完整快照）+ `vendor/mutter/anland-46/*.patch`（我们对 mutter 的改动），
   加上 `PROVENANCE.md` 钉死的上游 commit，任何人都能重建。

## 4 没选的方案

- 整体改 GPL-3.0：会把 loader/运行时/app 全部拉进 GPL，跟现在的 Apache 生态（含商业使用）
  冲突，不选。
- 自研协议：等于重做 Anland 的 daemon/consumer/producer/mutter 后端，时间成本远超收益，不选。

## 5 待办（发布门禁）

- [ ] `LICENSE-WD-GPL-3.0` 落仓库根（内容 = `src/protocol/c1f3916-legacy/LICENSE` 全文）
- [ ] `NOTICE` 第 6 条（已写）
- [ ] `make dist` / APK 打包时把两份许可都塞进去，并由 `tools/ci/audit-runtime-package.sh` 断言
- [ ] 发布页文案（`docs/RELEASE.md` 模板）加一句「含 GPL-3.0 组件」
