# 开发计划：图元契约 → 性能底座 → 符号库编辑器

> 本文把三份设计文档合并成一条可执行的路线：`scalability-analysis.md`（规模风险）、`shape-model-design.md`（类型契约）、`symbol-library-editor-design.md`（符号库编辑器）。
>
> 结论先行：不要按三篇文档的原始顺序分别开工。**先用 1.5 天把图元契约建立起来**，让后续所有"新增类型漏改分支"变成编译错误；**再花 4–5 天修性能公共分母**（`Selection`、`Scene`、`children_of`、位号表），这四条同时是符号编辑器的粘贴、删除、放置路径；**然后一次性决定 `body` 归属**，避免符号库 P1 先内联、再为共享定义返工。

## 1. 前提与范围

| 项 | 取值 |
| --- | --- |
| 目标 | 图元模型可扩展、万级到十万级对象可交互、符号库编辑器可独立创作四类符号并放置到图纸 |
| 技术栈 | C++20（`CMAKE_CXX_STANDARD 20` 已开启，concept 可用）、Qt 6、nlohmann JSON、Eigen |
| 现有基线 | `core` 纯模型（无 Qt）、`view` 渲染、`schematic` 编辑器门面、`qa` 单测 |
| 交付形态 | 代码 + 单测 + 三份设计文档同步更新 |
| 不含 | De Morgan、单元交换、ERC/BOM 完整性、外部符号格式互转、图形布尔运算 |

**规模前提需要先确认（决策 D1）**：30 万对象是设计上限还是真实目标。若是真实目标，P2 与 P9 都做；若日常使用在万级以内，P2 只做 `Selection` 与 `Scene` 两条，P9 改为"实测触发"。

## 2. 阶段总览

| 阶段 | 内容 | 依赖 | 估时 | 里程碑 |
| --- | --- | --- | --- | --- |
| P0 | 决策与基线：拍板 D1–D3，跑通全量测试，记录基线指标 | — | 1 天 | — |
| P1 | 图元契约：元素级重载 + `Primitive` concept + `kTypeNames` 断言 | — | 1.5 天 | M1 |
| P2 | 性能公共分母：`Selection`、`Scene` 增量、`children_of`、位号表、批量发布 | 可与 P3 并行 | 4.5 天 | M2 |
| P3 | 图元与样式模型：`Shape` 扩 7 种、`transformed_bounds` 补数学、`StyledShape`、`body` 共享化 | P1 | 5 天 | M3 |
| P4 | 符号库模型与 `.sedalib` IO：四类、多 section、整库读写、类别校验 | P3 | 4 天 | M3 |
| P5 | 符号编辑器窗口：`DocumentKind`、画布模式、符号树、section 标签页 | P4 | 4 天 | M4 |
| P6 | 引脚工具与类别面板：`PIN_PLACE_ACTION`、属性面板、图框入口编辑器 | P5 | 4 天 | M4 |
| P7 | 位号与放置：`section`/`reference_label`、`allocate_unit`、分类放置、电源命名 | P6 + P2 位号表 | 6 天 | M5 |
| P8 | 拍平导出、实例一致性校验、测试补全、文档收尾 | P7 | 3 天 | M6 |
| P9 | 规模化专项（可选）：网表分桶、流式 IO、撤销栈上限、渲染合批 | 实测触发 | 5–8 天 | — |

合计 **33 个工作日**（单人，含测试，不含 P9）；两人并行时关键路径约 28–29 天，并行点在 P2 与 P3/P4。

口径说明：符号库文档现计划 26 天（含 `body` 共享化多出的 1 天），加上决策基线 1 天、图元契约 1.5 天、性能公共分母 4.5 天，合计 33 天。三篇文档去重后没有额外增加总量。

### 2.1 进度

