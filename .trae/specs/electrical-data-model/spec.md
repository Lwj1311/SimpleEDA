# 元器件与电气连接数据模型 - 产品需求文档

## Overview

- **Summary**: 在现有 `core/` 纯 C++ 模型基础上，扩展出能够表达元器件实例、引脚、导线、连接点、网络标签以及推导网络的电气数据模型，并升级 JSON 持久化格式到 v2。
- **Purpose**: 当前模型只有 Line / Rectangle / Point 三种纯几何对象，无法表达电气语义。本轮先把数据模型与连接推导引擎立住，作为后续放置元器件、布线、网表/ERC/BOM 导出的地基。
- **Target Users**: SimpleEDA 开发者与后续在该模型上构建交互、渲染和导出功能的模块。

## Goals

- 用统一的 `Object` 模型承载电气实体：元器件实例（Component）、引脚（Pin）、导线（Wire）、连接点（Junction）、网络标签（NetLabel），同时保留现有装饰图形（Line / Rectangle / Point）。
- 引脚作为元器件的子对象，随元器件整体平移；元器件拥有位号、值、封装等属性与旋转/镜像位姿。
- 网络（Net）不作为持久化对象，而由连接拓扑实时推导：同一位置重合的端点 + 导线串联 → 连通分量 = 网络；网络名取自网络标签。
- 提供纯 C++ 的连接推导接口，输入 `Document` 输出网络集合，不依赖 Qt/OpenGL。
- JSON 持久化升级到 `format_version = 2`，能往返保存/加载全部新对象与属性；加载 v1 旧文件给出明确错误，不静默兼容。
- 保持 `core/` 不依赖 Qt、OpenGL、Windows API 或 `common_lib`；现有 33 项测试继续通过。

## Non-Goals

> 以下为本轮范围外的条目；括注为当前实现现状。

- 元器件库管理与外部符号引用（现状：已增量实现 `symbol_id` 与 `Component::symbol`，并支持库 JSON 导入导出；符号编辑器仍未实现）。
- 符号编辑器、自动布线、手动布线交互（现状：符号编辑器与自动布线未实现；手动布线已实现 `WIRE_DRAW_ACTION`）。
- ERC 电气规则检查、BOM/网表导出、层次化端口（Port）与总线（Bus）（现状：网表 CSV 导出已实现；ERC、BOM、Port、Bus 仍未实现）。
- 旋转/镜像的画布交互操作（现状：已实现，Ribbon 按钮与 Q/E/H/V 快捷键）。
- 复制粘贴、对齐、Z-order、增量空间索引（现状：均未实现，索引仍为每次变更整树重建/同步）。
- 不保留 JSON v1 读取兼容层（现状：保持，当前格式为 v2）。

## Background & Context

- 第一轮重构已落地：`core/geometry.*`、`core/object.h`（`Shape = variant<Line, Rectangle, Point>`）、`core/document.*`（`map<ObjectId, Object>` + `ChangeSet`）、`core/scene.*`（四叉树索引 + 每次 ChangeSet 整树重建）、`core/selection.*`、`core/commands.*`、`core/io/schematic_json.*`（JSON v1）。
- 现有 `Object` 结构：`{ ObjectId id; Shape shape; Style style; bool visible; bool locked; }`，几何通过 `std::visit` 分派。
- 重构计划（`.trae/documents/simpleeda-architecture-refactor.md`）明确将 Wire/Pin/Symbol、电气连接和网表后置；本轮是该后置项的启动。
- 项目记忆约束：C/C++ 调试用 CodeLLDB；构建配置避免本机硬编码路径。
- 用户已明确允许完全删除/重建现有数据文档结构与数据类型，无需保留旧模型兼容。

## Functional Requirements

### FR-1：统一实体模型
- 将 `Object` 的数据字段从单一 `Shape` 扩展为能同时承载装饰图形与电气实体的 variant。
- 新增电气实体类型：`Component`、`Pin`、`Wire`、`Junction`、`NetLabel`；保留 `Line`、`Rectangle`、`Point`。
- 每个实体都有 `bounds()`、`hit_test()`、`intersects()`、`translate()` 语义，供 Scene 索引与命中测试使用。
- `type_of` / `type_name` 覆盖全部类型，JSON 序列化按类型分派。

