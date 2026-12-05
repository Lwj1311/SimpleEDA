# 导线绘制工具（Wire Draw Tool）规格

- **Status**: Draft
- **Summary**: 在现有 Component / Pin / Wire / Junction 数据模型之上，实现画布上的导线绘制交互、自动连接点插入、导线渲染与 Ribbon / 快捷键入口。
- **Purpose**: 打通“放置器件 → 连线 → 网表推导”的最后一环；此前数据模型与 `derive_netlist` 已落地，但导线无法在画布上创建。

## 1. 用户故事

1. 作为原理图设计者，我能从器件引脚拉出导线，导线端点自动吸附到引脚，避免手工对坐标。
2. 作为原理图设计者，我能连续点击形成折线，导线端点落在已有导线中段或与已有导线交叉时自动生成连接点（Junction），保证网表连通正确。
3. 作为原理图设计者，我能用一次撤销回退整次操作（含自动插入的 Junction），不会留下孤立连接点。
4. 作为原理图设计者，我能从 Ribbon 的 Draw 面板或按 `W` 进入布线工具。

## 2. 范围

### 包含
- `WIRE_DRAW_ACTION` 交互工具：起点捕获、跟随预览、连续落点、Esc / 右键退出。
- 吸附优先级：引脚端点 > 对象锚点 > 网格（默认 1.27 mm，可在 View 面板配置）> 自由坐标（按住 Alt 临时自由）。
- 自动 Junction 规划与原子写入。
- Wire / Junction 画布渲染（含选中高亮）。
- ToolController 互斥工具注册、Ribbon Draw 面板入口、`W` 快捷键。

### 不包含（本轮范围）
- 自动布线。

### 后续增量（均已实现）
- 正交 / 45° 走线约束：Shift 约束 8 方向，`O` 切换正交/自由模式。
- 网络标签编辑、导线端点拖拽（含连接点重算）。
- 引脚吸附高亮、状态栏 Snap 显示、锚点吸附与网格/吸附设置持久化。
- 交互单元测试（`qa/` 下的绘制工具、选择工具与画布测试）。

## 3. 功能需求

### FR-1 绘制状态机
- IDLE：未进入工具。
- ARMED：进入工具、尚未确定起点；十字光标，状态栏提示“布线：左键确定起点”。
- DRAWING：已确定起点，预览线跟随光标；左键落点后提交一段导线，并**以该落点为新起点保持 DRAWING**（连续布线）。
- 退出：`Esc` 或右键 → 丢弃未提交的起终点，切回 Select。已提交的导线段保留。
- 零长度段（落点与起点在 1e-9 内重合）不写入、不推进起点。

### FR-2 吸附
- 引脚端点：光标与任一 `Pin::position` 距离 ≤ 0.6 × 当前网格时，吸附到该引脚位置。
- 对象锚点：否则吸附到吸附半径内最近的已有对象锚点（导线端点、图元顶点/角点/圆心、器件原点等）。
- 网格：否则各分量四舍五入到当前网格整数倍（默认 1.27 mm，可在 View 面板配置）。
- 自由坐标：按住 Alt 时跳过以上步骤，使用原始世界坐标；关闭吸附时同样只使用原始坐标（方向约束仍可生效）。
- 吸附只影响提交点与预览端点，不改变模型。

### FR-3 自动 Junction
新增导线时，对每条已有 `Wire` 判定：
1. 新导线端点落在已有导线**中段**（不含已有导线两端点）→ 在该端点插入 Junction。
2. 已有导线端点落在新导线**中段**（T 型反接）→ 在已有端点插入 Junction。
3. 两条导线在**双方中段**严格相交 → 在交点插入 Junction。
4. 端点与端点重合 → 视为直接连接，不插入 Junction。
- 去重：同一位置容差 `epsilon = 0.01 mm` 内只插一个；若该位置已存在 Junction 或 Pin，则不再插入。
- 结果作为新导线同一事务的一部分写入。

