# ROADMAP · HuskWD

> 与 Husk 的 `ROADMAP.md` 同一套写法：只写「现在到哪、下一步做什么、卡在哪」。
> 缺陷记账在 [`LEDGER.md`](LEDGER.md) 与 [`docs/design/wd-defect-ledger.md`](docs/design/wd-defect-ledger.md)。

## 1 · 一句话状态（2026-12-26）

**两条链都完整可用并真机验收。**

- 高通（OPPO PLE110 / Adreno 825 / KGSL）：进桌面、dock、顶栏、应用窗口、鼠标、触摸板手势、
  键盘、软键盘 IME 文本、直接触摸、双指三指手势、设置页全部跑通；横屏左边缘脏块由驱动侧 `H67` 处置。
- 天玑（RMX3357 / MT6893 / Mali-G77 MC9）：进桌面、60.69 fps、指针与点击双击右键、`Xwayland :0`
  接 X11 应用、剪贴板双向、连续运行 ≥30 分钟无崩溃。

两条链共用同一套协议、同一个 daemon、同一份 mutter 后端，差别只在 `gpu-env` 与客人侧 Vulkan 驱动。

## 2 · 发布形态

按 SoC 出两个产物，**不用分支**：

| 产物 | SoC / 驱动链 | 状态 |
|---|---|---|
| `HuskWD-<ver>-qcom` | 高通：Adreno + KGSL + Turnip / zink | 当前版本 `1.0.0`；沿用已验收基线 |
| `HuskWD-<ver>-mtk` | 天玑：Mali + PanVK + kbase | 当前版本 `1.0.0`；沿用已验收基线 |

## 3 · 下一步（增强项，按收益排序）

功能面已经收口，下面都是质量与性能，不影响当前可用性。

1. **上游快照健壮性**：`recv_fds()` 改成循环补读并校验 `MSG_CTRUNC`，`refresh_done()`
   补 `cmsg_level` 校验。复核结论与影响面见 [`docs/design/wd-upstream-limits.md`](docs/design/wd-upstream-limits.md)。
   要改就得动 vendored 快照，会破 `make check` 的字节级门禁，故单独立项。
2. **fence 异步化**：当前是同步回退，等 fence 再上屏；功能与帧率已达标，异步化换的是延迟。
3. **指针加速曲线**：现在是线性相对位移 × 速度系数，曲线属手感。
4. **端到端门禁脚本化**：`make check` 只做静态审计，端到端仍靠人工 adb。
5. **更多 SoC 与大页宽**：跨 SoC 是设计能力，不是当前目标。

## 4 · 明确不做

见 [`docs/LIMITATIONS.md`](docs/LIMITATIONS.md) 与 `LEDGER.md` §9。