### FR-2：元器件实例（Component）
- Component 持有：世界原点 `position`、`rotation`（角度，预留 90° 倍数）、`mirrored`、位号 `reference`、值 `value`、封装 `footprint`、可选厂商型号。
- Component 内嵌其符号装饰图形（body，复用现有几何 Shape 的集合），用于渲染符号外形；这些图形不作为独立 Object。
- Component 不直接持有 Pin 数据；Pin 是独立 Object，通过 `parent_id` 反向引用 Component。
- 移动 Component 时，所有 `parent_id` 指向它的 Pin 必须同步平移（由 Controller/Command 层保证，Document 提供批量变换能力）。

### FR-3：引脚（Pin）
- Pin 持有：`parent_id`（所属 Component）、世界坐标 `position`（连接端点，导线连接处）、`number`（引脚编号，字符串）、`name`（引脚名称）、`electrical_type`（输入/输出/双向/电源/无源/未指定）、`orientation`（朝向，用于渲染）、`length`（引脚长度）。
- Pin 可被独立命中与选中，用于后续布线吸附；但不可脱离 Component 单独存在（删除 Component 必须级联删除其 Pin）。
- Pin 的 `visible`/`locked` 跟随 Component（Controller 层约束），不允许单独锁定隐藏。

### FR-4：导线（Wire）
- Wire 持有：`start`、`end` 两个世界端点坐标，`style`。
- Wire 是独立 Object，可被选中、移动、删除。
- Wire 的两个端点是电气连接推导的输入。

### FR-5：连接点（Junction）
- Junction 持有：世界坐标 `position`。
- Junction 表示两条或多条导线在该点的电气连接（区别于仅视觉交叉不连接）。
- Junction 参与网络推导。

### FR-6：网络标签（NetLabel）
- NetLabel 持有：世界坐标 `position`、`text`（网络名）、`rotation`。
- 同一网络中出现的 NetLabel 决定该网络的名称；多个不同标签落在同一网络属于冲突（推导时记录，供后续 ERC 使用，本轮不报错）。

### FR-7：连接推导（Connectivity / Netlist）
- 提供纯函数接口：输入 `const Document&`，输出网络集合。
- 推导规则：
  1. 收集所有电气端点：Pin 的 `position`、Wire 的 `start`/`end`、Junction 的 `position`、NetLabel 的 `position`。
  2. 按位置聚合，距离在容差 `epsilon`（默认 0.01 mm）内的端点合并为一个节点（Node）。
  3. 每条 Wire 连接其两个端点所在的节点，形成无向图。
  4. 每个连通分量为一个网络（Net）。
  5. 网络命名：若连通分量含 NetLabel，取其文本（多个取按 ID 排序的第一个）；否则自动命名 `net_<n>`（n 从 1 递增，按连通分量中最小 ObjectId 排序）。
- 输出每个网络包含：名称、所属 Pin ID 列表、Wire ID 列表、Junction 位置列表、NetLabel 文本列表。
- 推导结果不写回 Document，每次查询实时计算（或在 Document revision 变化后重算）。

### FR-8：父子关系与级联
- Document 支持按 `parent_id` 查询子对象（至少能查出某 Component 的所有 Pin）。
- 删除 Component 时，必须级联删除其所有 Pin，形成一个 ChangeSet（一次 revision）。
- 不存在游离的 Pin：每个 Pin 必须有有效 `parent_id` 且父对象存在且为 Component；校验在加载与 add 时执行。

### FR-9：JSON 持久化 v2
- 顶层字段：`format`（`simpleeda-schematic`）、`format_version`（`2`）、`next_id`、`objects`。
- 每个 object 含 `id`、`type`、`style`、`visible`、`locked`，以及按类型的几何/电气字段。
- Component 序列化其内嵌 body 图形列表、位号、值、封装、位姿；Pin 序列化 `parent_id` 与引脚字段。
- 严格校验：类型已知、必填字段存在、数值有限、ID 唯一且 `next_id` 大于所有对象 ID、Pin 的 `parent_id` 有效且指向 Component、无游离 Pin。
- 加载 `format_version = 1` 时抛出明确错误（不兼容）；其余非法输入先在临时 Document 完整加载，成功后才替换。
- 往返（save → load → save）保持对象数量、ID、几何与电气字段等价。

### FR-10：不破坏现有能力
- 现有 Line / Rectangle / Point 的绘制、选择、移动、删除、Undo/Redo、JSON 往返行为保持不变。
- `core/` 仍不依赖 Qt/OpenGL/Windows；`eda_core` 目标仍只链接 Eigen 与 nlohmann_json。
- 现有 33 项测试继续通过；新增模型与推导有对应单元测试。

## Non-Functional Requirements

