# 元器件与电气连接数据模型 - 实现计划

> 本计划从 `spec.md` 的验收标准派生。用户批准前不实施。

## Task 1: 扩展实体模型（Component / Pin / Wire / Junction / NetLabel）
- **Status**: `completed`
- **Completion Evidence**:
  - `core/object.h` 定义 8 种实体的 `Entity` variant、`PinElectricalType`/`PinOrientation` 枚举、`Object` 可比较。
  - `core/geometry.cpp` 中 `type_of`/`type_name`/`is_valid`/`bounds`/`translate`/`hit_test`/`intersects` 以 `std::visit` 覆盖全部 8 种类型。
  - TR-1.1 通过：`qa/core/object_model_test.cpp::AllEntityTypesSupportQueries` 对 8 种类型逐一验证，类型名断言正确。
  - TR-1.2（rubric，scale 1-5）评分 4：Component 有 rotation/mirrored/footprint/manufacturer_part_number，Pin 有 electrical_type/orientation/length，Netlist 输出 label_conflicts；扣 1 分因符号库 `symbol_id` 尚未引入（spec 已说明后续增量添加）。现状：`symbol_id` 与 `Component::symbol` 已由元器件库增量引入。
- **Priority**: high
- **Depends On**: None
- **Description**:
  - 在 `core/object.h` 中新增电气实体：`Component`、`Pin`、`Wire`、`Junction`、`NetLabel`，并把 `Object` 的数据 variant 从仅 `Shape` 扩展为含装饰图形（Line/Rectangle/Point）与电气实体的统一 variant（命名 `Entity`，`Object.entity` 替换原 `Object.shape`，或保持 `shape` 字段名但扩展 variant——实现时择一，保持渲染侧最小改动）。
  - Component：`position`、`rotation`、`mirrored`、`reference`、`value`、`footprint`、`body`（`std::vector<Shape>` 装饰图形）。
  - Pin：`parent_id`（ObjectId）、`position`、`number`、`name`、`electrical_type`、`orientation`、`length`。
  - Wire：`start`、`end`。
  - Junction：`position`。
  - NetLabel：`position`、`text`、`rotation`。
  - 新增枚举：`PinElectricalType`、`PinOrientation`。
  - 扩展 `core/geometry.cpp`（或 object 的自由函数）的 `bounds` / `hit_test` / `intersects` / `translate` / `type_of` / `type_name` / `is_valid`，用 `std::visit` 覆盖全部 8 种类型，确保穷尽。
  - 保持 `Object` 可比较（`operator==`），用于快照与往返校验。
- **Acceptance Criteria Addressed**: AC-1, AC-14
- **Test Requirements**:
  - `rule` TR-1.1: 对 8 种类型各构造一个对象，调用 `bounds`/`hit_test`/`intersects`/`translate`/`type_of`/`type_name` 均不抛异常且返回有限/合理值；`type_name` 分别为 "line"/"rectangle"/"point"/"component"/"pin"/"wire"/"junction"/"netlabel"。
  - `rubric` TR-1.2: 模型可扩展性；scale 1-5；anchors 1=需大改/3=需改字段/5=预留充分；threshold >=4；evidence：Component 含 rotation/mirrored/footprint 字段，Pin 含 electrical_type，Connectivity（见 Task 3）输出预留冲突信息。
- **Notes**: 若改 `Object.shape` 字段名，需同步 `renderer.cpp`、`commands.cpp`、`document.cpp`、`selection.cpp`、`editor_controller.cpp`、测试中对 `object.shape` 的访问；本任务只改 core 层，UI 层字段访问在 Task 4/回归阶段处理。为降低风险，建议保留 `shape` 访问路径或在 Object 内提供 `entity` 别名。

## Task 2: Document 父子关系、级联删除与平移同步
- **Status**: `completed`
- **Completion Evidence**:
  - `core/document.h/.cpp` 新增 `children_of`；`add`/`restore`/`update` 校验 Pin 父对象存在且为 Component；`remove` 级联删除 Pin；`move` 自动带上 Component 的 Pin。
  - TR-2.1 通过：`object_model_test.cpp::RemovingComponentCascadesToItsPins`（size -3、revision +1、Pin 查询为 nullptr、children 为空）。
  - TR-2.2 通过：`MovingComponentMovesItsPins`（(11,20)/(9,20)，revision +1）。
  - TR-2.3 通过：`StrayPinIsRejectedWithoutMutatingDocument`（缺失父对象与非 Component 父对象均抛 `std::invalid_argument` 且文档不变）。
- **Priority**: high
- **Depends On**: Task 1
- **Description**:
  - 在 `core/document.h/.cpp` 增加：按 `parent_id` 查询子对象的接口（如 `children_of(ObjectId)`）；级联删除 `remove_with_children(ObjectId)`：删除对象及其所有子对象，产生一次 ChangeSet / revision。
  - `add` / `restore` 时校验：若实体是 Pin，`parent_id` 必须有效且父对象类型为 Component，否则抛 `std::invalid_argument`（不产生部分修改）。
  - 新增批量平移接口 `move_component_with_pins(ObjectId component_id, delta)`：先校验为 Component，取其子 Pin，对 Component 与全部 Pin 应用同一 delta，合并为一次 ChangeSet。
  - `ChangeSet` 的 `updated` 需能包含 Component 与多个 Pin。
  - 保证删除 Component 时不残留游离 Pin；加载时也不允许游离 Pin（Task 4 的 JSON 校验复用此校验）。
