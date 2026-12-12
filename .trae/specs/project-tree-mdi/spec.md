# 项目树与 MDI 多文档 - 详细设计方案

## 1. 概述

### 1.1 Summary

在现有单文档原理图编辑器基础上，引入“项目（Project）”概念：

- 一个项目由项目文件（`.sedaproj`）描述，包含多个原理图图纸节点；
- 左侧新增“项目”面板，以树形展示项目结构；
- 双击树中的原理图节点，在中央区域以标签页方式打开/切换对应原理图；
- 多个原理图同时打开时，各自保有独立的文档、撤销栈、选择状态与视图状态；
- 右侧属性、网表面板始终跟随“当前活动图纸”刷新。

### 1.2 Purpose

当前 `MainWindow` 只持有一个 `EditorController`、一个 `ToolController` 和一个 `CANVAS_SHOW`，所有面板都直接绑定这个唯一的编辑器。要实现“一个项目多个原理图”，必须先把“单文档假设”从 UI 层剥离出来，否则会出现：

- 打开新图纸必然覆盖当前图纸；
- 撤销/重做、选择、剪贴板无法按图纸隔离；
- 属性/网表面板无法在图纸切换时重新绑定；
- 关闭图纸时无法逐个处理未保存修改。

本方案先完成**多图纸项目 + 标签式 MDI**，不涉及层次化图纸符号和跨图纸网络推导。

### 1.3 Target Users

- 使用 SimpleEDA 绘制多页原理图的硬件工程师；
- 后续在项目模型上实现层次化设计、跨图纸 ERC、BOM 汇总的开发者。

### 1.4 范围

本轮范围：

- 项目文件格式与项目树数据模型；
- 左侧“项目”树面板；
- 中央多文档标签页（Tabbed MDI）；
- 文档上下文（Document Context）与活动文档切换；
- 面板/工具/动作按活动文档重绑定；
- 新建、打开、保存、另存、关闭、全部保存、项目打开/关闭；
- 单元测试与手动验收清单。

本轮非目标：

- 层次化图纸符号（Sheet Symbol）与跨图纸端口连接；
- 跨图纸网络合并、跨图纸 ERC；
- PCB 工程、封装管理、BOM 跨图纸汇总；
- 真正的浮动 MDI 子窗口（`QMdiArea`）；
- 拖拽调整项目树顺序（可作为后续增量）。

---

## 2. 现状分析

### 2.1 当前架构

```text
MainWindow
├── EditorController m_editor        // 唯一的 Document/Scene/Selection/History/文件路径
├── ToolController   m_tools         // 持有 EditorController&
├── CANVAS_SHOW*     m_canvas        // 持有 EditorController& / ToolController&
├── ADS DockManager
│   ├── 中央：画布 Dock -> m_canvas
│   ├── 左侧：元器件库 / 视图属性
│   └── 右侧：常规属性 / 选择筛选器 / 网表
└── Actions / Menus / StatusBar
```

关键代码位置：

- `schematic/mainwindow.h`：`m_editor`、`m_tools`、`m_canvas` 都是单实例成员。
- `schematic/mainwindow.cpp`：
  - 构造函数 `m_tools(m_editor)`；
  - `init_ui()` 直接 `new CANVAS_SHOW(m_editor, m_tools, this)`；
  - `on_action_new/open/save/save_as` 全部直接操作 `m_editor`；
  - `confirm_discard_changes()` 只检查 `m_editor.is_dirty()`；
  - `update_window_title()` 只反映 `m_editor.file_path()`。
- `schematic/editor_controller.h`：`Document`、`Scene`、`Selection`、`CommandHistory`、`m_file_path`、`m_dirty`、剪贴板全部是单文档实例状态。
- `schematic/tool_manager.h`：`EditorController& m_editor` 为固定引用。
- `view/canvas.h`：`EditorController& m_editor`、`ToolController& m_tools` 为固定引用。
- `dialogs/general_property_panel.h`、`dialogs/netlist_panel.h`：均以 `EditorController&` 构造并直接连接其信号。

### 2.2 主要障碍

| 障碍 | 影响 | 处理方向 |
| --- | --- | --- |
| `EditorController` 被 `MainWindow` 直接持有 | 无法同时存在多个文档 | 引入 `DOCUMENT_CONTEXT`，由管理器持有多个上下文 |
| `ToolController` 固定引用一个编辑器 | 切图纸后工具仍操作旧文档 | 改为可重定向的 `EditorController*` |
| 面板构造时绑定编辑器 | 切图纸后面板仍显示旧文档 | 增加 `bind_editor()`，切换时断开旧信号、连接新信号 |
| 单个 `CANVAS_SHOW` | 只能显示一张图 | 每个文档上下文创建独立画布，放入 `QTabWidget` |
| `MainWindow` 动作槽硬编码 `m_editor` | 撤销/保存等总是作用到同一文档 | 所有动作改为作用于 `DocumentManager::active()` |
| 单个 `confirm_discard_changes()` | 关闭多文档时无法逐个确认 | 改为按上下文逐个确认，支持取消整个关闭流程 |

---

## 3. 总体架构

### 3.1 分层

```text
┌─────────────────────────────────────────────────────────────┐
│ UI 层                                                        │
│  MainWindow                                                  │
│   ├── PROJECT_TREE_PANEL / PROJECT_TREE_MODEL               │
│   ├── QTabWidget（中央文档标签页）                           │
│   ├── GENERAL_PROPERTY_PANEL / NETLIST_PANEL / ...           │
│   └── 菜单、工具栏、状态栏                                   │
├─────────────────────────────────────────────────────────────┤
│ 应用层                                                       │
│  DOCUMENT_MANAGER（多文档生命周期、活动文档）                │
│  DOCUMENT_CONTEXT（一个图纸的 Editor + Canvas + 元数据）     │
│  ToolController（全局单例，可重定向到活动 Editor）           │
├─────────────────────────────────────────────────────────────┤
│ 核心层                                                       │
│  eda::core::Project / ProjectNode / project_json             │
│  eda::core::Document / Scene / CommandHistory                │
│  eda::core::io::schematic_json（保持 v2 不变）               │
└─────────────────────────────────────────────────────────────┘
```

### 3.2 设计原则

1. **一个图纸 = 一个 DocumentContext**：文档、撤销栈、选择、文件路径、脏标记、画布、视图缩放全部按上下文隔离。
2. **全局只有一个 ToolController**：工具动作（画线、放器件等）通过 `editor()` 动态取当前活动文档，避免为每个文档重建菜单动作。
3. **面板不持有固定编辑器引用**：所有与文档相关的面板支持 `bind_editor(EditorController*)`，活动文档切换时重绑定。
4. **项目树只描述“项目结构”**：不直接持有 `EditorController`，通过稳定的节点 ID 与 `DocumentManager` 关联。
5. **核心层保持 Qt 无关**：项目模型与项目 JSON 放在 `core/`，使用 `std::filesystem` + nlohmann/json，不引入 Qt 依赖。
6. **中央使用标签式 MDI，不引入 `QMdiArea`**：与现有 ADS 中央 Dock 兼容，避免 `QOpenGLWidget` 被浮动/重父子化导致上下文问题。