- **NFR-1**: 数据模型为值类型（struct + variant），可拷贝、可比较，便于命令快照与序列化。
- **NFR-2**: 连接推导在百级元器件 / 千级导线规模下响应时间应在可交互范围（目标 < 100 ms，千端点量级）；不强制增量，允许每次重算。
- **NFR-3**: 代码遵循现有风格：`eda::core` 命名空间、强类型 ID、`std::visit` 分派、不暴露可变对象指针、非法输入抛异常且不产生部分修改。
- **NFR-4**: 所有 variant 分派点（bounds / hit_test / intersects / translate / type_of / JSON）必须覆盖全部类型，由编译器 `std::visit` 穷尽性或显式断言保证不遗漏。

## Constraints

- **Technical**: C++20、Qt6、Eigen、nlohmann_json、GTest；`core/` 不得引入 Qt。
- **Business**: 不保留旧模型兼容；允许破坏性格式升级。
- **Dependencies**: 依赖现有 `core/document.*`、`core/object.h`、`core/scene.*`、`core/commands.*`、`core/io/schematic_json.*`；修改这些文件时需保证现有测试通过。

## Assumptions

- 元器件符号图形（body）本轮内联在 Component 中，不引入外部库引用；后续库管理可在不改 Document 对象结构的前提下增加 `symbol_id` 字段。（现状：已由元器件库增量引入 `symbol_id` 与 `Component::symbol`）
- 引脚位置存储为世界坐标，移动 Component 时批量平移 Pin；旋转/镜像的几何换算本轮不在 Controller 实现，但数据模型字段已预留。（现状：旋转/镜像的几何换算与画布交互均已实现）
- 网络推导容差固定为 0.01 mm（可后续配置化）。
- 网络命名冲突（同一网络多个不同标签）本轮只记录不报错，留给 ERC。
- Junction 在视觉上用圆点渲染，但其存在与否不影响"端点重合即连接"的基本规则——即两条导线端点即使没有 Junction，只要位置重合也视为连接；Junction 主要用于区分 T 字交叉是否连接。该规则在推导中统一处理。

## Acceptance Criteria

### AC-1：实体模型编译与类型覆盖
- **Type**: `rule`
- **Given**: `core/` 编译通过
- **When**: 检查 `Object` 实体 variant 与所有 `std::visit` 分派点
- **Then**: variant 包含 Line / Rectangle / Point / Component / Pin / Wire / Junction / NetLabel 共 8 种；`type_of`、`type_name`、`bounds`、`hit_test`、`intersects`、`translate`、JSON 读写均覆盖全部 8 种，无遗漏分支
- **Pass Condition**: 编译无警告性遗漏；单元测试对每种类型调用上述函数均不抛异常且返回合理值
- **Evidence**: 构建日志 + `qa/core/object_model_test.cpp`（新增）

### AC-2：Component 与 Pin 父子关系
- **Type**: `rule`
- **Given**: 一个 Document
- **When**: 添加一个 Component 及其 2 个 Pin，再删除 Component
- **Then**: 2 个 Pin 随 Component 一起被删除，仅产生一次 revision；查询 Component 子对象返回空；不存在游离 Pin
- **Pass Condition**: 删除后 `document.size()` 减少 3，`document.revision()` 增加 1，Pin ID 查询返回 nullptr
- **Evidence**: `qa/core/object_model_test.cpp`

### AC-3：Component 平移同步 Pin
- **Type**: `rule`
- **Given**: Component C 位于原点，含 Pin P1(1,0)、P2(-1,0)
- **When**: 将 C 平移 (10, 20)
- **Then**: P1 世界坐标变为 (11,20)，P2 变为 (9,20)，C 位置变为 (10,20)，且为一次 ChangeSet
- **Pass Condition**: 坐标断言通过；revision 增加 1
- **Evidence**: `qa/core/object_model_test.cpp`

### AC-4：游离 Pin 被拒绝
- **Type**: `rule`
- **Given**: 一个空 Document
- **When**: 尝试添加一个 `parent_id` 指向不存在对象的 Pin，或指向非 Component 对象
- **Then**: 抛出异常，Document 不被修改
- **Pass Condition**: 异常抛出，`document.size()` 仍为 0
- **Evidence**: `qa/core/object_model_test.cpp`

### AC-5：网络推导基础连通
- **Type**: `rule`
- **Given**: Component 含 Pin P1、P2；一条 Wire 从 P1 连到点 X，另一条 Wire 从 X 连到 P2；X 处有 Junction
- **When**: 推导网络
- **Then**: P1、P2 与两条 Wire 属于同一个网络；网络无标签时自动命名 `net_1`
- **Pass Condition**: 网络数量为 1，该网络 pins = {P1,P2}，wires = 两条 wire id
- **Evidence**: `qa/core/connectivity_test.cpp`（新增）

