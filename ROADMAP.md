# ROADMAP · HuskWD

> 与 Husk 的 `ROADMAP.md` 同一套写法：只写「现在到哪、下一步做什么、卡在哪」。
> 缺陷记账在 [`LEDGER.md`](LEDGER.md) 与 [`docs/design/wd-defect-ledger.md`](docs/design/wd-defect-ledger.md)。

## 1 · 一句话状态（2026-11-29）

**高通端（Adreno + KGSL + Turnip / zink）的 WD 桌面已经完整可用并真机验收**：进桌面、dock、顶栏、
应用窗口、鼠标、键盘、直接触摸（点/划/滚动）、设置页全部跑通；横屏左边缘脏块由驱动侧 `H67` 处置。
天玑端（Mali + PanVK + kbase）为**零**，同一套协议/daemon 换 GPU profile 即可开始。

## 2 · 发布形态

按 SoC 出两个产物，**不用分支**：

| 产物 | SoC / 驱动链 | 状态 |
|---|---|---|
| `HuskWD-<ver>-qcom` | 高通：Adreno + KGSL + Turnip / zink | **当前唯一在发**（`0.1.7-qcom`） |
| `HuskWD-<ver>-mtk` | 天玑：Mali + PanVK + kbase | 0.1.8 已发布并验收 |

## 3 · 下一步（按依赖顺序）

1. 初始化自检落地验证（App 侧 `doro_freeze_desktop`：关 Tiling Assistant + 落环境快照）。
2. 双指/三指上滑 → 显示应用（`W23`）真机验收。
3. 帧率/延迟、fence、soak（≥300 s）、两条 GPU 链互不影响。
4. 天玑线开张：换 GPU profile + PanVK/kbase 驱动侧补丁。

## 4 · 明确不做

见 [`docs/LIMITATIONS.md`](docs/LIMITATIONS.md) 与 `LEDGER.md` §9。
