# SimpleEDA 重构变更摘要

> 状态：本文记录第一轮重构。后续增量（电气实体、布线、元器件放置、绘制工具、吸附体系等）已完成，功能现状见第 6、7 节及 `.trae/specs/` 各规格中的现状注记。

## 1. 重构目标

原实现中 `VIEW_ITEM` 同时承担几何、样式、选择状态、Qt 属性、渲染和 Windows UUID，文档与场景所有权混杂，移动和属性修改不会同步索引，保存与撤销为空。本次重构不保留旧数据模型兼容层，重建为「纯 C++ 模型 + Qt 编辑协调层 + 只读渲染」三层结构。

第一轮交付范围：Line / Rectangle / Point 的新建、绘制、选择、移动、删除、属性编辑、Undo/Redo，以及 JSON 保存与打开。

## 2. 分层与职责

### 2.1 核心层 `core/`（纯 C++）

不依赖 Qt、OpenGL、Windows API 或 `common_lib`，仅依赖 Eigen 与 nlohmann_json。

| 文件 | 职责 |
| --- | --- |
| `core/geometry.h/.cpp` | `Point2` / `Vector2` 基于 Eigen，世界坐标统一 double + mm；`Rect2`、`make_rect`、`bounds`、`hit_test`、`intersects`、`translated` |
| `core/object.h` | 强类型 `ObjectId`（uint64，0 无效）；`Line` / `Rectangle` / `Point` 值对象；`Shape = std::variant<...>`；通用 `Style`（线条色、填充色、线宽）；`visible` / `locked`；`type_of` / `type_name`（现状：已扩展为含 Component/Pin/Wire/Junction/NetLabel 等 12 种实体的 `Entity`） |
| `core/document.h/.cpp` | `std::map<ObjectId, Object>` 唯一拥有对象；持久化 `next_id`；`add` / `restore` / `remove` / `update` / `move` 均返回 `ChangeSet{revision, added, removed, updated}`；批量操作只产生一次 revision；不暴露可变指针；非有限数值与非法操作抛异常且不产生部分修改 |
| `core/scene.h/.cpp` | 仅索引 `ObjectId` 与包围盒，不拥有对象；`rebuild` 整树重建，`apply_change` 同步；四叉树带最大深度与最小节点尺寸，支持跨节点/根外对象与查询排序去重 |
| `core/selection.h/.cpp` | 只保存有序 `ObjectId`；`add` / `remove` / `contains` / `clear` / `prune` |
| `core/commands.h/.cpp` | `CommandHistory` 执行/撤销双栈；Add / Delete / Move / Update 保存前后快照；批量操作合并为一条历史；执行新命令清空 redo |
| `core/io/schematic_json.h/.cpp` | JSON 读写：`format`、`format_version`、`next_id`、`objects`；严格校验类型、必填字段、有限数值、重复 ID、未知版本；先加载到临时 `Document`，成功后才替换当前文档（第一轮为 v1，现为 v2） |

### 2.2 应用层

新增 `schematic/editor_controller.{h,cpp}` 作为唯一写入口，组合 Document、Scene、Selection、CommandHistory：

```text
MainWindow / ToolController / 属性面板
        → EditorController
        → CommandHistory
        → Document
```

- 提交后由 Controller 同步 Scene 索引与 Selection 裁剪，并发出 `document_changed` / `selection_changed` / `history_changed` / `file_changed` / `dirty_changed`。
- 统一管理当前文件路径与 dirty 状态；新建/打开会重建索引、清空选择与历史。
- 对外接口：`add_line` / `add_rectangle` / `add_point` / `update_object` / `delete_selection` / `move_selected` / `undo` / `redo` / `hit_test` / `select_*` / `set_filter`。

### 2.3 交互层

- `TOOL_MANAGER` 单例改为由 MainWindow 持有的 `ToolController`，用 `QActionGroup` 互斥管理 Select、Wire、NetLabel、7 种绘制工具与元器件放置（后续增量）。
- 绘制与拖动预览只存在于 Tool 内部（`PREVIEW_PRIMITIVE`），第二次点击或松开鼠标才提交命令；Esc 取消不修改文档、不产生历史。
- 选择工具支持单选、Ctrl 加选、框选、Ctrl+A、Delete，以及多选整体拖动。

### 2.4 视图层

- `CANVAS_SHOW` 只转发输入、维护视图变换并调用渲染；中键平移，滚轮以光标为中心缩放，初始视图使用画布实际尺寸。
- `RENDERER` 根据 Scene 查询 ID，再从只读 Document 取对象并用 `std::visit` 绘制，选择高亮由 Selection 判断，不写回对象。
- 移除逐帧、逐图元的 Info 日志。
- `VIEW_MANAGER` 改用 Eigen 视图矩阵，世界坐标统一毫米，删除旧的 internal/mm 双向换算。
- `SCHEMATIC_GRID` 改为与吸附网格对齐的点阵（后续增量：间距取配置网格的整数倍）。