### FR-4 事务语义
- 新增 `Document::add_wire(Wire, std::vector<Junction>, Style)`：先全部校验，再一次分配 ID、一次 `revision()` 增加，`added` 中 Wire 在前。
- 新增 `CommandHistory::add_wire(...)`：一次 Add 命令，`before/after` 快照覆盖 Wire 与全部 Junction。
- 修正 `Kind::Add` 撤销逻辑：删除 `after` 中全部对象，而不是仅 `after.front()`，保证一次撤销移除导线及其自动 Junction。
- **整条折线一步撤销**：一次布线会话（从进入工具到 Esc / 右键 / 切换工具）内的所有导线段与自动 Junction 合并为一条 Add 命令。逐段落点仍即时写入文档、立即可见，但 `CommandHistory` 在会话期间通过 `begin_add_group/end_add_group` 暂缓入栈，结束时统一压入复合命令；一次撤销移除整条折线。
- 单段导线与其自动 Junction 仍共享同一次 `Document::add_wire` 调用。

### FR-5 渲染
- Wire：按 `Style::stroke_color` 画线，线宽不低于 1.5px；选中时沿用现有青色高亮。
- Junction：以 `position` 为圆心画实心圆，世界半径 0.5 mm，随缩放变化。
- 新建导线默认样式：`stroke_color = 0xFF1A7F37`，`line_width = 0.2`；Junction 复用同一描边色。

### FR-6 入口
- `ToolController` 新增 `wire_action()`（可勾选，加入现有互斥 `QActionGroup`）与 `activate_wire()`。
- Ribbon `Draw` 面板按 Select / Wire / Line / Rect / Point 顺序添加入口，图标用 `:/icon/polyline.svg`。
- 快捷键 `W`：绑定到画布，上下文为 `Qt::WidgetWithChildrenShortcut`，避免在属性面板输入框内误触发。

### FR-7 导线端点拖拽
- 在 Select 工具下，按下位置距任一未锁定导线端点 ≤ 0.8 mm 时进入端点拖拽，并选中该导线。
- 拖动过程中显示新几何预览；吸附规则与布线一致：引脚 > 当前网格（默认 1.27 mm） > Alt 自由坐标。
- 释放时提交：`CommandHistory::move_wire_endpoint` 一次完成导线几何更新与连接点重算，整体一步撤销。
- 连接点重算：
  1. 旧端点若无引脚、无其他导线端点、且少于两条其他导线在此交汇，则移除遗留 Junction；
  2. 以新几何重新规划 T/X 连接并补齐 Junction，规划时排除被拖动导线自身。
- 拖成零长度（目标与本端或另一端重合）时不提交；Esc 取消本次拖拽，不改变文档。

### FR-8 正交 / 45° 走线约束
- 绘制导线或拖拽导线端点时按住 Shift，终点被约束到相对锚点的 8 个方向之一（0°/45°/90°/…/315°）。
- 约束优先于网格吸附，但低于引脚吸附：光标靠近引脚时仍直接吸附引脚，避免连接断开。
- 网格开启时按轴步进取整到当前网格（默认 1.27 mm），45° 方向两轴取相同步进，保持精确对角；Alt + Shift 时方向约束保留、网格关闭。
- 正交约束仅影响落点，不改变导线与连接点的生成规则。

## 4. 接口清单

