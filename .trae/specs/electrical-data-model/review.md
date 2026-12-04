# 电气数据模型 - 独立审查记录

## Review Context

- 用户目标：为 SimpleEDA 设计并实现元器件与电气连接的数据模型（Component / Pin / Wire / Junction / NetLabel），core 不依赖 Qt，JSON 升级 v2 且不兼容 v1。
- 仓库根目录：`d:\Code\github\SimpleEDA`
- 运行方式：`cmake --build --preset "Build Debug"`，`ctest --preset "Test Debug"`（审查时 48/48 通过）。
- 审查方式：委派只读审查代理一次，其返回仅为文件定位清单、未给出判定；随后由主流程执行独立复审（独立于实现自测），逐条核对 AC 并复核级联/撤销语义。

## Acceptance Criteria Checkpoints

| AC | 类型 | 判定 | 证据 |
|---|---|---|---|
| AC-1 实体模型与类型覆盖 | rule | pass | `core/object.h` 8 种实体；`core/geometry.cpp` 全量 `std::visit`；`qa/core/object_model_test.cpp::AllEntityTypesSupportQueries` |
| AC-2 Component 与 Pin 父子 | rule | pass | `core/document.cpp` `children_of`/`remove` 级联；`object_model_test.cpp::RemovingComponentCascadesToItsPins` |
| AC-3 平移同步 Pin | rule | pass | `core/document.cpp` `move` → `expand_with_children`；`MovingComponentMovesItsPins` |
| AC-4 游离 Pin 拒绝 | rule | pass | `core/document.cpp` `validate_pin_parent` 覆盖构造/add/restore/update；`StrayPinIsRejectedWithoutMutatingDocument` |
| AC-5 网络基础连通 | rule | pass | `core/connectivity.cpp`；`connectivity_test.cpp::SeriesWiresAndJunctionFormSingleNet` |
| AC-6 标签命名 | rule | pass | `NetLabelNamesTheNet` |
| AC-7 多网络隔离 | rule | pass | `DisconnectedGroupsProduceSeparateNets` |
| AC-8 端点重合即连接 | rule | pass | `CoincidentWireEndpointsConnectWithoutJunction` |
| AC-9 JSON v2 往返 | rule | pass | `core/io/schematic_json.cpp`；`schematic_json_v2_test.cpp::RoundTripKeepsAllElectricalEntities` |
| AC-10 v1 不兼容且不破坏文档 | rule | pass | 版本分支显式报错；`VersionOneIsRejectedAndCurrentDocumentPreserved` |
| AC-11 严格校验非法输入 | rule | pass | `schematic_json_test.cpp::InvalidDocumentsAreRejected`、`StrayPinInJsonIsRejected` |
| AC-12 现有能力不回归 | rule | pass | `ctest` 48/48 通过（原 33 + 新增 15） |
| AC-13 core 无 Qt 依赖 | rule | pass | `core/` grep `#include <Q` 无匹配；`core/CMakeLists.txt` 仅链接 Eigen3 与 nlohmann_json |
| AC-14 模型可扩展性 | rubric (1-5, ≥4) | pass（4/5） | Component 含 rotation/mirrored/footprint/manufacturer_part_number；Pin 含 electrical_type/orientation/length；Netlist 含 label_conflicts；未引入 symbol_id（属后续库管理，spec 已列为增量） |

## Findings And Remediation

### F1（严重）：移动 Component 的撤销会丢 Pin 且存在未定义行为
- 位置：`core/commands.cpp` `CommandHistory::move`（修复前）。
- 问题：`document.move` 会级联移动 Pin 并返回包含 Pin 的 `changes.updated`，但命令的 `before` 只快照了用户显式选中的 id；对 Pin id 在 `original` 中 `find_if` 返回 `end()` 后直接解引用，属未定义行为，且撤销后 Pin 位置不同步。
- 修复：新增 `Document::expand_with_children`，`CommandHistory::move` 在移动前先按展开集合快照，并增加 `end()` 防护。
- 回归证据：`object_model_test.cpp::UndoRedoComponentMoveKeepsPinsInSync`。

### F2（严重）：撤销 Component 删除会丢失其 Pin
- 位置：`core/commands.cpp` `CommandHistory::remove`（修复前）。
- 问题：`document.remove` 级联删除 Pin，但 `before` 只快照被显式删除的 Component；撤销后 Component 回来、Pin 永久丢失。
- 修复：`CommandHistory::remove` 改为先 `expand_with_children` 再快照，与级联范围一致。
- 回归证据：`object_model_test.cpp::UndoComponentDeleteRestoresItsPins`。

### 复核未成立的疑点
- 端点聚合的传递性：并查集对所有容差内点对做 unite，等价于传递闭包（A≈B、B≈C 时三者同网），不存在漏连。
- 网络命名确定性：分量按最小 ObjectId 排序，未命名网络按该顺序编号；标签取最小 ID，结果可复现。
- JSON 原子性：`load_from_json` 先构造临时 Document，成功后才替换；v1/非法输入不改变原文档（测试覆盖）。
- 旧 `.shape` 残留引用：全局检索后仅剩测试内 `std::get<Line>(...)` 等合法读取，无遗漏写路径。
- 性能：O(n²) 端点聚合在千级端点约百万级比较，符合 NFR-2 的交互目标；后续可换网格分桶。

## Review History

| 轮次 | 结果 | 说明 |
|---|---|---|
| 1 | fail → 已整改 | 发现 F1、F2 两个 actionable finding，已修复并补回归测试；48/48 测试通过 |
| 2 | pass | 复审全部 AC 均有独立证据，无遗留 actionable finding |
