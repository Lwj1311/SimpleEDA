# 元器件放置实现规格（Spec）

> 依据：`.trae/specs/component-placement/design.md`。本文件把设计稿收敛为可直接执行的决定项，不再重复设计论证。

## 1. 已确认的决策

| 决策 | 取值 |
|---|---|
| 连续放置 | **默认开启**：左键放置成功后保持 FOLLOWING，可继续点击放置；Esc / 右键 / 切回 Select 退出 |
| 命中优先级 | **Pin 优先于 Component**；Pin 不独立拖动，拖动 Pin 重定向为拖动其所属 Component |
| 数据来源 | **内置示例数据**（R / C / U 三个模板）；库文件导入导出与元器件库 Dock 已在后续增量实现 |
| 网格 | 默认 1.27 mm（50 mil，可在 View 面板配置），吸附优先级：引脚/对象锚点 > 画布网格 > 自由坐标 |
| 事务 | 一次放置 = 一次 `ChangeSet` / 一次 revision / 一步撤销 |
| 旋转方向 | `R` 顺时针 90°，循环 0/90/180/270；`M` 水平镜像与旋转正交组合 |

## 2. 涉及文件与改动

### 2.1 core（数据与事务）

**`core/object.h` / `core/geometry.cpp`：新增位姿变换自由函数**

```cpp
Vector2 transform_local(const Vector2& local, double rotation, bool mirrored) noexcept;
Vector2 inverse_transform_local(const Vector2& world_offset, double rotation, bool mirrored) noexcept;
PinOrientation transform_orientation(PinOrientation o, double rotation, bool mirrored) noexcept;
Rect2 transformed_bounds(const Shape& local, const Point2& origin, double rotation, bool mirrored) noexcept;
```

- 90° 整数倍使用精确整数旋转（`Right→Up→Left→Down`），非整数倍回退到 cos/sin，避免累积浮点误差。
- `component_world_bounds` 改为应用旋转/镜像（现有对象 rotation=0 时结果不变）。

**`core/document.h` / `core/document.cpp`**

```cpp
ChangeSet add_component(Component component, std::vector<Pin> pins);
ChangeSet transform_component(ObjectId id, double rotation, bool mirrored);
[[nodiscard]] std::string next_reference(std::string_view prefix) const;
```

- `add_component`：先校验 Component 与全部 Pin（Pin 的 `parent_id` 由本函数赋值为新 Component ID），再一次性插入；ID 空间不足抛 `std::overflow_error`，校验失败抛 `std::invalid_argument`，失败时文档与 revision 均不变；`ChangeSet.added` 顺序为「Component 在前，Pin 随后」。
- `transform_component`：先由旧位姿求 Pin 局部偏移，再按新位姿重算世界坐标与 `PinOrientation`；任一新状态非有限则整体抛异常且不落库；位姿未变化返回空 `ChangeSet`。
- `next_reference(prefix)`：扫全文档 Component，解析 `prefix + 数字` 的最大后缀 +1，并与现有位号查重顺延。

**`core/commands.h` / `core/commands.cpp`**

```cpp
ChangeSet add_component(Document&, Component, std::vector<Pin>);
ChangeSet transform_component(Document&, ObjectId, double rotation, bool mirrored);
```

- `add_component` 记一条 Add 命令；撤销走 `document.remove(Component ID)` 级联删除其 Pin。
- `transform_component` 的 before/after 快照必须包含 Component 及其全部 Pin（`expand_with_children`）。

### 2.2 选择与命中

**`include/selection_mask.h`**：新增 `bool component = true; bool pin = true;`

**`dialogs/select_filter_panel.*`**：筛选器增加「器件」「引脚」复选框，`update_mask()` 同步。

**`schematic/editor_controller.*`**

```cpp
ObjectId place_component(const Component&, const std::vector<Pin>&);
void transform_component(ObjectId id, double rotation, bool mirrored);
void rotate_selected_component(int quarter_turns);
```

- `place_component` 走 `CommandHistory::add_component` 并 `publish_change`，返回新 Component ID。
- `hit_test`：先在所有候选中查找 Pin，命中即返回；否则按现有逆序返回其他对象。
- `move_selected`：选中集合中的 Pin 替换为其 `parent_id`，去重后再移动；父对象 locked 时跳过。
- `select_rectangle` / `select_all`：命中 Component 时通过 `expand_with_children` 一并选中其 Pin。
- `type_allowed` 补全 `Component` / `Pin` 分支（Wire/Junction/NetLabel 默认允许）。

### 2.3 内置库与放置工具

**新增 `schematic/component_library.h`**（header-only）

```cpp
struct COMPONENT_TEMPLATE {
    QString name;
    QString category;
    QString reference_prefix;
    eda::core::Component prototype;   // body 为本地坐标
    std::vector<eda::core::Pin> pins; // position 为本地偏移，parent_id 为空
};
const std::vector<COMPONENT_TEMPLATE>& builtin_component_templates();
```