---

## 4. 数据模型设计

### 4.1 项目节点（ProjectNode）

```cpp
namespace eda::core {

enum class ProjectNodeType {
    Folder,
    Schematic,
};

struct ProjectNode {
    std::uint64_t id = 0;              // 项目内稳定唯一 ID
    ProjectNodeType type = ProjectNodeType::Schematic;
    std::string name;                  // 显示名，如 "电源"
    std::string path;                  // 仅 Schematic：相对项目文件的路径
    std::vector<ProjectNode> children; // 仅 Folder
    bool expanded = true;              // UI 展开状态（可持久化）
};

struct Project {
    std::string name;
    std::filesystem::path file_path;   // 空表示未保存项目
    std::vector<ProjectNode> roots;
    std::uint64_t active_sheet_id = 0;
    std::uint64_t next_node_id = 1;
};

} // namespace eda::core
```

设计说明：

- `id` 使用项目内自增整数，持久化 `next_node_id`，避免依赖文件路径作为身份（重命名/移动后 ID 不变）。
- `path` 只存相对路径，统一使用 `/` 分隔；加载时相对项目文件所在目录解析。
- Folder 只用于分组，不参与电气语义；本轮允许存在，但“新建文件夹/拖拽移动”可作为后续增量。
- 一个 Schematic 节点最多对应一个打开中的 `DOCUMENT_CONTEXT`。

### 4.2 项目文件格式（`.sedaproj`）

```json
{
  "format": "simpleeda-project",
  "format_version": 1,
  "name": "DemoBoard",
  "active_sheet": 2,
  "next_node_id": 5,
  "nodes": [
    {
      "id": 1,
      "type": "folder",
      "name": "电源",
      "expanded": true,
      "children": [
        {
          "id": 2,
          "type": "schematic",
          "name": "DCDC",
          "path": "sheets/dcdc.json"
        }
      ]
    },
    {
      "id": 3,
      "type": "schematic",
      "name": "主控",
      "path": "sheets/mcu.json"
    }
  ]
}
```

校验规则：

- `format` 必须精确匹配；
- `format_version` 当前只接受 `1`；
- 节点 `id` 必须大于 0 且全项目唯一；
- Schematic 节点 `path` 必须非空、使用相对路径、扩展名为 `.json`；
- `active_sheet` 若不为 0，必须存在且为 Schematic 节点；
- `next_node_id` 必须大于所有已用 ID；
- 路径不得逃逸项目目录（含 `..` 的路径拒绝加载，给出明确错误）。

### 4.3 图纸文件

- 继续使用现有 `core/io/schematic_json` 的 v2 格式，不做修改。
- 项目只引用图纸文件路径，不把图纸内容内联到项目文件。
- 这样单文件打开/保存功能保持兼容，也便于外部工具处理单个图纸。

### 4.4 文档上下文（DOCUMENT_CONTEXT）

```cpp
class DOCUMENT_CONTEXT : public QObject {
    Q_OBJECT
public:
    DOCUMENT_CONTEXT(std::uint64_t sheet_id, QString display_name,
                     QString absolute_path, QObject* parent = nullptr);

    EditorController& editor();
    CANVAS_SHOW* canvas() const;
    void set_canvas(CANVAS_SHOW* canvas); // 由 DocumentManager 创建后注入

    std::uint64_t sheet_id() const;
    QString display_name() const;
    QString absolute_path() const;
    bool is_dirty() const;

signals:
    void title_changed();
    void dirty_changed(bool dirty);

private:
    std::uint64_t m_sheet_id = 0;
    QString m_display_name;
    QString m_absolute_path;
    EditorController m_editor; // QObject 子对象父指针为 nullptr，避免与上下文双重释放
    CANVAS_SHOW* m_canvas = nullptr; // 生命周期由 QTabWidget 页面管理
};
```

说明：

- `EditorController` 内部已经有 `Document/Scene/Selection/CommandHistory/文件路径/脏标记`，天然适合作为“一个图纸”的状态容器。
- `CANVAS_SHOW` 必须与上下文一一对应，因为视图缩放/平移状态保存在画布的 `VIEW_MANAGER` 中。
- `DOCUMENT_CONTEXT` 不拥有画布：画布由 `QTabWidget` 作为页面持有；关闭标签页时先移除页面再销毁上下文，或由上下文析构时显式 `delete m_canvas`（二选一，需在实现中统一）。

### 4.5 文档管理器（DOCUMENT_MANAGER）

```cpp
class DOCUMENT_MANAGER : public QObject {
    Q_OBJECT
public:
    DOCUMENT_CONTEXT* open_sheet(std::uint64_t sheet_id,
                                 const QString& display_name,
                                 const QString& absolute_path,
                                 ToolController& tools,
                                 QWidget* tab_parent,
                                 QString* error = nullptr);
    DOCUMENT_CONTEXT* find_by_sheet(std::uint64_t sheet_id) const;
    DOCUMENT_CONTEXT* find_by_path(const QString& absolute_path) const;
    DOCUMENT_CONTEXT* active() const;
    void activate(DOCUMENT_CONTEXT* context);
    bool close(DOCUMENT_CONTEXT* context, QWidget* dialog_parent);
    bool close_all(QWidget* dialog_parent);
    bool save_all(QWidget* dialog_parent);
    void set_project_dir(const QString& dir);

signals:
    void context_opened(DOCUMENT_CONTEXT* context);
    void context_activated(DOCUMENT_CONTEXT* context);
    void context_closed(DOCUMENT_CONTEXT* context);
    void context_dirty_changed(DOCUMENT_CONTEXT* context);
};
```

职责：

- 维护 `std::vector<std::unique_ptr<DOCUMENT_CONTEXT>>`；
- 以 `sheet_id` 和规范化绝对路径双索引，避免同一文件被打开两次；
- 创建上下文时创建画布；
- 管理活动上下文；
- 关闭时处理未保存修改；
- “全部保存”遍历所有脏上下文。

### 4.6 EditorController 的小幅扩展

为了支持多文档和面板重绑定，需要补充少量 API：

```cpp
const SELECTION_MASK& filter() const;
void set_file_path(const QString& path); // 新建图纸时预设保存路径
```

其余现有 API 不变。`m_clipboard` 的跨文档共享问题见 7.4。

---

## 5. UI 设计

### 5.1 整体布局

```text
┌────────────────────────────────────────────────────────────────────┐
│ 菜单栏 / 工具栏                                                     │
├──────────────┬──────────────────────────────────────┬──────────────┤
│ 左侧停靠区    │ 中央文档标签页                        │ 右侧停靠区    │
│              │ ┌──────────────────────────────────┐ │              │
│ 项目         │ │ 主控 * │ DCDC │ 电源              │ │ 常规属性      │
│ 元器件库     │ ├──────────────────────────────────┤ │ 选择筛选器    │
│ 视图属性     │ │                                  │ │ 网表          │
│              │ │        当前图纸画布               │ │              │
│              │ │                                  │ │              │
│              │ └──────────────────────────────────┘ │              │
├──────────────┴──────────────────────────────────────┴──────────────┤
│ 状态栏：坐标 / 网格 / 缩放 / 当前图纸                               │
└────────────────────────────────────────────────────────────────────┘
```