- **Acceptance Criteria Addressed**: AC-2, AC-3, AC-4
- **Test Requirements**:
  - `rule` TR-2.1: 添加 Component + 2 Pin，`remove_with_children` 后 size 减 3、revision 加 1，Pin 查询返回 nullptr。
  - `rule` TR-2.2: Component 平移 (10,20)，两个子 Pin 坐标同步更新，revision 加 1。
  - `rule` TR-2.3: 添加 parent_id 无效 / 指向非 Component 的 Pin 均抛异常且文档不变。
- **Notes**: `editor_controller` 的 `delete_selection` 后续需改为对 Component 走级联删除（本轮数据模型先在 core 提供能力，Controller 接线可放入后续 UI 任务，不阻塞本任务验收——本任务验收以 core 测试为准）。现状：已完成，删除经 `Document::remove` 级联移除 Pin。

## Task 3: 连接推导引擎（Connectivity）
- **Status**: `completed`
- **Completion Evidence**:
  - 新增 `core/connectivity.h/.cpp`：`derive_netlist(const Document&, double epsilon)`，容差聚合 → 导线连边 → Junction 中段接入 → 连通分量 → 命名 → 冲突收集；不依赖 Qt。
  - TR-3.1/3.2 通过：`connectivity_test.cpp::SeriesWiresAndJunctionFormSingleNet`（net_1，2 Pin 2 Wire）与 `NetLabelNamesTheNet`（VCC）。
  - TR-3.3 通过：`DisconnectedGroupsProduceSeparateNets`（2 网络、pin 集合不相交）。
  - TR-3.4 通过：`CoincidentWireEndpointsConnectWithoutJunction`（1 网络）。
  - TR-3.5 通过：`ConflictingLabelsAreReportedWithoutThrowing`（`label_conflicts` 非空且不抛异常）。
- **Priority**: high
- **Depends On**: Task 1, Task 2
- **Description**:
  - 新增 `core/connectivity.h/.cpp`，不依赖 Qt。
  - 定义 `Node`（位置 + 关联端点引用）、`Net`（name + pin_ids + wire_ids + junctions + labels）、`Netlist`（`std::vector<Net>` + 冲突信息）。
  - 提供纯函数 `Netlist derive_netlist(const Document&, double epsilon = 0.01)`。
  - 推导步骤：收集 Pin/Wire-endpoint/Junction/NetLabel 端点 → 按 epsilon 聚合为节点 → Wire 连边 → 求连通分量 → 命名（NetLabel 优先，按最小 ID；否则 `net_n`）→ 收集冲突（同一网络多个不同 label 文本）。
  - 输出每个网络的 pins / wires / junction positions / label 文本。
- **Acceptance Criteria Addressed**: AC-5, AC-6, AC-7, AC-8
- **Test Requirements**:
  - `rule` TR-3.1: 两 Pin + 两 Wire + Junction 串联 → 1 个网络，含两 Pin 两 Wire，无标签时名 "net_1"。
  - `rule` TR-3.2: 同拓扑加 NetLabel "VCC" → 网络名 "VCC"。
  - `rule` TR-3.3: 两组不相连拓扑 → 2 网络，pin 集合不相交。
  - `rule` TR-3.4: 两导线端点重合无 Junction → 同一网络。
  - `rule` TR-3.5: 同一网络两个不同 label → 推导结果的冲突列表非空（不抛异常）。
- **Notes**: 容差聚合用简单最近邻或网格分桶；千端点量级 < 100ms 目标以 rubric 验证（见 AC 层，本任务 TR 侧重正确性）。

## Task 4: JSON 持久化升级到 v2
- **Status**: `completed`
- **Completion Evidence**:
  - `core/io/schematic_json.cpp` 升级 `format_version = 2`，读写覆盖 8 种实体与枚举映射；严格校验字段/有限性/ID 唯一/next_id/Pin 父对象；`format_version == 1` 明确报错 "unsupported format version 1"；加载保持临时 Document 原子替换。
  - TR-4.1 通过：`qa/core/schematic_json_v2_test.cpp::RoundTripKeepsAllElectricalEntities`（objects 逐项相等 + netlist 相等 + Component/Pin 字段断言）。
  - TR-4.2 通过：`VersionOneIsRejectedAndCurrentDocumentPreserved`。
  - TR-4.3 通过：`schematic_json_test.cpp::InvalidDocumentsAreRejected`（未知类型、缺字段、重复 ID、非有限数值、游离 Pin、next_id 过小）与 `StrayPinInJsonIsRejected`。
  - 原有 v1 fixture 已在 `qa/core/schematic_json_test.cpp` 更新为 v2。
