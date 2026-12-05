# SimpleEDA 整体重构实施计划

## Context

当前项目已串联 Qt Ribbon、OpenGL 画布、图元、工具交互和四叉树，但 `VIEW_ITEM` 同时承担几何、样式、选择状态、Qt 属性、渲染和 Windows UUID，文档与场景所有权混杂。移动和属性修改不会同步索引，文件与撤销功能为空，Delete/Ctrl+A 未形成真实操作，大量电气图元只有占位实现。

本次不保留旧数据模型兼容层。保留 Qt6、SARibbon、OpenGL 画布、网格、视图变换和可复用几何算法，重建文档、对象、场景、选择、命令和持久化。第一轮交付可编译、可运行、可测试的新框架，并打通基础编辑闭环，而不是继续增加空工具。

## 目标与第一轮范围

第一轮完成：

- Line、Rectangle、Point 三类纯数据对象。
- 新建、打开、保存、另存，JSON 格式版本为 1。
- 绘制预览、单选、Ctrl 加选、框选、Ctrl+A、Delete、多选移动。
- 添加、删除、移动、属性更新的 Undo/Redo。
- 选择高亮、属性编辑、场景索引同步和 dirty 状态。
- 无 Qt 的核心单元测试，以及现有配置/Action 测试迁移。

明确后置：Wire/Pin/Symbol/Text/Arc、电气连接和网表、旋转缩放、复制粘贴、多文档、Z-order、增量空间索引、现代 OpenGL。未完成的 Ribbon 工具移除或禁用，不保留空实现。

> 现状（后续增量）：Wire/Pin/Symbol/Arc、电气连接与网表、旋转/镜像/平移、正交走线、统一吸附体系与设置持久化、元器件库导入导出均已实现；仍未实现的是 Text、复制粘贴、多文档、Z-order、增量空间索引、现代 OpenGL。

## 目标架构

### 1. Core：纯 C++ 模型

新建顶层 `core/`，不依赖 Qt、OpenGL、Windows API 或 `common_lib`。

- `geometry.*`：基于 Eigen 的 `Point2`、`Vector2`、`Rect2`、视图矩阵类型，以及包围盒、命中、相交和平移算法。文档/世界坐标统一使用 double + mm，屏幕坐标才使用像素，移除散落的 internal/mm 转换。
- `object.h`：采用值对象和 `std::variant<Line, Rectangle, Point>`，不延续 `VIEW_ITEM` 继承体系。
- `ObjectId` 为强类型 64 位 ID，0 表示无效；`Object` 包含 ID、variant 数据、通用样式、visible/locked。选择和高亮状态不写回对象。
- 几何、渲染、序列化和属性访问通过 `std::visit` 或自由函数完成。新增类型时编译器能迫使相关分派补全，避免再次出现大量空虚函数。
- `document.*`：通过 `std::map<ObjectId, Object>` 唯一拥有对象，分配并持久化 `next_id`。不暴露可变对象指针；创建、恢复、删除、更新和批量操作返回 `ChangeSet{revision, added, removed, updated}`。Undo 删除时使用原 ID，ID 不重复利用。
- `scene.*`：只索引 ObjectId 和包围盒，不拥有对象。每个已提交的 ChangeSet 后整树重建，查询结果去重；四叉树增加最大深度和最小节点尺寸。首轮有意以整树重建换取正确性，绘制/拖动预览不触发索引重建。
- `selection.*`：只保存有序 ObjectId，负责清空、追加、全选和删除后的选择裁剪。
- `commands.*`：`CommandHistory` 管理执行/撤销两个栈；Add/Delete/Move/Update 保存前后快照。多选移动和批量删除各形成一条命令；执行新命令清空 redo。
- `io/schematic_json.*`：读写 `format`、`format_version`、`next_id` 和 `objects`。校验类型、必填字段、有限数值、重复 ID 和版本；先在临时 Document 完整加载，成功后才替换当前文档。

### 2. Application：Qt 编辑协调层

新增 `schematic/editor_controller.*`，作为唯一写入口，组合 Document、Scene、Selection 和 CommandHistory：

`MainWindow/ToolController/属性面板 → EditorController → CommandHistory → Document`

Controller 将返回的 ChangeSet 同步到 Scene 和 Selection，再发出 Qt 信号驱动 Canvas、属性面板及 Undo/Redo 状态。它还管理当前文件路径和 dirty 状态；新建/打开会重建 Scene、清空 Selection 和 History。

`SCHEMATIC_CONTEXT` 不再作为全局服务容器，完成引用迁移后删除。MainWindow 只负责对象组装、文件对话框和错误提示。

### 3. Interaction：每窗口独立工具状态

- 将 `TOOL_MANAGER` 改为由 MainWindow 持有的 `ToolController`，移除 `instance()` 和 Action 内的全局单例访问。
- Canvas 只转发输入事件；启动时默认激活 SelectTool。
- 绘制中预览只存在 Tool 内，第二次点击完成后才执行 AddCommand。
- 拖动期间只显示临时几何预览，松开时提交一条 MoveCommand；Esc 恢复原状态，不产生文档修改或历史。
- Delete、Ctrl+A、框选和属性修改全部通过 ObjectId 调用 Controller。