### AC-6：网络标签命名
- **Type**: `rule`
- **Given**: 与 AC-5 相同拓扑，在点 X 处放置 NetLabel 文本 "VCC"
- **When**: 推导网络
- **Then**: 该网络名称为 "VCC"
- **Pass Condition**: 网络名 == "VCC"
- **Evidence**: `qa/core/connectivity_test.cpp`

### AC-7：多网络隔离
- **Type**: `rule`
- **Given**: 两组互不相连的引脚+导线
- **When**: 推导网络
- **Then**: 得到 2 个网络，各自引脚/导线不交叉
- **Pass Condition**: 网络数 == 2，pin 集合互不相交
- **Evidence**: `qa/core/connectivity_test.cpp`

### AC-8：端点重合即连接
- **Type**: `rule`
- **Given**: 两条导线端点位置完全重合（无 Junction）
- **When**: 推导网络
- **Then**: 两条导线属于同一网络
- **Pass Condition**: 网络数 == 1
- **Evidence**: `qa/core/connectivity_test.cpp`

### AC-9：JSON v2 往返
- **Type**: `rule`
- **Given**: 含 Component、Pin、Wire、Junction、NetLabel 各至少一个的 Document
- **When**: 序列化为 JSON v2 字符串再反序列化为新 Document
- **Then**: 两 Document 对象数量、ID、各字段等价；网络推导结果一致
- **Pass Condition**: `objects()` 逐对象 `==` 相等；推导网络集合相等
- **Evidence**: `qa/core/schematic_json_v2_test.cpp`（新增）

### AC-10：v1 文件不兼容且不破坏当前文档
- **Type**: `rule`
- **Given**: 一个已有内容的当前文档 D
- **When**: 尝试加载 `format_version = 1` 的 JSON 文本
- **Then**: 抛出 `SchematicJsonError` 且消息明确；D 保持不变
- **Pass Condition**: 异常抛出；D 的 revision、size、objects 不变
- **Evidence**: `qa/core/schematic_json_v2_test.cpp`

### AC-11：严格校验非法输入
- **Type**: `rule`
- **Given**: 多种非法 JSON v2 文本（未知类型、缺字段、重复 ID、非有限数值、游离 Pin、next_id 小于最大 ID）
- **When**: 调用 `from_json`
- **Then**: 每种均抛出 `SchematicJsonError`
- **Pass Condition**: 全部用例 EXPECT_THROW 通过
- **Evidence**: `qa/core/schematic_json_v2_test.cpp`

### AC-12：现有能力不回归
- **Type**: `rule`
- **Given**: 现有 33 项测试
- **When**: 全量运行 `ctest --preset "Test Debug"`
- **Then**: 全部通过，0 失败
- **Pass Condition**: 33/33 pass（加上新增测试后总数增加且仍 0 失败）
- **Evidence**: ctest 输出

### AC-13：core 不引入 Qt 依赖
- **Type**: `rule`
- **Given**: `eda_core` 构建目标
- **When**: 检查其链接库与头文件包含
- **Then**: `core/` 下无 `#include <Q...>`，不链接 Qt；仅链接 Eigen3 与 nlohmann_json
- **Pass Condition**: 构建配置与源码 grep 无 Qt 引用
- **Evidence**: `core/CMakeLists.txt` + 源码检查

### AC-14：模型可扩展性
- **Type**: `rubric`
- **Dimension**: 数据模型对后续库管理、旋转交互、ERC/网表导出的预留程度
- **Scale**: 1-5
- **Anchors**: 1 = 无法扩展，后续需大改结构；3 = 基本可用但需改字段；5 = 字段与接口预留充分，后续可增量添加
- **Pass Threshold**: >= 4
- **Evidence**: 代码审查：Component 预留 symbol_id 位姿字段，Connectivity 输出结构含冲突信息，Pin 含 electrical_type

## Open Questions

- [ ] Component 的 body 图形是存一个 `std::vector<Shape>` 还是单个 `Shape`？（倾向 vector，支持复杂符号外形）—— 本 spec 采用 vector，实现时确认。
- [ ] NetLabel 的冲突处理是否本轮就需要在推导结果中暴露？（倾向暴露但不报错，供 ERC）—— 本 spec 采用暴露。
- [ ] 网络自动命名前缀与起始编号是否需要可配置？（倾向固定 `net_1` 起步，后续配置化）—— 本 spec 采用固定。