- **Priority**: high
- **Depends On**: Task 1, Task 2
- **Description**:
  - 升级 `core/io/schematic_json.cpp`：`format_version` 升至 2；序列化/反序列化覆盖全部 8 种实体；Component 序列化 body 图形列表与位姿/属性；Pin 序列化 parent_id。
  - 反序列化严格校验：类型已知、必填字段、数值有限、ID 唯一、next_id 合法、Pin parent_id 有效且指向 Component、无游离 Pin（复用 Task 2 的校验）。
  - 检测到 `format_version == 1` 时抛 `SchematicJsonError`，消息含 "unsupported format version 1" 字样；不做迁移。
  - 保持"先加载到临时 Document，成功后才替换"的原子性。
  - `to_json` 输出中各类型字段命名清晰、可往返。
- **Acceptance Criteria Addressed**: AC-9, AC-10, AC-11
- **Test Requirements**:
  - `rule` TR-4.1: 含全部 5 种新实体的文档 → to_json → from_json → 逐对象 `==` 相等；derive_netlist 结果一致。
  - `rule` TR-4.2: 加载 v1 文本抛异常且当前文档不变。
  - `rule` TR-4.3: 未知类型 / 缺字段 / 重复 ID / 非有限数值 / 游离 Pin / next_id 过小 均抛 `SchematicJsonError`。
- **Notes**: 现有 `schematic_json_test.cpp` 中 v1 的往返测试需要更新为 v2 格式（或拆分出 v2 测试文件）。本任务包含更新现有 v1 测试 fixture 到 v2。

## Task 5: 新增单元测试文件与构建接线
- **Status**: `completed`
- **Completion Evidence**:
  - 新增 `qa/core/object_model_test.cpp`、`qa/core/connectivity_test.cpp`、`qa/core/schematic_json_v2_test.cpp`，已加入 `qa/CMakeLists.txt` 的 `eda_core_tests`。
  - `core/CMakeLists.txt` 已加入 `connectivity.cpp`。
  - TR-5.1 通过：`ctest --preset "Test Debug"` 共发现并执行 46 项测试（原 33 + 新增 13）。
- **Priority**: high
- **Depends On**: Task 1, Task 2, Task 3, Task 4
- **Description**:
  - 新增 `qa/core/object_model_test.cpp`（覆盖 AC-1/2/3/4）、`qa/core/connectivity_test.cpp`（覆盖 AC-5/6/7/8）、`qa/core/schematic_json_v2_test.cpp`（覆盖 AC-9/10/11）。
  - 在 `qa/CMakeLists.txt` 把新测试文件加入 `eda_core_tests` 目标。
  - 确保 `core/CMakeLists.txt` 把 `connectivity.cpp` 加入 `eda_core` 源文件列表。
- **Acceptance Criteria Addressed**: AC-1 ~ AC-11（测试载体）
- **Test Requirements**:
  - `rule` TR-5.1: 新测试文件编译进 `eda_core_tests`，被 `gtest_discover_tests` 发现，ctest 列出对应用例。
- **Notes**: Task 1-4 的 TR 由本任务的测试文件承载；若 Task 1-4 已内联写测试，本任务负责汇总到 CMake 并跑通。

## Task 6: 回归验证与 core 依赖检查
- **Status**: `completed`
- **Completion Evidence**:
  - TR-6.1 通过：`ctest --preset "Test Debug"` → 100% tests passed, 0 failed out of 46。
  - TR-6.2 通过：`core/` 下 grep `#include <Q` 无匹配；`core/CMakeLists.txt` 仅链接 `Eigen3::Eigen` 与 `nlohmann_json::nlohmann_json`。
  - UI 回归修复完成：`renderer.cpp`、`select_action.cpp`、`general_property_panel.cpp`、测试均改为访问 `object.entity`；渲染器对新实体类型安全跳过不绘制。
  - 额外修复：`CMakeLists.txt` 为 MSVC 增加 `/utf-8`，解决无 BOM 中文注释被按本地代码页误读导致的编译失败（此前 `/wd4819` 已暗示该隐患）。
- **Priority**: high
- **Depends On**: Task 5
- **Description**:
  - 全量构建 `cmake --build --preset "Build Debug"`。
  - 运行 `ctest --preset "Test Debug"`，确认现有 33 项 + 新增项全部 0 失败。
  - grep 检查 `core/` 下无 `#include <Q`，确认 `eda_core` 不链接 Qt。
  - 修复回归：现有 `renderer.cpp` / `editor_controller.cpp` 等若因 `Object.shape`→`entity` 改名而编译失败，在此任务修复（保持 UI 行为不变；对新实体类型渲染可先返回不绘制，留待后续 UI 任务）。
- **Acceptance Criteria Addressed**: AC-12, AC-13
- **Test Requirements**:
  - `rule` TR-6.1: `ctest --preset "Test Debug"` 输出 0 failed。
  - `rule` TR-6.2: `core/` 源码 grep `<Q` 无匹配；`core/CMakeLists.txt` 链接库仅 Eigen3 + nlohmann_json。
- **Notes**: 渲染新实体（Component/Pin/Wire 等）的画布绘制不在本轮范围；renderer 对未知/新类型可安全跳过，确保不崩溃。现状：Component/Pin/Wire/Junction/NetLabel 均已渲染。