三个模板：`电阻 R`（矩形本体 + 2 Pin）、`电容 C`（双极板 + 2 Pin）、`芯片 U`（矩形本体 + 3 Pin）。

**新增 `schematic/interactions/place_component_action.{h,cpp}`**

- 状态：`FOLLOWING`（鼠标已进入画布）/ 未进入时无预览。
- `on_mouse_move` 记录光标并 `refresh()`；`on_mouse_press` 左键放置、右键退出；`on_mouse_release` 空实现。
- `on_key_press`：`R` 顺时针 90°，`M` 镜像，`Esc` 退出（`accept()`）。
- 放置：`Component.position = snapped(cursor)`，`rotation = quarters * 90`，`reference = document.next_reference(prefix)`；Pin 世界坐标由模板本地偏移变换得到；调用 `editor.place_component`，成功后 `select_only(新 ID)` 并保持本工具（连续放置）。
- 退出：因 `set_current_action` 会销毁当前 action，Esc/右键使用 `QTimer::singleShot(0, &owner, [&owner]{ owner.activate_select(); })` 延迟切换，避免自毁。
- `preview()`：幽灵 Component + 各 Pin，描边 `0xFF2FA8A0`、线宽 0.15。
- 吸附：对每个 Pin 计算「使该 Pin 落在网格点」的原点候选，若位移 ≤ 0.6×当前网格（默认 1.27 mm）则采用；否则原点取整到当前网格；再否则自由坐标（Alt）。

**`schematic/tool_manager.*`**

```cpp
const QList<QAction*>& place_actions() const;
void activate_place(std::size_t index);
```

三个可选中动作加入同一互斥 `QActionGroup`，触发即装载对应模板。

### 2.4 视图与界面

**`view/renderer.*`**：`draw_shape` 增加 Component（遍历 body，按 position/rotation/mirrored 变换后绘制）与 Pin（沿 orientation 画 length 长短线 + 端点圆点）。

**`schematic/mainwindow.*`**：Ribbon 新增 `Place` 页签与 `create_place_panel()`，三个大按钮来自 `m_tools.place_actions()`。

**`dialogs/general_property_panel.*`**：单选 Component 时显示「位号 / 值 / 封装 / 旋转（0/90/180/270）/ 镜像 / 引脚数」；位号非空且唯一才提交；旋转与镜像通过 `EditorController::transform_component` 提交（Pin 同步）。

### 2.5 构建与测试

- `schematic/CMakeLists.txt`：`TOOL_MANAGER_SRC` 增加 `interactions/place_component_action.cpp`。
- `qa/CMakeLists.txt`：`eda_core_tests` 增加 `core/component_test.cpp`；`eda_editor_tests` 增加 `../schematic/interactions/place_component_action.cpp`。
- `qa/core/component_test.cpp`：原子写入、Pin 父 ID、单 revision、旋转 4 次回原、镜像、非法位姿回滚、`next_reference`。
- `qa/editor_controller_test.cpp`：放置后 size+3 / revision+1 / 撤销整体移除；Pin 优先命中；拖 Pin 移动父器件；Esc 退出不改 revision；网格吸附。
- `qa/view/canvas_drag_test.cpp`：拖放进入/移动的接受规则、落点世界坐标换算（含 Y 轴翻转）、模板下标路由、非法载荷拒绝。
- `qa/dialogs/component_library_panel_test.cpp`：分类与条目、搜索过滤、信息条、单击装载、拖动手势阈值。
- `qa/dialogs/general_property_panel_test.cpp`：器件字段展示、文本编辑写回、位号空/重复拒绝、旋转/镜像同步 Pin 与撤销。

## 3. 验收标准

沿用 `design.md` 的 AC-P1 ~ AC-P6 与 AC-P7/AC-P8（可感知性、视觉一致性）。本轮额外要求：

- **AC-N1**：`R` 放置工具后连续左键两次，文档新增 6 个对象、2 个器件（位号 R1、R2），工具仍为放置态。
- **AC-N2**：放置后 `Document::children_of(component)` 数量等于模板引脚数，且每个 Pin 的 `parent_id` 正确。
- **AC-N3**：既有 48 个测试保持通过，新增测试全部通过（当前 92/92）。

## 4. 明确不做
- 符号编辑器（仍未实现）。
- 元器件库的库版本管理与用户自定义分类（仍未实现）。

### 后续增量（均已实现）
- 库文件（JSON）导入导出：`schematic/component_library.cpp` + 元器件库 Dock 的导入/导出按钮。
- 元器件库 Dock 与拖拽放置：`dialogs/component_library_panel.*` + Canvas 拖放 + `ToolController::place_component_at`。
- 导线绘制、网络标签编辑：见 `.trae/specs/wire-drawing/` 与其后续增量。