### 4. View：只读渲染

保留 QOpenGLWidget、网格、视图变换和现有基础 OpenGL 绘制算法。Renderer 根据 Scene 查询 ID，再从只读 Document 获取对象并访问 variant 绘制；选择高亮通过 Selection 判断。

移除逐帧、逐图元 Info 日志。视图初始化和重置使用实际 Canvas 尺寸，而不是主屏幕尺寸。属性编辑完成后统一执行 UpdateCommand、同步索引并刷新画布。

## 目录与旧代码处理

新增核心文件：

- `core/CMakeLists.txt`
- `core/geometry.{h,cpp}`
- `core/object.h`
- `core/document.{h,cpp}`
- `core/scene.{h,cpp}`
- `core/selection.{h,cpp}`
- `core/commands.{h,cpp}`
- `core/io/schematic_json.{h,cpp}`
- `schematic/editor_controller.{h,cpp}`

改造：

- `schematic/main.cpp`、`mainwindow.*`、`tool_manager.*`、`interactions/*`
- `view/canvas.*`、`view_manager.*`、`renderer.*`、`schematic_grid.*`
- `dialogs/general_property_panel.*`、`select_filter_panel.*`
- `common/actions/actions_manager.*` 增加 Save As 及 Undo/Redo 状态支持
- 根、`common`、`schematic`、`qa` 的 CMake 配置及 `CMakePresets.json`、`vcpkg.json`

删除或替换：

- 提取 Line/Rectangle/Point 几何与纯样式定义后，删除 `schematic/items/` 旧对象体系。
- 用新 Scene/Selection 替换 `view/schematic_scene.*`、`view/selection_manager.*`。
- 全部调用迁移后删除 `schematic_context.*`、旧 `include/core/*` 和仅服务旧模型的类型。
- `property_entry.h` 只保留在 UI 层，回调捕获 ObjectId 和 Controller，不再捕获图元 `this`。
- 删除引用已不存在 `geometry/geometry.h` 的旧测试，不用兼容头维持其编译。

## CMake 与测试组织

- 新建静态目标 `eda_core`，只依赖 Eigen3 和 nlohmann_json，供主程序及核心测试共同链接。
- `SimpleEDA` 保留 Qt、OpenGL、SARibbon、common_lib 等 UI 依赖；core 不反向依赖 UI。
- 使用顶层 `include(CTest)` 和标准 `BUILD_TESTING`，测试默认开启；通过 vcpkg 提供 GTest，使用 `find_package(GTest CONFIG REQUIRED)` 与 `gtest_discover_tests`。
- QA 重组为无 Qt 的 `eda_core_tests` 和保留现有 Qt 配置/Action 行为的 `common_tests`，删除旧 `view_item_test`。
- Presets 使用 `$env{VCPKG_ROOT}` 等环境变量，移除本机 Qt 工具、代理和 vcpkg 绝对路径；不再手工导入本机 GTest 库。

## 实施顺序

1. **构建骨架**：建立 `eda_core`、CTest 和新测试目标，先证明干净构建目录可配置、编译并发现测试。
2. **模型与索引**：实现 Geometry、Object、Document、Scene、Selection，完成核心测试后再接入 UI。
3. **编辑服务**：实现 CommandHistory、JSON、EditorController，验证完整增删移改和文件往返。
4. **Qt 垂直切换**：改造 Renderer、Canvas、ToolController、MainWindow 和面板；所有引用切换后删除旧模型，避免长期维护两套数据。
5. **端到端验收**：运行程序和全部测试，确认已有 Line/Rectangle/Point 功能不低于当前有效能力。

## 验证

核心测试至少覆盖：

- ID 唯一且在 Undo/Redo、保存/加载后稳定；删除恢复不重复。
- Document 批量操作只产生一个 ChangeSet，不暴露可绕过同步的可变引用。
- 移动后旧位置不可命中、新位置可命中；删除后索引和选择同步移除。
- 重叠点、跨节点对象、根边界外对象、查询去重、最大分裂深度。
- Add/Delete/Move/Update 的 Undo/Redo；批量操作只占一条历史；新命令清空 redo。
- 取消绘制和拖动不修改文档、不产生历史。
- JSON 往返保持数量、类型、ID、几何和样式；非法 JSON、重复 ID、非有限数值及未知版本报错；失败打开不破坏当前文档。
- Ctrl+A、类型过滤、Delete 后选择裁剪；两个 Controller 的文档、历史和工具状态互不影响。

端到端路径：启动 → 新建 → 画线/矩形/点 → 单选/框选/移动 → 修改线宽或端点 → Ctrl+A → Delete → 连续 Undo/Redo → 另存 → 新建 → 重新打开 → 核对对象与 ID → 移动已加载对象并验证新位置选择 → 再次保存和打开。