- 左侧在现有“元器件库 / 视图属性”标签页基础上新增“项目”，并默认激活“项目”。
- 右侧保持“常规属性 / 选择筛选器 / 网表”固定标签页。
- 中央是一个 `QTabWidget`，每个标签页内容为一个 `CANVAS_SHOW`。

### 5.2 左侧项目树面板

新增 `PROJECT_TREE_PANEL`：

- `QTreeView` + `PROJECT_TREE_MODEL`；
- 顶部显示项目名称，未打开项目时显示“未打开项目”与“新建/打开项目”按钮；
- 节点图标：
  - 项目：`project.svg`
  - 文件夹：`folder.svg`
  - 原理图：`schematic.svg`
- 节点状态：
  - 已打开：字体加粗；
  - 有未保存修改：名称后追加 `*`，或显示橙色圆点；
  - 文件缺失：红色警示图标 + tooltip。
- 双击：
  - Schematic 节点：请求 `DocumentManager` 打开或激活对应文档；
  - Folder 节点：展开/折叠。
- 右键菜单：
  - 新建原理图（当前文件夹下）
  - 新建文件夹（可选）
  - 重命名
  - 从项目移除（不删除磁盘文件）
  - 删除文件并从项目移除（二次确认）
  - 在文件管理器中显示
  - 关闭该图纸标签页（若已打开）

建议的信号：

```cpp
signals:
    void schematic_activation_requested(std::uint64_t sheet_id);
    void new_schematic_requested(std::uint64_t parent_folder_id);
    void rename_requested(std::uint64_t node_id);
    void remove_requested(std::uint64_t node_id, bool delete_file);
    void reveal_in_explorer_requested(std::uint64_t node_id);
```

> 以上为简化示意。右键菜单的完整命令集、启用条件与交互细节见 5.6；实现时建议合并为统一的 `command_requested` 枚举，避免信号数量膨胀。

### 5.3 项目树模型

推荐实现 `PROJECT_TREE_MODEL : public QAbstractItemModel`，而不是 `QStandardItemModel`，原因：

- 需要稳定暴露 `sheet_id`、相对路径、绝对路径、打开状态、脏状态；
- 需要在文档打开/关闭/变脏时局部 `dataChanged`，而不是重建整棵树；
- 后续增加拖拽移动/排序时更容易扩展。

自定义角色：

```cpp
enum Roles {
    NodeIdRole = Qt::UserRole + 1,
    NodeTypeRole,
    RelativePathRole,
    AbsolutePathRole,
    OpenRole,
    DirtyRole,
    MissingFileRole,
};
```

模型数据来源：

- 结构来自 `eda::core::Project`；
- 打开/脏状态由 `DOCUMENT_MANAGER` 通知；
- 文件是否存在由 `QFileInfo` 在刷新时检查。

### 5.4 中央文档标签页

使用 `QTabWidget` 嵌入现有中央画布 Dock：

```cpp
m_document_tabs = new QTabWidget(m_canvas_dock);
m_document_tabs->setDocumentMode(true);
m_document_tabs->setTabsClosable(true);
m_document_tabs->setMovable(true);
m_canvas_dock->setWidget(m_document_tabs, ads::CDockWidget::ForceNoScrollArea);
```

每个标签页：

- 页面：该上下文的 `CANVAS_SHOW`；
- 标题：`display_name + (dirty ? "*" : "")`；
- Tooltip：绝对路径；
- 关闭按钮：触发关闭流程；
- 切换：触发活动上下文切换。

为什么不用 `QMdiArea`：

- 现有主界面基于 ADS Dock，中央是一个 Dock 内容；
- `QOpenGLWidget` 在 `QMdiArea` 子窗口中浮动/重父子化会带来额外上下文与合成问题；
- 标签式 MDI 已满足“多图纸同时打开、快速切换”的核心诉求，也是 KiCad/JLCEDA 的常见形态。

### 5.5 文档打开状态与脏标记

- `DOCUMENT_CONTEXT` 监听 `EditorController::dirty_changed`；
- 上下文发出 `dirty_changed`，`DocumentManager` 转发；
- MainWindow 更新：
  - 对应标签页标题的 `*`；
  - 项目树对应节点的 `DirtyRole`；
  - 若为活动文档，更新窗口标题与 `setWindowModified()`。

### 5.6 项目树右键菜单交互设计

#### 5.6.1 选择与触发规则

- **右键选中**：在节点上按右键时，若该节点未被选中，先将其设为唯一选中项，再弹出菜单；不会清空其他已打开文档的状态。
- **空白区域右键**：清除当前选中项，弹出“空白区域菜单”，所有新建操作默认落在项目根节点。
- **键盘触发**：焦点在树视图时，`Shift+F10` 或菜单键对当前选中节点弹出同一菜单。
- **单选框**：本轮只支持单选；多选、批量删除、跨节点拖拽放到后续阶段。
- **默认动作**：双击 Schematic 节点 = 打开/激活；双击 Folder 节点 = 展开/折叠；`Enter` 等同双击。
- **菜单关闭**：选择菜单项后菜单立即关闭；破坏性操作必须再经过确认对话框。
- **禁用项**：不满足条件的菜单项保留但灰显，并在状态栏提示禁用原因（例如“项目尚未保存，无法新建图纸”），避免用户误以为功能缺失。

#### 5.6.2 菜单结构（按节点类型）

| 节点类型 | 菜单项（按显示顺序） |
| --- | --- |
| 项目根 | 新建原理图 / 新建文件夹 / 分隔线 / 保存项目 / 全部保存 / 分隔线 / 在资源管理器中打开项目目录 / 项目属性… / 分隔线 / 关闭项目 |
| 文件夹 | 新建原理图 / 新建文件夹 / 分隔线 / 重命名 / 从项目移除 / 分隔线 / 全部展开 / 全部折叠 / 分隔线 / 在资源管理器中显示 |
| 原理图（未打开） | 打开 / 分隔线 / 新建原理图 / 重命名 / 从项目移除 / 删除文件并从项目移除 / 分隔线 / 在资源管理器中显示 / 复制文件路径 |
| 原理图（已打开） | 切换到标签页 / 关闭图纸标签页 / 分隔线 / 保存 / 另存为… / 分隔线 / 新建原理图 / 重命名 / 从项目移除 / 删除文件并从项目移除 / 分隔线 / 在资源管理器中显示 / 复制文件路径 |
| 原理图（文件缺失） | 重新定位文件… / 创建空白图纸 / 分隔线 / 新建原理图 / 从项目移除 / 分隔线 / 在资源管理器中显示父目录 |
| 空白区域 | 新建原理图 / 新建文件夹 / 分隔线 / 全部展开 / 全部折叠 / 刷新 |

菜单项图标建议：