| 层 | 文件 | 变更 |
|---|---|---|
| core | `core/document.h/.cpp` | `ChangeSet add_wire(Wire wire, std::vector<Junction> junctions, Style style = {})` |
| core | `core/commands.h/.cpp` | `ChangeSet add_wire(Document&, Wire, std::vector<Junction>, Style = {})`；修正 `Kind::Add` 撤销 |
| core | `core/connectivity.h/.cpp` | `std::vector<Point2> plan_junctions(const Document&, const Point2& start, const Point2& end, double epsilon = 0.01)` |
| controller | `schematic/editor_controller.h/.cpp` | `ObjectId add_wire(const Point2& start, const Point2& end)`，内部规划 Junction + 历史 |
| controller | `schematic/editor_controller.h/.cpp` | `void move_wire_endpoint(ObjectId, bool move_start, const Point2&)` |
| tools | `schematic/interactions/select_action.h/.cpp` | 端点命中与拖拽状态、预览、取消 |
| tools | `schematic/interactions/snap.h` | 布线吸附共用：引脚 > 网格（可配置，默认 1.27mm） > Alt 自由 |
| core | `core/commands.h/.cpp` | `move_wire_endpoint(...)` 复合撤销命令（Composite） |
| core | `core/connectivity.h/.cpp` | `plan_junctions` 增加 `ignore` 参数，排除被拖动导线 |
| tools | `schematic/interactions/wire_draw_action.h/.cpp` | 新增 `WIRE_DRAW_ACTION` |
| tools | `schematic/tool_manager.h/.cpp` | `wire_action()` / `activate_wire()` / `m_draw_wire` |
| ui | `schematic/mainwindow.cpp` | Draw 面板入口 + `W` 快捷键 |
| build | `schematic/CMakeLists.txt` | 加入 `interactions/wire_draw_action.cpp` |
| view | `view/renderer.cpp` | `draw_shape` 增加 Wire / Junction 分支 |

## 5. 验收标准

- **AC-W1（rule）**：进入布线工具，左键一次 → 文档对象数 +1、`revision()` +1；`undo()` 后对象数恢复、`revision()` 再 +1。
- **AC-W2（rule）**：新导线端点落在已有导线中段时，提交后文档新增 1 条 Wire + 1 个 Junction，且两者在同一 `ChangeSet`；一次撤销后两者同时消失。
- **AC-W3（rule）**：两条导线中段交叉时新增 1 个 Junction；端点与端点重合时不新增 Junction。
- **AC-W4（rule）**：光标距某 Pin ≤ 0.6×当前网格（默认 1.27 mm）时，提交端点坐标与该 Pin 完全相等；否则端点各分量为当前网格的整数倍；按住 Alt 时保留原始坐标。
- **AC-W5（rule）**：连续点击 3 次生成 2 条首尾相接的导线；按 Esc 后工具回到 Select，且 `document.revision()` 不再变化。
- **AC-W8（rule）**：连续绘制 3 段折线后按 Esc，执行一次 `undo()` 后三段导线及其自动 Junction 全部移除；一次 `redo()` 全部恢复。
- **AC-W9（rule）**：Select 工具下拖动导线端点后，导线几何更新；旧端点孤立 Junction 被移除，新端点落在其他导线中段时新增 Junction；一次 `undo()` 同时恢复导线几何与连接点集合。
- **AC-W10（rule）**：绘制时按住 Shift，落点与锚点的连线方向为 45° 的整数倍；水平/垂直方向的端点坐标分别与锚点相同；45° 方向两轴位移绝对值相等且为当前网格（默认 1.27 mm）的整数倍。
- **AC-W6（visual）**：画布上导线为绿色线条，连接点为同色实心圆；选中导线时呈高亮色。
- **AC-W7（build）**：`build-and-test.ps1` 构建通过，`ctest --preset "Test Debug"` 保持 92/92 通过。

## 6. 验证步骤

1. 运行 `.trae/skills/qt-interaction-unit-tests/scripts/build-and-test.ps1`，确认编译与 92/92 测试通过。
2. 启动 SimpleEDA：放置 R1 与 R2 → 按 `W` → 从 R1 引脚拉线到 R2 引脚，端点吸附引脚。
3. 从一条已有导线中段拉出第二条导线，确认出现连接点；撤销一次，导线与连接点同时消失。
4. 两条导线交叉，确认交叉点出现连接点；端点对端点相接，确认不出现多余连接点。
5. 按 Esc / 右键，确认回到 Select 且光标恢复。
