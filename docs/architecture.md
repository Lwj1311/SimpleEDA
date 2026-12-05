# 架构说明

## 1. 设计目标

- **分层清晰**：核心数据模型不依赖 Qt，可在无界面环境下测试与复用。
- **单一事实来源**：所有几何、电气与视图配置都有唯一归属，避免重复常量。
- **事务式编辑**：每次用户操作产生一个 `ChangeSet`、一次 revision、一步撤销。
- **可测试**：核心逻辑与交互逻辑均可在 gtest 中驱动。

## 2. 分层结构

```text
┌──────────────────────────────────────────────┐
│ schematic/   应用层：MainWindow、ADS 布局、工具 │
├──────────────────────────────────────────────┤
│ view/        Canvas、Renderer、Grid、View     │
│ dialogs/     属性面板、网表、元器件库          │
├──────────────────────────────────────────────┤
│ common/      配置、日志、动作、图标资源        │
├──────────────────────────────────────────────┤
│ core/        几何、对象模型、文档、场景、命令  │
└──────────────────────────────────────────────┘
```

依赖方向自上而下：`schematic` / `view` / `dialogs` → `common` → `core`。`core` 不包含任何 Qt 头文件。

## 3. 核心数据模型（core）

| 模块 | 职责 |
| --- | --- |
| `object.h` | `ObjectId`、`Object`、`Entity`、`Style`、各实体结构 |
| `geometry.h` | `Point2` / `Vector2`（Eigen）、`Rect2` 与几何工具 |
| `document.h/.cpp` | 对象增删改查、ID 分配、级联删除、包围盒、序列化入口 |
| `scene.h/.cpp` | 空间索引与命中测试、按包围盒查询 |
| `commands.h/.cpp` | `ChangeSet`、`CommandHistory`、组合命令 |
| `connectivity.*` | 网表推导与连接点规划 |
| `bom.*` / `erc.*` | BOM 分组推导与 CSV 生成、基础 ERC 规则检查 |
| `io/schematic_json.*` | JSON v2 读写与严格校验 |

### 3.1 实体类型

`Entity` 为 `std::variant`，当前包含：

- 基础图元：`Line`、`Rectangle`、`Circle`、`Arc`、`Polyline`、`Spline`、`Point`
- 电气对象：`Component`、`Pin`、`Wire`、`Junction`、`NetLabel`、`Port`、`Bus`、`BusEntry`
- 装饰文字：`Text`（多行、对齐、粗体 / 斜体、字高与颜色，不参与电气推导）

`Port` 与 `NetLabel` 一样作为命名终端参与连通分量，端口名优先于标签名，全部命名文本一起参与冲突检测；输出引脚与输出端口共同参与多驱动 ERC。`Bus` 不短接网络，按 `PREFIX[msb:lsb]` 展开成员清单（`expand_bus_name`）；总线线段上的 `NetLabel` / `Port` 也可提供成员区间。

`BusEntry.start` 是总线侧几何附着点，`end` 是导线侧电气终端；仅 `end` 参与连通分量，可直接落在导线中段。入口所在网络名必须是所属总线的成员，否则写入 `Netlist.bus_errors` 并由 ERC 报错误；起点不在唯一总线、导线侧无网络及总线无有效成员也会报错。

所有对象共享 `Object` 外壳：`id`、`entity`、`style`、`visible`、`locked`、`z_order`。绘制、文字叠加与命中测试按 `(z_order, id)` 从下到上排序，相同层级时较大 ID 在上。

### 3.2 事务与撤销

- 一次用户操作构造一个 `ChangeSet`，记录新增 / 删除 / 修改。
- `CommandHistory` 以 `ChangeSet` 为撤销单元，支持：
  - 组合命令（`Composite`）：把多个子变更合并为一步；
  - `begin_add_group()` / `end_add_group()`：批量添加只占一步撤销；
  - `move_wire_endpoint`：端点移动并同步连接点。
- 任何修改都会递增文档 revision，并触发 `EditorController::document_changed`。

### 3.3 JSON 持久化

- 顶层字段：`format`、`format_version`、`next_id`、`objects`。
- 严格校验：类型、必填字段、有限数值、重复 ID、未知版本。
- 先解析到临时 `Document`，成功后才替换当前文档，失败不影响已有内容。
- 兼容读取 JSON v1，写出统一为 v2。
- 后期增加的 `Port.direction`、文字排版字段与 `Object.z_order` 均为可选读取；旧文件缺失时分别按无源、左对齐常规字体与层级 0 处理。

## 4. 应用层（schematic）

### 4.1 MainWindow