- 新建原理图：`schematic.svg`
- 新建文件夹：`folder.svg`
- 保存 / 另存为：保存图标
- 删除文件：垃圾桶图标，并使用危险色（红色）
- 在资源管理器中显示：文件夹图标
- 复制路径：复制图标

#### 5.6.3 菜单项启用条件

| 菜单项 | 启用条件 | 灰显原因示例 |
| --- | --- | --- |
| 新建原理图 | 节点为项目根、文件夹或原理图（原理图节点新建到其父节点，顶层图纸落到项目根）；项目已保存（有 `.sedaproj` 路径） | 项目尚未保存，请先保存项目 |
| 新建文件夹 | 节点为项目根或文件夹 | 仅项目或文件夹可创建子文件夹 |
| 重命名 | 非项目根节点 | 项目名称请使用“项目属性”修改 |
| 从项目移除 | 非项目根节点 | 项目根不能移除 |
| 删除文件并从项目移除 | Schematic 节点且磁盘文件存在 | 文件不存在或节点不是原理图 |
| 打开 / 切换到标签页 | Schematic 节点且文件存在，或允许创建空白图纸 | 文件缺失，请先重新定位或创建空白图纸 |
| 关闭图纸标签页 | Schematic 节点且对应上下文已打开 | 该图纸未打开 |
| 保存 | Schematic 节点且对应上下文已打开 | 该图纸未打开 |
| 另存为… | Schematic 节点且对应上下文已打开 | 该图纸未打开 |
| 重新定位文件… | Schematic 节点且文件缺失 | 仅缺失文件时需要重新定位 |
| 创建空白图纸 | Schematic 节点且文件缺失 | 文件已存在 |
| 在资源管理器中显示 | 文件或所在目录存在 | 路径不存在 |
| 复制文件路径 | Schematic 节点且相对路径非空 | 该节点没有文件路径 |
| 保存项目 | 项目已打开 | 未打开项目 |
| 全部保存 | 项目已打开且至少有一个脏文档或项目脏 | 没有需要保存的修改 |
| 关闭项目 | 项目已打开 | 未打开项目 |
| 全部展开 / 全部折叠 | 树中存在可展开节点 | — |
| 刷新 | 项目已打开 | 未打开项目 |

#### 5.6.4 新建原理图

1. 右键项目根、文件夹或原理图节点，选择“新建原理图”（原理图节点时新建到其父节点）。
2. 弹出 `新建原理图` 对话框：
   - **名称**：必填，默认 `SheetN`（N 为当前同级下未占用的最小序号）；
   - **位置**：只读，显示目标文件夹在项目中的路径；
   - **文件名**：只读预览，由名称自动生成，例如 `sheets/power.json`；
   - 按钮：`创建` / `取消`。
3. 名称校验：
   - 去除首尾空白后不能为空；
   - 长度不超过 64 个字符；
   - 不允许控制字符与 `\ / : * ? " < > |`；
   - 同一父节点下名称大小写不敏感唯一。
4. 文件名生成：
   - 空格替换为 `_`；
   - 保留中文、字母、数字、`-`、`_`；
   - 去除非法字符；若结果为空则使用 `sheet`；
   - 追加 `.json`；
   - 目标根目录默认为 `<项目目录>/sheets/`，文件夹节点会映射为对应子目录。
5. 若目标文件已存在：
   - 弹出冲突对话框，提供 `改名` / `覆盖` / `取消`；
   - 覆盖需二次确认，并明确提示原文件将被清空；
   - 默认按钮为 `改名`。
6. 若项目尚未保存：
   - 弹出提示“请先保存项目，再添加原理图”，提供 `保存项目` / `取消`；
   - 保存成功后继续创建流程。
7. 创建成功：
   - 向项目模型插入 Schematic 节点并分配新 `id`；
   - 标记项目为脏（若项目文件未自动保存）；
   - 创建 `DOCUMENT_CONTEXT`，调用 `editor.new_file()` 并 `set_file_path(absolute_path)`；
   - 打开标签页并激活；
   - 文件在首次保存时写入；若创建对话框选择“立即写入”，则先写入空文档 v2。
8. 创建失败（权限不足、磁盘错误、目录不可写）：
   - 不插入节点、不创建标签页；
   - 弹出错误对话框，保留原项目状态。

#### 5.6.5 新建文件夹

1. 右键项目根或文件夹，选择“新建文件夹”。
2. 弹出轻量输入对话框（名称 + 位置），或直接在树中插入“新建文件夹”节点并进入内联编辑。
3. 名称校验同 5.6.4。
4. 创建后：
   - 插入 Folder 节点，展开父节点；
   - 项目标记为脏；
   - 自动进入重命名内联编辑，便于立即修改默认名称；
   - 文件夹不创建磁盘目录，直到其下第一张原理图保存时按需创建。

#### 5.6.6 重命名

1. 右键节点选择“重命名”，或选中节点后按 `F2`。
2. 默认使用树视图内联编辑：
   - 编辑框预填当前名称并全选；
   - `Enter` 提交，`Esc` 取消，失焦时按“提交”处理。
3. 提交时校验：
   - 非空、长度、非法字符、同级唯一性同 5.6.4；
   - 校验失败：弹出提示，编辑框保持打开并重新全选，不修改模型。
4. 校验通过：
   - 更新节点 `name`；
   - 项目标记为脏；
   - 若对应文档已打开，更新 `DOCUMENT_CONTEXT::display_name`、标签页标题与窗口标题（若为活动文档）；
   - **不修改文件路径、磁盘文件名与节点 `id`**。
5. 如需修改文件名或移动文件，使用“另存为”或后续“移动”功能；重命名仅影响显示名。

#### 5.6.7 从项目移除

1. 右键节点选择“从项目移除”。
2. 若节点为文件夹且包含子节点：
   - 确认对话框显示将移除的图纸/文件夹数量；
   - 明确说明“仅从项目移除，不删除磁盘文件”。
3. 若子树中存在已打开文档：
   - 依次对每个脏文档执行“保存 / 不保存 / 取消”流程；
   - 任一选择“取消”，整个移除操作中止，项目树与标签页保持不变。
4. 确认后：
   - 关闭子树内所有已打开上下文；
   - 从项目模型删除节点（含子树）；
   - 项目标记为脏；
   - 不删除任何磁盘文件；
   - 焦点移动到父节点；若关闭了活动文档，激活相邻标签页。
5. 项目根节点不提供该菜单项。

#### 5.6.8 删除文件并从项目移除

1. 右键 Schematic 节点选择“删除文件并从项目移除”，或按 `Shift+Delete`。
2. 前置检查：
   - 文件必须存在且可写；
   - 若文件只读、被占用或无权限，菜单项灰显或在确认前弹出错误。
3. 危险确认对话框：
   - 标题“删除文件”；
   - 显示图纸名称与绝对路径；
   - 文案明确“此操作会永久删除磁盘文件，无法撤销”；
   - 按钮 `删除` / `取消`，默认按钮为 `取消`，`删除` 使用危险色。
4. 若该图纸已打开：
   - 先执行关闭流程（含脏文档保存/丢弃/取消）；
   - 用户取消或保存失败则中止删除。