| 阶段 | 状态 | 提交 |
| --- | --- | --- |
| P0 决策与基线 | 完成（D1/D2 已定，D3 仍在"只告警"口径） | — |
| P1 图元契约 | 完成 | `a56debd` |
| P2 性能公共分母 | 完成 | `972bf43` |
| P3 图元与样式模型 | 完成 | `5a7956e` |
| P4 符号库模型与 IO | 完成 | `ab70f20` |
| P5 符号编辑器窗口 | 完成 | `f1c190c` |
| P6 引脚工具与类别面板 | 完成 | `e3c0215` |
| P7 位号与放置 | 完成 | `2c37828`、`f172960` |
| P8 导出、校验与收尾 | 完成 | 见本轮提交 |
| P9 规模化专项 | 未启动（等实测触发） | — |

当前全量 `ctest` 为 269 个用例。

## 3. 各阶段任务与验收

### P0 决策与基线（1 天）

- 确认目标规模（D1）、`body` 归属（D2，已建议共享）、库改版传播策略（D3）。
- 跑一次全量 `ctest`，记录现有用例数与耗时；用一份 1 万 / 5 万对象的样例图纸记录打开、全览、单次移动的耗时与内存，作为 P2 的对照基线。
- 产出：一页基线数据（无需提交代码）。

**验收**：基线数据可复现；三个决策有明确结论并写回文档。

### P1 图元契约（1.5 天）——M1

任务（对应 `shape-model-design.md` 阶段 1、2）：

1. 把 `bounds` / `is_valid` / `translate` / `hit_test` / `intersects` 从"容器级"下沉到元素级，容器级只剩一行 `std::visit` 转发。
2. 定义 `concept Primitive` + `TypeList` / `all_primitives` + `static_assert`，覆盖 7 种几何类型。
3. `kTypeNames` 表驱动 + `variant_size` 断言 + `type_name` 全类型测试；枚举 `switch` 去掉 `default`。
4. 清理 `geometry.cpp:451` 的兜底 `else`。

涉及文件：`core/geometry.h/.cpp`、`core/object.h`、`qa/core/entity_extensions_test.cpp`（新增 `type_model_test.cpp`）。

**验收**：向 `GeometryList` 加入 `struct Dummy{}`，编译失败并精确指出缺 `bounds`/`is_valid`/`translate`；删掉一个 `kTypeNames` 项，编译失败；打乱顺序，运行期测试失败。

### P2 性能公共分母（4.5 天）——M2

任务（对应 `scalability-analysis.md` §3–§6、§9 优先级 2–5）：

1. `Selection` 改为 `unordered_set<ObjectId>`（或页内位图），`contains` 降为 O(1)；`hidden` 列表同样处理。
2. `Scene::apply_change` 按 `ChangeSet` 的 `added/removed/updated` 局部增删，去掉无条件 `rebuild`；`rebuild` 只留打开文件路径。
3. `Document` 增加 `unordered_map<ObjectId, small_vector<ObjectId>>` 反向索引，`children_of` 降为 O(children)；级联删除改为一次分桶遍历。
4. 位号注册表：`unordered_set<string>` 已用位号 + 每前缀最大序号 + 预留单元集合，`next_reference` 降为 O(1)，同时为 P7 的 `allocate_unit` 预留接口。
5. 批量发布：粘贴、删除、多选移动合并为一次 `ChangeSet`、一次索引更新、一次重绘；剪贴板按 `parent_id` 分组。

涉及文件：`core/selection.*`、`core/scene.*`、`core/document.*`、`core/commands.*`、`schematic/editor_controller.cpp`。

**验收**（5 万对象样例）：全选平移 ≥ 30 FPS；单次移动 < 5 ms；粘贴 500 对象 < 100 ms；删除 1 万对象 < 1 s；既有 `qa/core/*` 全通过。

### P3 图元与样式模型（5 天）——M3

任务（对应 `shape-model-design.md` 阶段 3、4 与 `symbol-library-editor-design.md` §5.1、§5.4）：

