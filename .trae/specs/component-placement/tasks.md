# 元器件放置任务清单（Tasks）

> 依据 `spec.md`。按顺序执行；每步完成即可编译验证，最后统一跑测试。

## T1 core 位姿变换（`core/object.h`, `core/geometry.cpp`）
- 新增 `transform_local` / `inverse_transform_local` / `transform_orientation` / `transformed_bounds`。
- `component_world_bounds` 应用 position + rotation + mirrored。
- 验证：编译 `eda_core`。

## T2 文档事务（`core/document.h`, `core/document.cpp`）
- `add_component`：校验 → 分配 ID → 设 Pin 父 ID → 批量插入 → 单 revision。
- `transform_component`：全量计算 + 校验后再落库。
- `next_reference`：前缀扫描 + 查重顺延。

## T3 历史命令（`core/commands.h`, `core/commands.cpp`）
- `add_component` Add 命令（撤销走级联删除）。
- `transform_component` 快照覆盖 Component + Pins。

## T4 选择模型（`include/selection_mask.h`, `dialogs/select_filter_panel.*`）
- Mask 增加 component/pin，筛选器增加两个复选框。

## T5 控制器（`schematic/editor_controller.*`）
- `place_component` / `transform_component` / `rotate_selected_component`。
- `hit_test` 两趟扫描（Pin 优先）。
- `move_selected` Pin → 父 Component。
- `select_rectangle` / `select_all` 级联选中 Pin。
- `type_allowed` 补全类型分支。

## T6 内置库（新增 `schematic/component_library.h`）
- R / C / U 三个模板，body 与 Pin 本地偏移自洽（引脚线端点接本体边缘）。

## T7 放置工具（新增 `schematic/interactions/place_component_action.{h,cpp}`）
- 幽灵预览、网格/引脚吸附、R/M、Esc/右键延迟退出、连续放置。

## T8 工具注册（`schematic/tool_manager.*`）
- `place_actions()` + `activate_place()`，加入互斥 QActionGroup。

## T9 渲染（`view/renderer.*`）
- Component body 变换绘制；Pin 短线 + 端点。

## T10 Ribbon（`schematic/mainwindow.*`）
- 新增 Place 页签与 `create_place_panel()`。

## T11 属性面板（`dialogs/general_property_panel.*`）
- Component 字段组：位号/值/封装/旋转/镜像/引脚数。

## T12 构建与测试
- 更新 `schematic/CMakeLists.txt`、`qa/CMakeLists.txt`。
- 新增 `qa/core/component_test.cpp`；扩展 `qa/editor_controller_test.cpp`。
- 执行：`cmake --build --preset "Build Debug"`，`ctest --preset "Test Debug"`，要求 48 + 新增全部通过。
- **Status**: `completed`（本阶段结束时 66/66 通过）

## T13 元器件库 Dock 与拖拽放置
- 新增 `schematic/component_library.h`（R/C/U 模板 + MIME 工具）。
- 新增 `dialogs/component_library_panel.{h,cpp}`：搜索、分类、缩略图、单击装载、拖拽启动。
- `view/canvas.*` 接入 `dragEnter/dragMove/drop`；`tool_manager.*` 增加 `place_component_at`。
- 新增 `qa/view/canvas_drag_test.cpp`、`qa/dialogs/component_library_panel_test.cpp`。
- **Status**: `completed`

## T14 交互缺口补测
- `component_library_panel`：单击条目装载正确模板（`itemClicked` → `activate_place`）、分类条目不触发装载。
- `component_library_panel`：拖动手势阈值检测（`eventFilter` → `start_drag`），`start_drag` 改为 `protected virtual` 作为 mock 接缝，生产行为不变。
- 新增 `qa/dialogs/general_property_panel_test.cpp`：字段展示、文本编辑写回、位号空/重复拒绝、旋转与镜像经 `transform_component` 同步 Pin 且可撤销。
- `qa/CMakeLists.txt`：`eda_view_tests` 纳入 `dialogs/general_property_panel.cpp` 与新测试文件。
- **Status**: `completed`（`ctest --preset "Test Debug"` → 74/74 通过）

## T15 选择与视图交互补测
- 新增 `qa/dialogs/select_filter_panel_test.cpp`：默认全选不发光、单项取消同步「所有项目」、总开关驱动全部类型且只发一次、筛选掩码实时裁剪控制器选择集。
- 新增 `qa/view/view_manager_test.cpp`：`reset_view` 居中与默认缩放、屏幕/世界坐标互逆、平移只改 offset、`zoom_at` 保持光标下世界点不动、缩放钳制到 0.1~100。
- 新增 `qa/select_action_test.cpp`：点击选中、空白点击清空、Ctrl 点击切换、小位移框选视为空白、拖动器件与引脚同步、拖动 Pin 重定向到父器件、框选只命中相交器件、框选/拖动预览、Ctrl+A/Delete/Esc 快捷键。
- `qa/CMakeLists.txt`：`eda_view_tests` 纳入 `select_filter_panel.cpp` 与两个新测试文件；`eda_editor_tests` 纳入 `select_action_test.cpp`。
- **Status**: `completed`（`ctest --preset "Test Debug"` → 92/92 通过）