5. 执行删除：
   - 调用 `QFile::remove`；
   - 删除成功后再从项目模型移除节点；
   - 删除失败则保留节点并弹出错误（权限、占用、路径不存在）。
6. 删除后：
   - 项目标记为脏；
   - 若删除的是活动文档，激活相邻标签页；没有标签页时显示空白占位；
   - 焦点移动到相邻节点。

#### 5.6.9 打开 / 激活 / 关闭图纸

**打开 / 激活**

- 未打开且文件存在：创建上下文并打开标签页。
- 已打开：直接切换到对应标签页，不重新加载文件。
- 文件缺失：弹出三选一对话框：
  - `创建空白图纸`：在目标路径创建空文档并打开；
  - `重新定位文件…`：选择已有 `.json` 文件并更新节点路径；
  - `取消`：不做任何修改。
- 文件存在但解析失败：弹出错误，保留节点，不创建上下文。

**关闭图纸标签页**

- 与中央标签页关闭按钮行为一致（见 6.7）。
- 右键关闭后台标签页时：
  - 不改变当前活动标签页（除非关闭的是活动标签页）；
  - 脏文档仍逐个提示；
  - 关闭后项目树该节点恢复为“未打开”样式。

#### 5.6.10 保存 / 另存为

**保存**

- 仅对已打开上下文启用。
- 即使该图纸不是当前活动标签页，也直接保存该上下文，不强制切换标签页。
- 保存成功后更新该标签页脏标记与项目树节点状态。
- 若上下文没有文件路径（例如临时新建），自动转为“另存为”。

**另存为**

1. 默认目录为项目 `sheets/` 目录，默认文件名为当前名称。
2. 路径校验：
   - 新路径不得与项目中其他 Schematic 节点的路径重复；
   - 建议限制在项目目录内；若用户选择项目外路径，弹出警告并要求确认“作为外部图纸保存”；
   - 扩展名统一为 `.json`。
3. 保存成功后：
   - 更新 `EditorController::file_path`；
   - 更新节点相对路径（项目内）或标记为外部路径；
   - 更新标签页 tooltip 与项目树；
   - 项目标记为脏。
4. 保存失败：保留原路径与文件，弹出错误。

#### 5.6.11 在资源管理器中显示 / 复制文件路径

**在资源管理器中显示**

- 文件存在：打开系统文件管理器并选中该文件；
- 文件缺失但父目录存在：打开父目录；
- 父目录也不存在：弹出错误提示。

建议封装跨平台工具函数：

```cpp
void reveal_in_file_manager(const QString& absolute_path);
```

- Windows：`explorer.exe /select,"<path>"`；
- macOS：`open -R "<path>"`；
- Linux：打开父目录（`QDesktopServices::openUrl`）。

**复制文件路径**

- 将绝对路径写入系统剪贴板；
- 状态栏提示“已复制路径：<path>”；
- 文件缺失时仍允许复制，便于用户排查。

#### 5.6.12 重新定位文件 / 创建空白图纸

**重新定位文件**

1. 仅对文件缺失的 Schematic 节点启用。
2. 打开文件选择对话框，过滤 `SimpleEDA (*.json)`。
3. 校验：
   - 文件必须能成功解析为 v2 原理图；
   - 新路径不得与项目中其他节点重复；
   - 计算相对项目文件的路径；若在项目目录外，警告并要求确认。
4. 更新节点路径并保存项目。
5. 若该节点已有打开上下文（理论上文件缺失时不会打开），先关闭旧上下文再按新路径打开。

**创建空白图纸**

1. 二次确认“将在 <path> 创建空白原理图”。
2. 按需创建父目录。
3. 写入空文档 v2。
4. 成功后打开该图纸；若写入失败，保留缺失状态并提示错误。
5. 若创建前发现文件已被其他程序创建，则直接尝试打开该文件。

#### 5.6.13 项目属性 / 保存项目 / 关闭项目

**项目属性…**

- 显示：项目名称（可编辑）、项目文件路径（只读）、项目目录（只读）、图纸数量、文件夹数量。
- 保存后：
  - 更新项目名称与窗口标题；
  - 项目标记为脏；
  - 不改变各图纸路径。

**保存项目**

- 项目有路径：直接写入 `.sedaproj`；
- 项目无路径：弹出“另存为项目”对话框，选择 `.sedaproj` 路径；
- 保存成功后清除项目脏标记，但不清除各图纸自身的脏标记。

**关闭项目**

- 与 `File -> 关闭项目` 一致（见 6.8）：
  - 逐个处理打开的脏文档；
  - 任一取消则中止关闭；
  - 项目元数据脏时提示保存项目；
  - 关闭所有标签页并清空项目树。

#### 5.6.14 空白区域菜单

- 新建原理图 / 新建文件夹：目标父节点为项目根。
- 全部展开 / 全部折叠：遍历树模型设置展开状态。
- 刷新：
  - 重新检查所有 Schematic 节点的文件是否存在；
  - 更新 `MissingFileRole`；
  - 不重新加载已打开文档内容；
  - 用于处理外部文件被创建、移动或删除的情况。

#### 5.6.15 键盘快捷键

| 操作 | 快捷键 |
| --- | --- |
| 打开/激活选中图纸 | `Enter` 或双击 |
| 重命名 | `F2` |
| 从项目移除（不删文件） | `Delete` |
| 删除文件并从项目移除 | `Shift+Delete` |
| 展开/折叠 | `Left` / `Right` |
| 上下文菜单 | `Shift+F10` 或菜单键 |
| 刷新项目树 | `F5` |

`Delete` 默认是“从项目移除”，不删除磁盘文件；真正的文件删除必须使用 `Shift+Delete` 或菜单中的危险项，降低误删风险。

#### 5.6.16 反馈、错误与焦点

- 成功操作：状态栏显示简短结果，例如“已创建原理图 DCDC”“已从项目移除 3 个节点”。
- 失败操作：使用 `QMessageBox::critical` 或 `warning`，必须说明失败原因与文件路径。
- 破坏性操作：确认对话框默认焦点放在安全按钮（取消/不删除）上。
- 操作完成后焦点策略：
  - 新建：焦点进入新节点并打开对应标签页；
  - 重命名：焦点回到重命名后的节点；
  - 移除/删除：焦点移动到下一个同级节点，没有则移动到父节点；
  - 关闭活动标签页：激活相邻标签页。
- 所有菜单命令必须幂等或可安全重试；失败时不得留下“项目树已改、磁盘未改”的半完成状态（先完成磁盘操作，再更新模型，或提供回滚）。

#### 5.6.17 面板与主窗口的命令接口

为避免为每个菜单项增加一个信号，建议统一为命令枚举：

```cpp
enum class PROJECT_TREE_COMMAND {
    Open,
    Activate,
    Close,
    Save,
    SaveAs,
    NewSchematic,
    NewFolder,
    Rename,
    RemoveFromProject,
    DeleteFile,
    RevealInExplorer,
    CopyPath,
    Relocate,
    CreateBlank,
    ProjectProperties,
    SaveProject,
    SaveAll,
    CloseProject,
    Refresh,
    ExpandAll,
    CollapseAll,
};

signals:
    void command_requested(PROJECT_TREE_COMMAND command, std::uint64_t node_id);
```