1. `Shape` 从 3 种扩到 7 种，且由 `GeometryList` 单一派生，`Shape`/`Entity` 共用一份清单。
2. `transformed_bounds` 补圆、圆弧、折线、样条；圆弧镜像交换起止角并取补角，配"镜像后首尾点 = `sample_arc` 首尾点"单测。
3. 引入 `StyledShape`（`Shape` + `Style`），逐图元配色；`SymbolSection` 持有 `vector<StyledShape>`。
4. `Component.body` 改为 `shared_ptr<const SymbolSection>` + `SymbolRegistry`（按 `symbol_id`、section 缓存、内容去重）；`operator==` 按内容而非指针。
5. `json_fields` 的 `shape_json` / `shape_from_json` 补 4 种 + 可选 `style`；图纸仍内联写出 body，旧文件缺 `style` 回退对象级样式。
6. 渲染：`draw_shape` 7 种、`draw_component` 逐图元取样式、`draw_annotations` 同步；`snap.h` 的 `anchor_point` 补 `Pin`。

**验收**：含圆/弧/样条的符号经元件库格式与图纸格式往返后几何与样式一致；镜像圆弧单测通过；旧 schematic 打开颜色不变；`eda_core_tests` 全通过。

### P4 符号库模型与 `.sedalib` IO（4 天）——M3

任务（对应符号库文档 P0）：

1. `SymbolDefinition` / `SymbolSection` 四类模型（Part / Power / Port / SheetFrame）、`UnitKind`、`FrameEntry`。
2. 类别硬约束校验（电源恰好 1 个 power 引脚、端口恰好 1 连接点且方向必填、图框恰好 1 图幅矩形）。
3. `section_from_document` / `section_to_document`。
4. `.sedalib` 整库读写：打开即全量解析，容错缺 `class` 按 Part。
5. 单测：四类往返、多 section、非法输入拒绝。

**验收**：含四类符号的库文件往返一致；缺字段容错；非法类别被拒并给出可读错误。

### P5 符号编辑器窗口（4 天）——M4

任务（对应符号库文档 P2）：

1. `DocumentKind`（Schematic / Symbol），Symbol 模式允许 `Pin` 无父对象。
2. `EditorController::load_from_document`；`CanvasMode`、`fit_content`、原点标记、跳过图框与标题栏。
3. `ToolController` 支持工具子集。
4. 窗口骨架：工具栏、符号树（四类根节点）、section `QTabWidget`、属性面板位、状态栏。

**验收**：打开整库后树按四类分组；切 section 不串撤销栈；空文档视图在原点 ±20 mm；能画 7 种图元。

### P6 引脚工具与类别面板（4 天）——M4

任务（对应符号库文档 P3）：

1. `PIN_PLACE_ACTION`：网格/锚点吸附、四向拖出、长度 0.635 倍数、编号自增、端点重合拒绝；电源/端口第二引脚拒绝。
2. 属性面板换绑 `DocumentKind = Symbol`；类别专属面板（位号前缀/同质异质/后缀样式、电源 value、端口方向）。
3. 图框入口列表编辑器（名称/方向/边/偏移），画布实时反映。
4. 库级操作：新增/重命名/删除符号、新增/复制 section、同质重排提示。

**验收**：引脚四向可放、可调长、编号正确；入口位置与 `SheetEntry` 换算一致；删除中间单元弹出重排提示。

### P7 位号与放置（6 天）——M5

任务（对应符号库文档 P4）：

1. `Component.section` / `section_count` / `section_suffix`；`reference_label` 统一供画布、属性面板、网表面板、ERC 使用；BOM/CSV 保持基位号。
2. `allocate_unit` 接入 P2 的位号注册表：同 symbol 同基位号、目标 section 空闲则复用，否则分配新基位号；越界或占用即失败。
3. 分类放置分派：普通（`allocate_unit`）、电源（不进位号/BOM，网络名走命名链）、端口、图框（按 `frame_entries` 生成入口）。
4. 网表命名链增加电源来源（端口/标签之后、自动名之前），复用 `label_conflicts` 报告同名冲突。
5. 元器件库面板按类别 → 符号 → section 展示，缩略图按 section 渲染。