## 3. 数据格式（第一轮 JSON v1；当前为 v2）

> 现状：JSON 已升级为 v2，覆盖 Component/Pin/Wire/Junction/NetLabel 等全部实体，见 `.trae/specs/electrical-data-model/spec.md`。

```json
{
  "format": "SimpleEDA",
  "format_version": 1,
  "next_id": 4,
  "objects": [
    { "id": 1, "type": "line", "style": { ... }, "visible": true, "locked": false, "geometry": { ... } },
    { "id": 2, "type": "rectangle", ... },
    { "id": 3, "type": "point", ... }
  ]
}
```

加载失败（非法 JSON、重复 ID、非有限数值、未知版本等）不会破坏当前文档。

## 4. 文件变更

### 新增

- `core/CMakeLists.txt`、`core/geometry.*`、`core/object.h`、`core/document.*`、`core/scene.*`、`core/selection.*`、`core/commands.*`、`core/io/schematic_json.*`
- `schematic/editor_controller.*`
- `qa/core/document_test.cpp`、`qa/editor_controller_test.cpp`

### 改造

- `CMakeLists.txt`、`core`/`qa`/`schematic` 的构建配置、`CMakePresets.json`、`vcpkg.json`
- `schematic/mainwindow.*`、`tool_manager.*`、`interactions/*`
- `view/canvas.*`、`renderer.*`、`view_manager.*`、`schematic_grid.*`
- `dialogs/general_property_panel.*`、`select_filter_panel.*`、`viewport_property_panel.cpp`
- `common/actions/actions_manager.*`（新增 Save As，Undo/Redo 状态联动）
- `common/log/log_manager.*`（`MATRIX3D` 改为 `Eigen::Matrix3d`）
- `include/selection_mask.h`、`include/viewport_state_data.h`
- `schematic/status_bar_manager.*`

### 删除（31 个文件）

- `schematic/items/` 全部旧图元体系（Line/Rect/Wire/Symbol/Pin/Text/Arc/Point 及基类、样式头）
- `schematic/schematic_context.*`
- `view/schematic_scene.*`、`view/selection_manager.*`、`view/units.h`
- `include/core/core_basic_types.h`、`include/core/eda_defs.h`
- 依赖旧模型的测试：`qa/items_tests/view_item_test.cpp`、`qa/geom_tests/*`

### 规模

已跟踪文件差异约 **+1357 / −7612** 行；`core/`、`editor_controller` 等新文件尚未纳入版本库，实际新增更多（现状：均已纳入版本库）。

## 5. 构建与依赖变更

- 根 CMake 引入标准 `include(CTest)`，测试由 `BUILD_TESTING` 控制，删除 `QA_TESTS` 开关。
- 仅支持 Qt6，移除本机硬编码的 uic/moc/rcc 绝对路径与 Qt5 回退。
- 新增静态库 `eda_core`，只链接 `Eigen3::Eigen` 与 `nlohmann_json::nlohmann_json`；主程序链接 `eda_core`，核心不反向依赖 UI。
- `CMakePresets.json` 改用 `$env{VCPKG_ROOT}`，移除本机 Qt 路径、代理与 vcpkg 绝对路径，提供 VS2022 / Ninja 的 configure、build、test presets。
- `vcpkg.json` 增加 `gtest`。
- `qa/CMakeLists.txt` 重组为 `eda_core_tests`、`eda_editor_tests`、`common_tests`，使用 `find_package(GTest CONFIG REQUIRED)` 与 `gtest_discover_tests`。
- 移除空实现工具与对应 Ribbon 按钮，避免保留不可用功能。

## 6. 验证状态

已完成：

- Ninja Debug 全量构建通过（含 `eda_core`）。
- vcpkg `gtest` 已安装，测试目标已配置并通过 `ctest --preset "Test Debug"` 运行：当前 **92/92 通过**。
- 核心与 UI 测试已覆盖 Document、Scene、CommandHistory、JSON v1/v2、EditorController、选择工具、绘制工具、画布拖放、属性面板与元器件库面板。
- 程序启动冒烟检查通过。

未完成：

- 计划中的端到端人工验收路径（新建 → 绘制 → 选择/移动 → 属性修改 → Ctrl+A → 删除 → 连续撤销/重做 → 另存 → 重新打开 → 再次移动与保存）尚未留下执行记录。
- 后续功能仍未实现：ERC/BOM、Text/Port/Bus、复制粘贴、对齐、多文档、Z-order、现代 OpenGL、增量空间索引、符号编辑器。

## 7. 后续建议

1. 按端到端路径做一次人工验收，重点核对 ID 稳定性、索引同步、选择裁剪与 JSON v2 往返。
2. 补齐编辑效率类功能：复制粘贴、对齐、Z-order、多文档。
3. 电气能力增量：ERC 规则检查、BOM 导出、Port/Bus 与 Text 实体。
4. 架构优化：现代 OpenGL 渲染管线、增量空间索引。