职责划分：

- `PROJECT_TREE_PANEL`：负责菜单构建、启用状态判断、收集用户输入、发出命令；
- `MainWindow` / `ProjectController`：负责执行命令、调用 `DocumentManager`、修改项目模型、弹确认框；
- `PROJECT_TREE_MODEL`：仅负责展示与角色数据，不直接操作磁盘或文档。

菜单启用状态通过模型角色计算：

```cpp
struct ProjectNodeFlags {
    bool is_project_root = false;
    bool is_folder = false;
    bool is_schematic = false;
    bool is_open = false;
    bool is_dirty = false;
    bool file_exists = false;
    bool file_writable = false;
    bool project_saved = false;
};
```

#### 5.6.18 右键菜单测试用例

- 项目根菜单包含“保存项目 / 项目属性 / 关闭项目”，不包含“重命名 / 删除”。
- 文件夹菜单包含“新建原理图 / 新建文件夹 / 从项目移除”。
- 未打开原理图菜单包含“打开”，不包含“保存 / 关闭标签页”。
- 已打开且脏的原理图菜单中“保存”可用，“关闭图纸标签页”触发脏文档提示。
- 缺失文件的原理图菜单包含“重新定位文件 / 创建空白图纸”，不包含“打开”。
- 项目未保存时“新建原理图”灰显，并提示先保存项目。
- 新建原理图名称重复时拒绝提交；文件名冲突时提供改名/覆盖/取消。
- 重命名重复名称时保持编辑状态，不修改模型。
- 文件夹子树含脏文档时，“从项目移除”选择取消后，项目树与标签页均不变。
- 删除文件失败（只读/占用）时节点保留，弹出错误。
- `Shift+Delete` 触发删除文件确认，`Delete` 仅从项目移除。
- 空白区域右键菜单仅包含新建、展开/折叠、刷新。
- 在资源管理器中显示与复制路径在文件缺失时按 5.6.11 的降级规则处理。

---

## 6. 关键流程

### 6.1 启动

1. 创建 `DOCUMENT_MANAGER`；
2. 创建全局 `ToolController`，初始无编辑器或绑定临时上下文；
3. 创建“未命名项目 + 未命名图纸”上下文，打开一个空白标签页；
4. 左侧项目树显示“未命名项目”及“未命名图纸”；
5. 用户可直接绘图，保存时走“另存为项目/图纸”流程。

### 6.2 打开项目

1. `File -> 打开项目` 选择 `.sedaproj`；
2. 解析项目 JSON，校验结构；
3. 构建项目树模型；
4. 根据 `active_sheet` 打开对应图纸：
   - 文件存在：`EditorController::open_file()`；
   - 文件不存在：提示“创建空白图纸 / 定位文件 / 取消”；
5. 激活该上下文；
6. 更新窗口标题为 `项目名 - 图纸名[*] - SimpleEDA`。

### 6.3 双击图纸节点

1. 项目树发出 `schematic_activation_requested(sheet_id)`；
2. `DocumentManager::find_by_sheet(sheet_id)`：
   - 已打开：直接激活对应标签页；
   - 未打开：解析绝对路径，创建上下文和画布，插入标签页；
3. 执行活动上下文切换流程（见 6.4）。

### 6.4 活动上下文切换

`MainWindow::activate_context(DOCUMENT_CONTEXT* context)` 固定顺序：

1. 若存在进行中的工具动作，先取消并切回选择工具；
2. `m_tools.set_editor(&context->editor())`；
3. `m_general_property_panel->bind_editor(&context->editor())`；
4. `m_netlist_panel->bind_editor(&context->editor())`；
5. `m_selection_filter_panel->set_filter(context->editor().filter())`；
6. `m_view_port_panel->setData(context->canvas()->viewport_state())`；
7. `m_document_tabs->setCurrentWidget(context->canvas())`（期间用 `QSignalBlocker` 防重入）；
8. 更新窗口标题、撤销/重做动作可用状态、状态栏当前图纸名；
9. 画布 `setFocus()` 并 `update()`。

### 6.5 新建原理图

1. 项目树右键“新建原理图”；
2. 输入名称（默认 `Sheet1`）；
3. 生成相对路径 `sheets/<sanitized-name>.json`；
4. 若文件已存在，提示覆盖或改名；
5. 在项目模型中插入节点，分配 `id`；
6. 创建上下文，`editor.new_file()`，并 `set_file_path(absolute)`；
7. 打开标签页并激活；
8. 首次保存时写入图纸文件。

### 6.6 重命名 / 移除 / 删除

> 右键菜单的完整结构、启用条件、确认文案与失败处理见 5.6。

- 重命名：只改显示名，不改文件路径与 `sheet_id`；更新标签页标题。
- 从项目移除：从项目树删除节点；若图纸已打开，先关闭标签页（按未保存流程处理）；**不删除磁盘文件**。
- 删除文件：二次确认后删除磁盘文件，再从项目移除；已打开的上下文必须先关闭。
- 删除当前活动图纸后，自动激活相邻图纸；若无图纸，显示空白占位页。

### 6.7 关闭标签页

1. 若 `editor.is_dirty()`，弹出 `保存 / 不保存 / 取消`；
2. 保存：
   - 有路径：`save_file()`；
   - 无路径：弹出保存对话框；
3. 取消：中止关闭；
4. 确认关闭后：
   - 取消该上下文中的活动工具；
   - 从 `QTabWidget` 移除并销毁画布；
   - 销毁上下文；
   - 若关闭的是活动文档，激活相邻标签页；
   - 项目树节点保留，只更新“已打开”状态。

### 6.8 关闭项目 / 关闭窗口

1. 遍历所有打开的上下文；
2. 对每个脏文档逐个提示；
3. 任一用户选择“取消”，中止整个关闭流程；
4. 全部处理完后关闭所有标签页、卸载项目树；
5. 若项目元数据有修改，提示保存项目文件；
6. 关闭主窗口。

### 6.9 保存 / 全部保存

- `保存`：保存当前活动图纸；
- `全部保存`：遍历所有脏上下文逐个保存；
- `保存项目`：保存 `.sedaproj`；
- `全部保存` 建议同时保存项目文件（若项目脏）；
- 新建图纸若尚未有文件路径，保存时使用项目目录下的预定路径。

### 6.10 打开单个原理图（兼容现有功能）

`File -> 打开原理图`：

- 若当前没有项目：创建一个临时项目（名称取文件名），把该图纸作为唯一节点加入树；
- 若当前已有项目：以“外部图纸”临时分组加入项目树，不写入项目文件；
- 打开为标签页，不覆盖当前项目中的其他图纸。

---

## 7. 关键技术改造

### 7.1 ToolController 可重定向

现状：

```cpp
class ToolController {
    EditorController& m_editor;
};
```

改为：

```cpp
class ToolController {
public:
    explicit ToolController(EditorController* editor = nullptr, QObject* parent = nullptr);
    EditorController& editor() { return *m_editor; }
    void set_editor(EditorController* editor) { m_editor = editor; }
private:
    EditorController* m_editor = nullptr;
};
```