**验收**：放第 1 单元得 `U1A`，第 2 单元得 `U1B`；数字样式得 `U1-1`；电源符号网络名取 value 且不进 BOM；端口/图框生成对象字段正确。

### P8 导出、校验与收尾（3 天）——M6

任务：

1. 拍平导出整个库：普通每 section 一模板、电源一模板；端口/图框跳过并汇总提示；配色降级提示。
2. 打开图纸的一致性校验：`section >= section_count`、同 `reference` 重复 section 告警。
3. 旧文件兼容回归（缺 style / 缺 section / 缺 symbol）。
4. 补测试与文档：`qa/symbol_editor_test.cpp`、`qa/core/symbol_library_json_test.cpp`；三份设计文档与本文同步。

**验收**：符号库文档 §16 的 13 条验收全通过；全量 `ctest` 绿；无新增编译警告。

实现口径（P8 落地时定稿）：

1. **拍平规则**：普通符号每个 section 一个模板（共用 `symbol_id`，靠 `section` 区分）；电源符号一个模板并置 `power` 标记；端口/图框跳过，返回 `skipped_ports` / `skipped_frames` 计数，界面汇总提示。
2. **配色不再降级**：扁平格式 v2 的 `body` 早已是 `StyledShape`，导出/导入保留逐图元颜色与线宽，因此原计划的"配色降级提示"取消。
3. **扁平格式扩展**：`*.json` 增加可选的 `section` / `section_count` / `section_suffix`，缺省即单单元，旧文件无需迁移；导入按 `(symbol_id, section)` 合并，多单元不再互相覆盖。
4. **一致性校验**：`core/document_check.h` 的 `check_units` 在打开图纸后执行，越界与重复单元以中文说明返回；`DOCUMENT_MANAGER` 缓存结果，`MainWindow` 打开后弹一次告警。
5. **兼容策略**：`style` 由必填改为可选（缺省用默认样式），`symbol` / 多单元字段本就是可选，旧图纸可直接打开。

### P9 规模化专项（可选，5–8 天）

仅在实测触发时做（决策 D1）：

- 网表推导按 `(round(x/ε), round(y/ε))` 分桶，O(T²) → O(T)。
- 保存流式写 `std::ostream`；加载直接 `emplace` 进 `Document`。
- 撤销栈条数上限 + 仅存变化字段；几何比较引入 epsilon。
- 渲染按 z 预排序扁平数组、同色同线宽合批、文字视口裁剪 + 字形缓存。

**触发条件**：常开文档对象数 > 5 万，或全览帧率 < 30 FPS，或网表面板打开后编辑延迟 > 200 ms。

## 4. 关键决策

| 编号 | 决策 | 时点 | 建议 |
| --- | --- | --- | --- |
| D1 | 目标规模是 30 万对象还是万级 | P0 | 按真实场景定；决定 P2 范围与 P9 是否启动 |
| D2 | `Component.body` 内联还是共享 | P0（已建议共享） | 共享 `SymbolSection` + `SymbolRegistry`；文件仍内联写出 |
| D3 | 库符号改版是否传播到已放置实例 | P5 前 | 共享引用为前提；先提供"按库更新实例"命令，默认不自动改 |
| D4 | 电源网络名取 `value` 还是引脚 `name` | P7 前 | 优先 `value`，缺省回退 `name`；冲突走 `label_conflicts` |
| D5 | 端口符号图形固定旗标还是自由绘制 | P6 前 | 固定三种预制外形，降低编辑器复杂度 |
| D6 | 拍平导出跳过 Port/Frame 的提示方式 | P8 前 | 导出前汇总数量与原因，不静默跳过 |

## 5. 依赖与并行

```text
P0 ─┬─▶ P1 ──▶ P3 ──▶ P4 ──▶ P5 ──▶ P6 ──▶ P7 ──▶ P8
    └─▶ P2 ─────────────────────────────┘（位号表供 P7）

P9 由实测触发，可与 P4–P8 并行
```

