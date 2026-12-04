# 导线绘制工具任务清单

> 依赖：`.trae/specs/wire-drawing/spec.md`。实现顺序按任务编号，完成后勾选。

## Task 1: core 原子写入导线
- [x] `core/document.h/.cpp` 新增 `ChangeSet add_wire(Wire wire, std::vector<Junction> junctions, Style style = {})`。
- [x] 校验全部实体与 Style，任一非法整体不落库；一次分配 ID、一次 `revision()`；`added` 中 Wire 在首。
- [x] 验收：文档新增对象数 = 1 + junction 数，revision 仅 +1。

## Task 2: 历史记录与撤销修正
- [x] `core/commands.h/.cpp` 新增 `ChangeSet add_wire(Document&, Wire, std::vector<Junction>, Style = {})`，快照覆盖全部新增对象。
- [x] 修正 `Command::Kind::Add::undo`：删除 `after` 中全部 ID（`document.remove(ids)`）。
- [x] 验收：一次撤销移除导线与其全部自动 Junction；重做全部恢复。

## Task 3: 自动连接点规划
- [x] `core/connectivity.h/.cpp` 新增 `plan_junctions(const Document&, const Point2& start, const Point2& end, double epsilon = 0.01)`。
- [x] 判定：新端点落旧线中段、旧端点落新线中段、双方中段严格相交。
- [x] 去重并按 `epsilon` 跳过已存在的 Junction / Pin 位置；端点重合不插入。
- [x] 验收：T 型与 X 型各产生 1 个 Junction；端对端为 0 个。

## Task 4: 控制器入口
- [x] `schematic/editor_controller.h/.cpp` 新增 `ObjectId add_wire(const Point2&, const Point2&)`。
- [x] 内部调用 `plan_junctions`，再调用 `CommandHistory::add_wire`，最后 `publish_change`；返回新 Wire ID。
- [x] 新建导线样式：`0xFF1A7F37`，线宽 0.2。

## Task 5: 布线交互工具
- [x] 新增 `schematic/interactions/wire_draw_action.h/.cpp`（类名 `WIRE_DRAW_ACTION`）。
- [x] 状态：`std::optional<Point2> m_start`、`m_current`；左键起点/落点，落点后以落点续画。
- [x] 吸附：Pin（≤0.6×1.27）→ 1.27 网格 → Alt 自由坐标。
- [x] 预览：起点到当前点的临时导线；Esc / 右键丢弃未提交段并经 `QTimer::singleShot(0, ...)` 回到 Select。
- [x] 状态栏文案：起点前、绘制中、提交后三种提示。
- [x] `schematic/CMakeLists.txt` 加入该 cpp。

## Task 6: 工具注册与 UI 入口
- [x] `schematic/tool_manager.h/.cpp`：新增 `m_draw_wire`、`wire_action()`、`activate_wire()`，加入互斥组，图标 `:/icon/polyline.svg`。
- [x] `schematic/mainwindow.cpp`：Draw 面板按 Select / Wire / Line / Rect / Point 添加；新增画布级 `W` 快捷键（`WidgetWithChildrenShortcut`）。

## Task 7: 渲染
- [x] `view/renderer.cpp::draw_shape` 增加 `Wire` 分支：描边色、线宽 ≥1.5px、选中高亮。
- [x] 增加 `Junction` 分支：实心圆，世界半径 0.5 mm，16 段三角扇。

## Task 8: 验证
- [x] 运行 `.trae/skills/qt-interaction-unit-tests/scripts/build-and-test.ps1`。
- [x] 确认 `ctest --preset "Test Debug"` 为 92/92。
- [x] 手工验证 spec 第 6 节 5 个场景。

## Task 9: 整条折线一步撤销
- [x] `core/commands.h/.cpp` 新增 `begin_add_group()` / `end_add_group()`：会话期间 Add 命令只累积快照，结束时合并为一条复合 Add 命令。
- [x] `CommandHistory::clear()` 重置合并状态。
- [x] `EditorController` 暴露 `begin_wire_group()` / `end_wire_group()`，结束时补发 `history_changed` 以刷新撤销按钮。
- [x] `WIRE_DRAW_ACTION` 进入工具时开始合并、退出时结束合并；段落实时可见。
- [x] 验收：一次撤销移除整条折线与全部自动 Junction，一次重做全部恢复。

## Task 10: 导线端点拖拽
- [x] `schematic/interactions/snap.h`：抽取引脚/网格吸附，布线工具与端点拖拽共用。
- [x] `core/connectivity`：`plan_junctions` 增加 `ignore` 参数，排除被拖动导线自身。
- [x] `core/commands`：新增 `Kind::Composite` 与 `move_wire_endpoint`，一次完成几何更新、旧端点 Junction 清理、新连接点补齐。
- [x] `EditorController::move_wire_endpoint` 桥接并发布变更。
- [x] `SELECT_ACTION`：0.8mm 端点命中、拖动阈值、吸附预览、释放提交、Esc 取消、零长度保护。
- [x] 验收：拖动端点后连接点自动重算，一次撤销恢复几何与连接点。

## Task 11: 正交 / 45° 走线约束
- [x] `snap.h`：拆出 `pin_point` / `grid_point`，新增 `constrain`（8 方向）与统一入口 `resolve`。
- [x] `WIRE_DRAW_ACTION`：按住 Shift 时基于起点约束落点，引脚吸附保持最高优先级。
- [x] `SELECT_ACTION` 端点拖拽：按住 Shift 时基于固定端点约束落点。
- [x] 状态栏提示补充 Shift 用法。
- [x] 验收：水平/垂直方向端点共线，45° 方向两轴位移相等且落在网格上。