注意：

- 所有动作的 lambda 已经捕获 `this` 并通过 `editor()` 取编辑器，改为指针后天然支持切换；
- 切换文档前必须取消当前工具动作，避免上一个文档的半成品预览作用到新文档；
- `ToolController` 的 `SNAP_SETTINGS` 仍为全局设置（与现有配置持久化一致）。

### 7.2 面板重绑定

`GENERAL_PROPERTY_PANEL`：

```cpp
void bind_editor(EditorController* editor);
```

实现要点：

- 保存 `QMetaObject::Connection` 列表；
- `bind_editor` 先断开旧连接，再连接新编辑器的 `document_changed` / `selection_changed`；
- 绑定后立即 `refresh()`；
- `m_editor` 改为指针，所有使用处判空。

`NETLIST_PANEL`：

- 同样增加 `bind_editor(EditorController*)`；
- 绑定后立即 `refresh()`；
- ERC/DRC 按钮始终作用于当前活动编辑器。

`SELECTION_FILTER_PANEL`：

- 增加 `set_filter(const SELECTION_MASK&)` 与 `filter()`；
- 切换文档时把活动编辑器的筛选掩码同步到面板；
- 面板 `filter_changed` 信号转发给当前活动编辑器。

`COMPONENT_LIBRARY_PANEL`：

- 继续持有全局 `ToolController&`，无需重绑定；
- 放置器件时通过 `ToolController::editor()` 自动落到活动文档。

`VIEWPORT_PROPERTY_PANEL`：

- 不持有编辑器；
- 切换文档时由 MainWindow 把活动画布的 `viewport_state()` 推送进去；
- 仅活动画布的 `view_changed` 更新该面板。

### 7.3 画布与 GL 上下文

每个 `DOCUMENT_CONTEXT` 创建一个 `CANVAS_SHOW`，作为 `QTabWidget` 页面。

要点：

- 画布不重新父子化、不销毁重建，标签切换只是显示/隐藏，`QOpenGLWidget` 上下文可保留；
- 中央 Dock 内容从单个画布改为 `QTabWidget`，仍需 `ForceNoScrollArea`；
- 隐藏页面不会持续重绘，切换时调用 `update()`；
- 每个画布保留独立缩放/平移状态，切换图纸后视图不丢失；
- 首次显示时如果 `resizeGL` 尚未初始化视图，沿用现有 `m_view_initialized` 逻辑。

### 7.4 剪贴板与撤销栈

- 撤销栈：每个 `EditorController` 自带 `CommandHistory`，天然按文档隔离；
- 撤销/重做菜单动作改为转发到活动上下文；
- 剪贴板：
  - 方案 A（推荐，后续增量）：把剪贴板快照提升为 `CLIPBOARD_SERVICE`，由 `DocumentManager` 持有，实现跨图纸复制粘贴；
  - 方案 B（本轮可接受）：保留 `EditorController` 内的剪贴板，仅支持同一图纸内复制粘贴，文档中明确标注限制。

本轮建议先采用方案 B，避免一次性扩大改动面；跨图纸粘贴在 Phase 3 实现。

### 7.5 动作与窗口状态

需要在切换活动文档时同步：

- 撤销/重做：`m_editor.can_undo()/can_redo()` → 动作 enabled；
- 窗口标题：`项目名 - 图纸名[*] - SimpleEDA`；
- `setWindowModified(active->is_dirty())`；
- 状态栏：当前图纸名、缩放、坐标、网格；
- 保存/另存为：始终作用于活动文档；
- 关闭全部、全部保存：作用于所有上下文。

### 7.6 信号路由与活动画布守卫

每个画布都会发出 `coordinates_changed`、`view_changed`。MainWindow 连接时必须判断是否为活动画布，避免非活动画布（例如后台刷新）覆盖状态栏：

```cpp
connect(canvas, &CANVAS_SHOW::coordinates_changed, this,
        [this, context](double x, double y) {
            if (m_documents->active() != context) return;
            m_status_bar->update_coordinates({x, y});
        });
```

同理处理 `view_changed`。

---

## 8. 分阶段实施计划

### Phase 0：单文档上下文化（不改变行为）

目标：把 `MainWindow` 中的 `m_editor/m_canvas` 收敛到 `DOCUMENT_CONTEXT`，仍然只支持一个文档。

改动：

- 新增 `DOCUMENT_CONTEXT`；
- `MainWindow` 持有 `std::unique_ptr<DOCUMENT_CONTEXT>`；
- 面板/工具改为从上下文取编辑器；
- 所有现有测试保持通过。

验收：

- 单文档新建/打开/保存/撤销/属性/网表行为与现在完全一致；
- 137 项测试通过。

### Phase 1：项目模型 + 项目树 + 多标签页

目标：支持打开项目、展示树、双击打开多个图纸。

改动：

- 新增 `core/project.*`、`core/io/project_json.*`；
- 新增 `PROJECT_TREE_PANEL`、`PROJECT_TREE_MODEL`；
- 左侧新增“项目”标签页；
- 中央改为 `QTabWidget`；
- 新增 `DOCUMENT_MANAGER`。

验收：

- 打开包含 2 个以上图纸的项目，树正确显示；
- 双击不同节点可打开多个标签页；
- 切换标签页不会丢失各自视图状态。

### Phase 2：面板/工具重绑定与文档生命周期

目标：切换文档时属性、网表、工具、撤销状态全部正确跟随。

改动：

- `ToolController::set_editor`；
- `GENERAL_PROPERTY_PANEL::bind_editor`；
- `NETLIST_PANEL::bind_editor`；
- `SELECTION_FILTER_PANEL::set_filter`；
- 关闭标签页/项目/窗口的逐文档确认；
- 全部保存。

验收：

- 在 A 图选中器件，切到 B 图属性面板显示 B 图内容；
- 在 A 图撤销不会影响 B 图；
- 关闭多个脏文档时逐个提示，取消可中止；
- 全部保存后所有标签页脏标记清除。

### Phase 3：项目编辑体验

目标：达到可日常使用的项目工作流。

改动：

- 新建/重命名/移除/删除节点；
- 项目树右键菜单（完整交互见 5.6）；
- 文件缺失处理；
- 打开项目时恢复上次活动图纸；
- 项目/图纸视图状态持久化（可选）；
- 跨图纸剪贴板（可选）；
- 拖拽排序/移动文件夹（可选）。

验收：

- 项目树可完整管理图纸；
- 外部删除文件后树上有明确提示；
- 重启应用后能恢复项目结构与上次活动图纸（若实现持久化）。

---

## 9. 测试计划

### 9.1 核心层测试

新增 `qa/core/project_json_test.cpp`：

- 项目 JSON 往返序列化/反序列化；
- 重复节点 ID 被拒绝；
- `next_node_id` 小于最大 ID 被拒绝；
- `active_sheet` 指向不存在节点被拒绝；
- 路径逃逸（`../`）被拒绝；
- 文件夹嵌套结构往返正确；
- 未知 `format_version` 被拒绝。