- P1 是所有类型扩展的前置，必须先做。
- P2 与 P3 可两人并行，但两者都会改 `document.h`（P2 加反向索引与位号表，P3 加 `SymbolRegistry`），建议 P3 的注册表实现单独放 `core/symbol_registry.*`，`document.h` 只加一个成员，减少冲突。
- P4 依赖 P3 的 `StyledShape` 与 `SymbolSection`，不宜提前。
- P7 的 `allocate_unit` 依赖 P2 的位号注册表，两者接口在 P2 就要按"基位号 + 单元占位"设计。

## 6. 验收预算

| 指标 | 目标 | 阶段 |
| --- | --- | --- |
| 单次编辑（移动一个器件） | < 5 ms（5 万对象） | P2 |
| 粘贴 500 对象 | < 100 ms | P2 |
| 删除 1 万对象 | < 1 s | P2 |
| 全览帧率 | 只与视口内对象数相关 | P2 / P9 |
| 网表推导（35 万终端） | < 100 ms | P9 |
| 文档内存（30 万对象） | < 90 MB | P2 / P9 |
| 打开 100 符号的 `.sedalib` | < 1 s | P4 |
| 7 种图元往返 | 几何与样式逐位一致 | P3 / P4 |
| 位号 | `U1A`/`U1-1`，单 section 仍为 `R1` | P7 |
| 旧文件 | 颜色、位号、图形不变 | P3 / P8 |

## 7. 风险登记

| 风险 | 影响 | 缓解 |
| --- | --- | --- |
| `Component.body` 共享化编译面广 | 大面积返工 | P3 单独提交；`operator==` 按内容比较；先跑 `schematic_json_v2_test` |
| 位号语义拆分影响 BOM/ERC/网表 | 结果错位 | 显示统一走 `reference_label`，BOM 用基位号；补单 section 回归 |
| `Scene` 增量更新与索引一致性 | 漏对象或幽灵对象 | 每次 `ChangeSet` 后做一次抽样校验（debug 构建断言全量 rebuild 结果一致） |
| 电源名插入命名链 | 网表/ERC 结果变化 | 显式标签优先；补冲突用例 |
| 同质重排导致实例索引越界 | 图纸打开告警 | 只重排库；打开校验 + "按库更新实例" |
| 文档事实漂移 | 按错行号改代码 | 实施前按符号名重新定位（行号会偏移 ±3 行） |

## 8. 完成定义（DoD）

每个阶段视为完成需同时满足：

1. 代码合并，`ctest` 全绿，`qa` 中对应测试新增或更新。
2. 无新增编译警告（`/W4` 级别）。
3. 受影响的文档同步更新（三份设计文档 + 本文的阶段状态）。
4. 性能类阶段附一次对照数据（基线 vs 当前）。

## 9. 文档修订记录

本轮对三份设计文档做了以下修正：

| 文档 | 修正 |
| --- | --- |
| `scalability-analysis.md` | `Component` 字符串数 6 → 5，对象尺寸 300 → 260 字节；补充"`body` 共享化必须先于符号库 P1"的排序说明；补充规模前提与 P9 触发条件 |
| `shape-model-design.md` | 删除"元件库 Qt JSON 第二套序列化"的错误描述（实际已统一在 `json_fields`）；阶段 4 从"合并两套序列化"改为"补齐 4 种图元并验证往返"；兜底行号 450 → 451；补充 `anchor_point` 缺 `Pin` 的功能影响 |
| `symbol-library-editor-design.md` | `Shape` 改为引用 `GeometryList` 单一清单；新增 §5.4 决定 `body` 共享 `SymbolSection`；阻塞点补 `anchor_point` 与图元契约两条；改动清单补 `transformed_bounds`、`draw_annotations`、`snap.h`、`SymbolRegistry`；P1 估时 4 → 5 天，总计 25 → 26 天 |