- 使用 QMenuBar / QToolBar 组织 File / Edit / View / Draw / Place 命令入口。
- 使用 Qt Advanced Docking System（ADS）承载停靠面板，画布固定在中央停靠区。
- 创建 Dock：常规属性、选择筛选器、视图属性、元器件库、网表。
- 负责文件动作、编辑动作、变换动作与快捷键的接线。
- 启动时加载 `SNAP_SETTINGS`，设置变化时写回配置文件。

### 4.2 EditorController

编辑器状态与操作门面，主要能力：

- 选择：单选、加选、框选、全选、选择筛选器。
- 命中测试与拖动移动（含多选与子对象展开）。
- 旋转 / 镜像元器件，批量平移引脚。
- 删除（级联移除 Pin）、撤销 / 重做。
- 应用内剪贴板：复制 / 剪切 / 粘贴 / 重复，粘贴重分配 ID 与位号，经 `begin_add_group()` 合并为一步撤销。
- 对象对齐：按包围盒六向对齐，器件引脚随本体平移，一步撤销。
- Z-order：置于顶层 / 底层、上移 / 下移一层；选中 Component 时连同 Pin，多对象一次 `history.update` 完成。
- 网表推导 `derive_netlist`、标签冲突、Bus Entry 成员错误与单点网络统计。
- 文件新建 / 打开 / 保存 / 另存为，维护 dirty 状态。
- 对外信号：`document_changed`、`selection_changed`、`file_changed`、`dirty_changed`、`history_changed`。

### 4.3 ToolController 与交互工具

- `ToolController` 持有互斥的 `QActionGroup`，同一时刻只有一个工具激活。
- 基类 `BASE_ACTION` 定义：
  - `on_activate` / `on_deactivate`
  - `on_mouse_press` / `on_mouse_move` / `on_mouse_release`
  - `on_key_press`
  - `preview()`：临时预览图元
  - `hidden_ids()`：预览期间隐藏的原对象，避免重影
  - `pin_snap_highlight()`：是否启用引脚吸附高亮
- 工具切换通过 `QTimer::singleShot(0, ...)` 延迟执行，避免在事件回调中自毁。

### 4.4 吸附体系

统一由 `schematic/snap_settings.h` 与 `schematic/interactions/snap.h` 提供：

```text
引脚端点 → 对象锚点 → 方向约束 → 网格 → 自由坐标
```

- `SNAP_SETTINGS` 是唯一配置源：网格大小、网格显示、吸附开关、引脚吸附、锚点吸附、吸附半径比例。
- 按住 `Alt` 始终使用自由坐标；关闭吸附时只保留方向约束。
- 所有绘制工具、布线、NetLabel、器件放置、对象拖动与方向键平移共用该配置。

## 5. 视图层（view）

| 组件 | 职责 |
| --- | --- |
| `CANVAS_SHOW` | `QOpenGLWidget`，接收鼠标/键盘事件，维护视图状态，绘制场景与预览 |
| `RENDERER` | 将 `Entity` 绘制为 OpenGL 图元（当前为固定管线） |
| `SCHEMATIC_GRID` | 按配置网格的整数倍绘制点阵，保证与吸附点对齐 |
| `VIEW` | 世界坐标与屏幕坐标变换、缩放、平移 |
| `PREVIEW_PRIMITIVE` | 工具预览图元的数据载体 |

OpenGL 场景与 QPainter 文字叠加均按 `(z_order, id)` 排序，保证几何和注记的上下层一致；编辑器命中测试使用反向顺序优先选择上层对象，Pin 仍优先于器件本体。

网络标签、端口名、总线名与装饰文字在 OpenGL 场景之上用 `QPainter` 叠加绘制（含工具预览，拖动时按 `hidden_ids()` 跳过原对象文字）；引脚吸附高亮同样以 `QPainter` 叠加。

## 6. 测试结构（qa）

- `qa/common/`：配置读写、JSON 转换等通用测试。
- `qa/core/`：文档、场景、命令、几何、JSON 测试。
- `qa/` 根目录：编辑器控制器、交互工具、画布、面板测试。
- 通过 `CMakePresets.json` 的 `Test Debug` 预设统一执行。

## 7. 扩展点

| 需求 | 建议入口 |
| --- | --- |
| 新增实体类型 | `core/object.h` 的 `Entity`、JSON 读写、`RENDERER`、属性面板 |
| 新增交互工具 | 继承 `BASE_ACTION`，在 `ToolController` 注册动作与菜单 / 工具栏入口 |
| 新增编辑命令 | `core/commands.h`，经 `EditorController` 暴露 |
| 新增面板 | `dialogs/`，在 `MainWindow::create_dock_panels` 注册 |
| 新增配置项 | `common/config/general_property.h` 与 `SNAP_SETTINGS`（吸附相关） |