### 9.2 文档管理器测试

新增 `qa/document_manager_test.cpp`（Qt offscreen）：

- 打开同一路径两次只创建一个上下文；
- 按 `sheet_id` 查找已打开上下文；
- 关闭活动上下文后自动激活相邻上下文；
- `close_all` 遇到取消返回 false 且不关闭任何文档；
- `save_all` 只保存脏文档；
- 脏标记传播到 `context_dirty_changed`。

### 9.3 面板重绑定测试

扩展现有面板测试：

- `GENERAL_PROPERTY_PANEL::bind_editor` 后刷新为新文档的选择；
- 旧文档信号不再触发面板刷新；
- `NETLIST_PANEL::bind_editor` 后网表内容来自新文档；
- `SELECTION_FILTER_PANEL::set_filter` 正确同步复选框状态。

### 9.4 项目树测试

新增 `qa/dialogs/project_tree_panel_test.cpp`：

- 项目加载后树节点数量/层级正确；
- 双击 Schematic 节点发出正确的 `sheet_id`；
- 双击 Folder 节点只展开/折叠；
- 脏文档节点显示 `DirtyRole`；
- 已打开文档节点显示 `OpenRole`；
- 文件缺失节点显示 `MissingFileRole`。

### 9.5 手动验收

1. 新建项目，创建 3 张图纸，分别绘制不同内容；
2. 在 3 个标签页之间切换，确认画布、缩放、属性、网表、撤销状态互不干扰；
3. 在 A 图修改但不保存，切到 B 图，A 标签显示 `*`，项目树节点有脏标记；
4. 关闭 A 标签，选择“取消”，标签保留；选择“保存”，文件写入且脏标记清除；
5. 关闭项目，多个脏文档逐个提示；
6. 重新打开项目，树结构与活动图纸正确；
7. 外部删除一张图纸文件后重新打开项目，节点显示缺失状态并可选择重新创建；
8. 打开单个 `.json` 原理图，不破坏当前项目。

---

## 10. 风险与对策

| 风险 | 说明 | 对策 |
| --- | --- | --- |
| 多 `QOpenGLWidget` 上下文资源 | 每个图纸一个画布，打开很多图纸时 GL 资源增加 | 限制同时打开数量（如 8 个）或后续改为延迟创建画布 |
| 面板信号串扰 | 后台文档信号仍可能触发面板刷新 | `bind_editor` 断开旧连接；画布信号加活动守卫 |
| 工具动作跨文档残留 | 正在画线时切换文档，预览/事务落到错误文档 | 切换前强制取消当前动作并回到选择工具 |
| 重复打开同一文件 | 同一路径被多个上下文编辑，互相覆盖 | 以规范化绝对路径去重，已打开则直接激活 |
| 项目路径非法 | 项目文件引用项目目录外文件 | 加载时校验并拒绝 `..` 逃逸 |
| 关闭流程复杂 | 多文档脏状态、保存失败、取消 | 统一由 `DocumentManager::close_all` 串行处理，任一失败即中止 |
| 撤销状态不同步 | 切换文档后撤销按钮仍反映旧文档 | 活动切换时统一刷新动作状态 |
| 项目树与打开状态不一致 | 文档打开/关闭、重命名后树未更新 | 所有状态变化经 `DocumentManager` 信号驱动模型更新 |
| 文件被外部修改 | 磁盘文件在打开期间被其他程序改写 | 本轮暂不处理，后续可加“文件已变更”提示与重新加载 |
| 新建图纸路径冲突 | 同名文件已存在 | 新建时检查并提示覆盖/改名 |

---

## 11. 文件与模块改动清单

### 11.1 新增文件

| 文件 | 说明 |
| --- | --- |
| `core/project.h` / `core/project.cpp` | 项目与节点模型、树操作、路径解析 |
| `core/io/project_json.h` / `core/io/project_json.cpp` | `.sedaproj` 读写与校验 |
| `schematic/document_context.h` / `.cpp` | 单图纸上下文 |
| `schematic/document_manager.h` / `.cpp` | 多文档生命周期与活动文档 |
| `dialogs/project_tree_panel.h` / `.cpp` | 左侧项目树面板 |
| `dialogs/project_tree_model.h` / `.cpp` | 项目树 `QAbstractItemModel` |
| `resource/icon/project.svg`、`folder.svg`、`schematic.svg` | 项目树图标 |

### 11.2 修改文件

| 文件 | 改动 |
| --- | --- |
| `schematic/mainwindow.h` / `.cpp` | 移除单文档成员；接入 `DOCUMENT_MANAGER`、`QTabWidget`、项目树；动作改为作用于活动上下文；新增项目菜单 |
| `schematic/tool_manager.h` / `.cpp` | `EditorController&` 改为可重定向指针 + `set_editor` |
| `schematic/editor_controller.h` / `.cpp` | 增加 `filter()`、`set_file_path()` 等少量 API |
| `dialogs/general_property_panel.h` / `.cpp` | `bind_editor`，信号断开/重连 |
| `dialogs/netlist_panel.h` / `.cpp` | `bind_editor`，刷新当前文档 |
| `dialogs/selection_filter_panel.h` / `.cpp` | `set_filter` / `filter` |
| `view/canvas.h` / `.cpp` | 保持构造参数不变；确认多实例下的初始化与活动守卫 |
| `schematic/CMakeLists.txt`、`qa/CMakeLists.txt` | 加入新增源文件与测试 |

---

## 12. 验收标准

- [ ] 一个项目可包含多张原理图，项目树正确展示层级与名称。
- [ ] 双击项目树中的图纸节点可打开/激活对应标签页。
- [ ] 中央标签页支持切换、关闭、拖动排序；每个图纸的缩放/平移状态独立保留。
- [ ] 切换图纸后，右侧属性面板、网表、选择筛选器显示当前活动图纸内容。
- [ ] 每个图纸的撤销/重做、选择、脏标记相互独立。
- [ ] 关闭脏图纸、关闭项目、关闭窗口均能逐个提示保存/不保存/取消。
- [ ] 全部保存可保存所有脏图纸与项目文件。
- [ ] 项目文件使用相对路径，加载时校验重复 ID、失效路径与路径逃逸。
- [ ] 打开单张 `.json` 原理图的现有功能保持可用。
- [ ] 新增核心/UI 测试通过，现有 137 项测试不回归。

---

## 13. 后续扩展方向

1. **层次化图纸**：Sheet Symbol 作为父图纸中的特殊实体，`Port` 与子图纸端口建立映射，形成真正的层次结构。
2. **跨图纸网络推导**：在 `derive_netlist` 之上增加层次端口映射，把子图纸网络提升到父图纸。
3. **项目级 ERC/BOM**：遍历所有图纸汇总位号、网络与规则检查结果。
4. **跨图纸复制粘贴**：把剪贴板提升为项目级服务，粘贴时重新映射对象 ID 与位号。
5. **项目模板与最近项目**：新建项目时选择模板，启动页展示最近项目。
6. **自动保存与恢复**：定时快照与崩溃恢复。
