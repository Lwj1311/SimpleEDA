# 符号库编辑器技术方案

> 相关文档：`shape-model-design.md`（图元契约与穷尽性）、`scalability-analysis.md`（规模与 body 归属）、`development-roadmap.md`（合并后的开发计划）。
>
> 目标：新增一套独立的"符号库"编辑能力——独立窗口、独立画布，画布上可放几何图元与引脚，一个符号可含多个 section（多单元），符号分普通/电源/端口/图框四类，每个图元可独立配色，保存为 `.sedalib`；打开即加载整个库。
>
> 本文只做设计与影响面分析，不含实现代码。

## 0. 已确认的设计前提

| 项 | 结论 |
| --- | --- |
| section 语义 | **多单元（multi-unit）**，如 LM358 的两个运放 + 电源单元；不做 De Morgan 备用图形 |
| 符号类型 | 区分**同质（homogeneous）**与**异质（heterogeneous）**，见 2.1 |
| 符号类别 | 四类：**普通符号 / 电源符号 / 端口符号 / 图框符号**，见 2.5 |
| 文件扩展名 | `.sedalib` |
| 文件内容 | **符号集合**：一个文件含 1..N 个符号；**打开即加载整库** |
| 库格式 | **独立一套**：不复用 `simpleeda-component-library`，也不复用 `simpleeda-schematic` |
| 图元配色 | **符号要多色**：每个图元自带颜色与线宽 |
| 后缀样式 | 字母 `U1A` / 数字 `U1-1`，按符号可配 |
| 同质重排 | 同质符号删除中间单元后**压缩重排**（A/B/D → A/B/C） |
| 后缀回溯 | **不回溯**：改样式只影响新放置的实例，已有实例需"重新注解"才更新 |
| 拍平导出 | 导出**整个库**（受格式能力限制的类别跳过并提示，见 6.1） |

## 1. 范围

**做**

- 独立的符号编辑窗口（不占用原理图标签页，不复用项目树）。
- 独立画布：无图框、无标题栏，原点在正中，按内容自适应视图。
- 几何图元：直线、矩形、圆、圆弧、折线、样条、点，**每个图元独立样式**。
- 引脚：端点位置、朝向、长度、编号、名称、电气类型。
- 一个符号多个 section（多单元），同质/异质两类，可 tab 切换编辑。
- 四类符号（普通/电源/端口/图框），新建时选择类别。
- 库文件 `.sedalib`：一个文件含多个符号；打开即全部载入符号树。
- 放置到原理图：第一阶段就生成并显示 `U1A` / `U1-1` 形式的位号。
- 拍平导出为扁平模板库。

**不做（本阶段）**

- De Morgan 备用图形（同一引脚集的多套 body 变体）。
- 同质符号的"单元交换"（swap units）交互。
- ERC/BOM 对"整颗器件是否所有单元都已放置"的完整性检查（第二阶段，见 12.3）。
- 图形布尔运算、文字标注、引脚自动对齐/自动收拢。
- 与外部工具（KiCad/Altium）符号格式互转。

## 2. 名词与假设

### 2.1 section、同质与异质

一个 section 是一个**可独立实例化的图形单元**，拥有自己的 body 图元、引脚集和名字。

| 类型 | 定义 | 判据 | 典型例子 |
| --- | --- | --- | --- |
| **同质**（homogeneous） | 各 section 图形与引脚集合完全相同，只是"第几个"不同 | 引脚编号/名称集合一致，body 可复用 | 74HC00 四路与非门、四运放 TL074 |
| **异质**（heterogeneous） | 各 section 图形或功能不同，不能随意互换 | 引脚集合或 body 不同 | LM358（两个运放 + 电源）、带 bank 的 MCU |

影响面：

| 行为 | 同质 | 异质 |
| --- | --- | --- |
| 放置时选 unit | 可自动挑空单元，用户只需选"要放几个" | 必须指明放哪个 section（图形不同） |
| 编辑器新增 section | 默认复制 section 0 的 body 与引脚，只换编号 | 空白画布，手工绘制 |
| 删除中间单元 | **压缩重排**：剩余单元重新编号 A/B/C... | 不重排，保留原名 |
| 单元交换（后续） | 允许，交换后网络不变 | 不允许自动交换 |
| 完整性校验（后续） | 只查数量 | 检查关键 section 是否存在 |

**重排带来的实例一致性问题**：库内重排会改变 section 索引，而原理图里已放置的实例存的是索引。约定重排只作用于库，已放置实例的后缀需"重新注解"才更新；打开图纸时若发现 `section >= section_count`，给出告警（见 12.4）。

### 2.2 Symbol / Section / Template

| 概念 | 归属 | 作用 |
| --- | --- | --- |
| `SymbolDefinition` | `.sedalib` | 一个符号条目：类别、ID、名称、分类、位号前缀、同质标记、后缀样式、section 列表 |
| `SymbolSection` | `.sedalib` | 一个单元：带样式的 body 图元 + 引脚 |
| `COMPONENT_TEMPLATE` | 内存（现有） | 放置用的扁平视图 = Symbol 元数据 + 某一个 section 的 body/pins；增加类别与 section 标识 |

### 2.3 位号与单元归属模型

**这是本方案对原理图数据模型唯一有语义影响的改动，必须先定清楚。**

现状：`Component.reference` 是完整位号（`"R1"`），同时承担"显示文本"和"器件身份"两种职责。多单元后两者要分开：

```cpp
// core/object.h（Component 增补）
std::uint32_t section = 0;                          // 单元索引（0 起）
std::uint32_t section_count = 1;                    // 符号的单元总数，放置时拷贝
SectionSuffixStyle section_suffix = SectionSuffixStyle::Letter;  // 后缀样式，放置时拷贝
```

- **`reference` 保持"基位号"**（`"U1"`），不带单元后缀。BOM、ERC、网表按 `reference` 分组时，同一颗器件的多个单元自动归并成一行。
- **显示文本由派生函数生成**：

```cpp
// core/object.h
[[nodiscard]] std::string reference_label(const Component& component);
// section_count == 1 → 直接返回 reference（"R1"，与原行为一致）
// Letter → "U1A" "U1B" ... "U1Z" "U1AA"
// Number → "U1-1" "U1-2" ...
```

- `section_count == 1` 时**永不加后缀**，单 section 符号（电阻电容）行为与原逻辑完全一致。
- `section_count` 是放置时从符号定义拷贝的元数据，只用于渲染与校验；真实单元数以 `.sedalib` 为准。
- 显示位号的位置统一改调 `reference_label`：画布文本、属性面板、网表面板、ERC 标签。BOM/CSV 保持基位号。
- 唯一性判定按基位号：`Document::next_reference`（`core/document.cpp:356`）继续可用；多单元另加分配函数（12.1）。

### 2.4 后缀样式

| 样式 | 生成规则 | 示例 |
| --- | --- | --- |
| 字母（Letter，默认） | ASCII 递增，26 进制 | `U1A`、`U1B`、`U1Z`、`U1AA` |
| 数字（Number） | 从 1 开始的十进制，`-` 分隔 | `U1-1`、`U1-2`、`U1-8` |

- 样式是符号级属性（存 `.sedalib`），放置时拷贝到 `Component.section_suffix`。
- 改符号的后缀样式**不回溯**已有实例；需要整体更新时走"重新注解"命令。
- 数字分隔符固定为 `-`（实现时定义为常量，便于以后调整）。

### 2.5 四类符号

| 类别 | 用途 | 编辑内容 | 落到原理图的对象 | 位号 / BOM | 多 section |
| --- | --- | --- | --- | --- | --- |
| **普通符号**（part） | 常规器件（电阻、IC、连接器…） | 全部图元 + 引脚 + 多 section | `Component` + `Pin`（现有路径） | 进位号，进 BOM | 支持，同质/异质均可 |
| **电源符号**（power） | VCC / GND / +5V 等全局电源 | 图元 + **恰好 1 个电源引脚** | `Component` + 1 个 `Pin`（`electrical_type = power`） | **不进位号、不进 BOM** | 固定 1 个 |
| **端口符号**（port） | 层次图纸的输入/输出接口 | 图元 + 1 个连接点 + 方向 | `Port`（`PortDirection`） | 无位号 | 固定 1 个 |
| **图框符号**（sheet_frame） | 层次图纸的图纸符号（含入口） | 图幅矩形 + 边框入口列表 | `SheetSymbol` + `SheetEntry` 子对象 | 无位号 | 固定 1 个 |

各类别的硬约束（编辑器保存时校验，违反即拒绝）：

- 电源符号：section 内 `Pin` 数量必须为 1，且 `electrical_type == Power`；网络名取符号的 `value`（缺省时取引脚 `name`）。
- 端口符号：连接点必须为 1；`port_direction` 必填（Input / Output / Bidirectional / Passive）。
- 图框符号：必须有 1 个矩形图幅；入口（entry）绑定在矩形四条边上，位置用边长偏移表示。
- 普通符号：没有上述特殊约束，但同质符号保存时校验各 section 引脚集合一致，不一致则强制改判异质并提示。

## 3. 现状盘点：可以复用什么，卡在哪里

**可复用**

| 能力 | 位置 | 复用方式 |
| --- | --- | --- |
| 对象模型与几何 | `core/object.h`、`core/geometry.cpp` | `Entity` 已有 7 种几何图元 |
| 文档 / 索引 / 选中 | `core/document.*`、`scene.*`、`selection.*` | 每个 section 一个 `Document` + `Scene` |
| 撤销 / 重做 | `core/commands.*` | 每个 section 一条独立撤销栈 |
| 编辑器门面 | `schematic/editor_controller.*` | 增删改、剪贴板、对齐、层级全部现成 |
| 工具框架 | `schematic/tool_manager.*`、`interactions/base_action.h` | 工具可重定向到任意 `EditorController` |
| 画布 | `view/canvas.*`、`renderer.*`、`schematic_grid.*` | 网格、吸附、预览、文字叠加 |
| 属性面板 | `dialogs/general_property_panel.*` | 已支持编辑 Pin 各字段，可换绑 |
| 端口放置 | `schematic/interactions/port_place_action.*` | 端口符号放置可直接复用 |
| 图纸符号放置 | `schematic/interactions/sheet_symbol_place_action.*` | 图框符号放置可复用（含选目标图纸） |
| 缩略图 | `dialogs/component_library_panel.cpp` 的 `draw_thumbnail` | 按类别与 section 渲染 |

**不复用**：库文件 IO（`core/io/component_library_json.*`）只保留给扁平模板交换，`.sedalib` 走独立格式（第 6 节）。

**阻塞点（必须在 P0/P1 解决）**

1. `is_valid(const Pin&)` 要求 `parent_id != 0`（`core/geometry.cpp:559`），符号里的引脚没有父器件，`Document::add` 会直接拒绝（`core/document.cpp:166`）。
2. `Shape = std::variant<Line, Rectangle, Point>`（`core/object.h:122`），只有三种图元；符号 body 需要圆、弧、折线、样条。
3. `Component.body` 是 `std::vector<Shape>`，样式是对象级的，撑不起"每个图元独立配色"。
4. `EditorController` 只有 `open_file` / `new_file`（`schematic/editor_controller.cpp:69`、`:102`），没有"直接把 Document 灌进来"的入口。
5. `CANVAS_SHOW::paintGL` 无条件按 `document.page()` 画 ISO 图框（`view/canvas.cpp:106-112`），符号画布必须跳过。
6. `ToolController` 构造时一次性创建全部原理图工具，符号模式需要工具子集。
7. `Component.reference` 同时承担显示与身份，多单元必须拆分（2.3）。
8. **网络命名链里没有电源名**：`connectivity.cpp:318-350` 只按"端口 > 网络标签 > 自动 `net_N`"命名，电源符号的网络名无处落地，需要新增一条命名来源（见 6.2）。
9. **吸附锚点不认引脚**：`anchor_point`（`schematic/interactions/snap.h:53`）只处理 19 种实体里的 15 种，缺 `Pin`、`SheetSymbol`、`SheetEntry`、`NoConnect`。引脚放置工具要靠它吸附到已有引脚与图元端点，这是**功能阻塞**，不是仅一致性问题。
10. **图元契约缺位**：`geometry.cpp` 的 `type_of` / `is_valid` / `bounds` / `transformed_bounds` 用 `if constexpr` 链 + 兜底 `else` 分派，符号画布一旦引入圆/弧/折线/样条，漏改分支不会报错，会静默按 `Point` / `Text` 处理。本方案 P1（图元与样式模型）之前先完成 `shape-model-design.md` 第 1、2 阶段。

## 4. 总体架构

```text
┌────────────────────────────────────────────────────────────┐
│ SYMBOL_EDITOR_WINDOW  (QMainWindow)                        │
│                                                            │
│  工具栏: Select | Line Rect Circle Arc Polyline Spline Point | Pin │
│                                                            │
│  ┌──────────┐   ┌──────────────────────────────┐  ┌──────┐ │
│  │ 符号树    │   │   section 标签页              │  │ 属性 │ │
│  │ 普通     │   │   ┌────────┐ ┌────────┐     │  │ 面板 │ │
│  │  74HC00  │   │   │CANVAS  │ │CANVAS  │ ... │  │      │ │
│  │ 电源     │   │   │(Symbol)│ │(Symbol)│     │  │      │ │
│  │  VCC     │   │   └────────┘ └────────┘     │  │      │ │
│  │ 端口     │   └──────────────────────────────┘  └──────┘ │
│  │ 图框     │                                                │
│  └──────────┘                                                │
│  状态栏: 坐标 / 网格 / section 名 / 位号预览                │
└────────────────────────────────────────────────────────────┘
              │  一个 ToolController（共用，随 tab 重定向）
              ▼
   SYMBOL_SECTION_CONTEXT × N
     ├─ EditorController  (Document kind = Symbol, 独立撤销栈)
     └─ CANVAS_SHOW       (模式 = Symbol)
              │
              ▼
   SYMBOL_LIBRARY_MODEL  ──保存──▶  *.sedalib (整库，1..N 符号)
```

一个 section 就是一个 `EditorController` + 一个 `CANVAS_SHOW`，与 `DOCUMENT_CONTEXT`（`schematic/document_context.h:14`）同构；切换 tab 时把 `ToolController` 重定向到另一个编辑器（`MainWindow::activate_context` 已在用，`schematic/mainwindow.cpp:1139`）。

## 5. 数据模型（core，不依赖 Qt）

### 5.1 多色图元：StyledShape

```cpp
// core/object.h
// 类型清单只保留一处：Shape 由 shape-model-design.md 的 GeometryList 派生，
// 不再声明第二份 variant（见 shape-model-design.md §6.1）。
using Shape = Geometry;   // Geometry = variant<Line, Rectangle, Point, Circle, Arc, Polyline, Spline>

struct StyledShape {
    Shape shape;      // 7 种几何图元
    Style style;      // 该图元自己的颜色与线宽
    bool operator==(const StyledShape&) const = default;
};

// SymbolSection 持有 vector<StyledShape>（见 5.2）
struct SymbolSection;   // 完整定义见 5.2

struct Component {
    std::string symbol;                 // 库符号 ID（已有字段）
    // 其余元数据见 2.3；body 不再内联，实例引用共享的符号 section，见 5.4
    std::shared_ptr<const SymbolSection> section_body;
};
```

原理图文件兼容：文件**仍内联写出** `body`，每项可带可选 `"style"` 子对象，读取缺失时回退为对象级 `Object.style`，写出总带样式；`format_version` 保持 3。加载后内联 body 会进入 `SymbolRegistry` 并去重，实例只持引用（见 5.4）。

### 5.2 符号库模型

```cpp
namespace eda::core {

// 符号类别
enum class SymbolClass { Part, Power, Port, SheetFrame };
// 单元同质性
enum class UnitKind { Homogeneous, Heterogeneous };
// SectionSuffixStyle 被 Component 引用，放在 core/object.h（见 2.3）

struct SymbolPin {              // 局部坐标、无父对象
    Point2 position;
    std::string number;
    std::string name;
    PinElectricalType electrical_type = PinElectricalType::Unspecified;
    PinOrientation orientation = PinOrientation::Right;
    double length = 2.54;
};

struct SymbolSection {
    std::string name;             // "A" / "B" / "POWER" / "1"
    std::vector<StyledShape> body;
    std::vector<SymbolPin> pins;
};

// 图框符号的边框入口
enum class FrameEdge { Left, Right, Top, Bottom };
struct FrameEntry {
    std::string name;             // 对应子图纸 Port 名
    PortDirection direction = PortDirection::Input;
    FrameEdge edge = FrameEdge::Left;
    double offset = 0.0;          // 距该边起点的偏移（mm）
};

struct SymbolDefinition {
    SymbolClass symbol_class = SymbolClass::Part;
    std::string symbol_id;        // "builtin.lm358"
    std::string name;
    std::string category;
    std::string icon;
    std::string reference_prefix = "U";   // 仅 Part 使用
    std::string value;                    // Power 的网络名默认值
    std::string footprint;
    std::string manufacturer_part_number;
    std::string description;
    UnitKind unit_kind = UnitKind::Heterogeneous;         // 仅 Part 有意义
    SectionSuffixStyle suffix_style = SectionSuffixStyle::Letter;
    std::vector<SymbolSection> sections;   // 至少 1 个
    PortDirection port_direction = PortDirection::Input;  // 仅 Port
    std::vector<FrameEntry> frame_entries;                // 仅 SheetFrame
};

struct SymbolLibrary {                     // 一个 .sedalib = 一个库
    std::vector<SymbolDefinition> symbols; // 1..N
};

SymbolSection section_from_document(const Document& document);
Document section_to_document(const SymbolSection& section);

} // namespace eda::core
```

各类别复用同一个 `sections` 容器：电源/端口/图框都是单 section（`sections.size() == 1`），差别只在元数据与校验规则上，避免四套并行结构。

### 5.3 为什么中间态仍用 Document

编辑态用 `Document`（对象带 id、style、z_order、可见性），落盘时才压平成 `SymbolSection`。撤销、选择、命中、剪贴板全部免费；落盘格式保持"小、可读、无内部 id"。

`section_from_document` 只接受 7 种几何图元与 `Pin`；其余实体在符号模式下不会出现——工具集里没有它们，粘贴进来的也要在这里拒绝。

### 5.4 body 归属：共享 SymbolSection，不在实例内联

两份文档在这里原本方向相反：`scalability-analysis.md` §9 主张 `Component.body` 外置为共享定义，本文早期稿则把 `vector<StyledShape>` 内联进 `Component`。**选定共享**，理由有三：

1. 同一符号通常被放置几十次，内联等于重复存图元；30 万对象下每个 `Component` 内联全部 body 会放大 4–10 倍内存。
2. 改库传播：实例引用同一 `SymbolSection`，库符号改版后可以选择性更新已放置实例；内联方案只能靠逐个实例重建。
3. 拷贝成本：`Object` 拷贝退化为 `shared_ptr` 原子自增，撤销快照、剪贴板、空间索引同时受益。

落地约束：

- `Document` 持有 `SymbolRegistry`：按 `(symbol_id, section_index)` 缓存 `shared_ptr<const SymbolSection>`，键命中即复用同一个对象。
- 图纸文件**仍内联写出** body（保持文件自包含、旧文件可读）；加载时用内联 body 构造 `SymbolSection`，按内容哈希去重后进注册表；若文件只有 `symbol` 字段且已加载对应 `.sedalib`，优先用库定义。
- `Component::operator==` 不能比较 `shared_ptr` 地址——两个内容相同的实例会判不等，影响 `Document::move` 的"是否有改动"判定与既有测试。应比较 `symbol_id` + `section` + 解引用后的几何内容（或缓存内容哈希）。
- 未命中库且文件无 body：给空 section 并在打开时告警，不要静默丢图形。
- 退路：若排期不允许一次性共享化，先保持 `Component.body` 为旧的 `vector<Shape>`，只让 `SymbolSection` 用 `StyledShape`；等共享改造完成再切换。**不要出现"实例内联 StyledShape + 共享定义"两套并存的中间态。**

## 6. 文件格式（`.sedalib`）

新增 `core/io/symbol_library_json.h/.cpp`，独立格式：

```json
{
  "format": "simpleeda-symbol-library",
  "format_version": 1,
  "symbols": [
    {
      "class": "part",
      "symbol_id": "builtin.lm358",
      "name": "LM358",
      "category": "运算放大器",
      "reference_prefix": "U",
      "unit_kind": "heterogeneous",
      "suffix_style": "number",
      "value": "LM358",
      "footprint": "SOIC-8",
      "sections": [
        {
          "name": "A",
          "body": [
            {
              "type": "polyline",
              "points": [{"x": -5.08, "y": 5.08}, {"x": 5.08, "y": 0},
                         {"x": -5.08, "y": -5.08}],
              "closed": false,
              "style": {"stroke_color": 4281609983, "fill_color": 0, "line_width": 0.2}
            }
          ],
          "pins": [
            {"position": {"x": -7.62, "y": 2.54}, "number": "3", "name": "+",
             "electrical_type": "input", "orientation": "right", "length": 2.54}
          ]
        }
      ]
    },
    {
      "class": "power",
      "symbol_id": "builtin.vcc",
      "name": "VCC",
      "value": "VCC",
      "sections": [
        { "name": "", "body": [ {"type": "polyline", "points": []} ],
          "pins": [{"position": {"x": 0, "y": 0}, "number": "1", "name": "VCC",
                    "electrical_type": "power", "orientation": "up", "length": 0}] }
      ]
    },
    {
      "class": "port",
      "symbol_id": "builtin.port_in",
      "name": "Input Port",
      "port_direction": "input",
      "sections": [ { "name": "", "body": [ {"type": "rectangle", "position": {"x": 0, "y": 0},
                                             "size": {"x": 7, "y": 5}} ],
                      "pins": [{"position": {"x": 0, "y": 0}, "number": "1", "name": "",
                                "electrical_type": "passive", "orientation": "left",
                                "length": 0}] } ]
    },
    {
      "class": "sheet_frame",
      "symbol_id": "builtin.sheet_block",
      "name": "Sheet Block",
      "frame_entries": [
        {"name": "CLK", "direction": "input", "edge": "left", "offset": 5.0},
        {"name": "DOUT", "direction": "output", "edge": "right", "offset": 8.0}
      ],
      "sections": [ { "name": "", "body": [ {"type": "rectangle", "position": {"x": 0, "y": 0},
                                             "size": {"x": 40, "y": 25}} ], "pins": [] } ]
    }
  ]
}
```

- 文件是**库**（1..N 符号），扩展名 `.sedalib`；打开对话框过滤 `SimpleEDA Symbol Library (*.sedalib)`。
- **打开即整库加载**：一次性解析所有符号与 section，建符号树；不做"只打开一个符号"的路径。
- 复用 `json_fields` 的 `read_point` / `shape_json` / `read_pin_fields`；`shape_json` 增加可选 `style` 子对象。
- 实例文件中的 `Component.body` 仍内联写出，加载与去重规则见 5.4；`.sedalib` 本身不写对象 id 与 `z_order`。
- `class` 缺失时按 `part` 处理（容错），保存时总是写出。

### 6.1 与扁平模板库的两套关系

| 文件 | 角色 | 谁写 |
| --- | --- | --- |
| `*.sedalib` | 符号创作源：四类符号、多 section、多色 | 符号编辑器 |
| `*.json`（v2 扁平模板） | 交换格式：单 section 的现成模板 | 元器件库面板"导出"；外部导入 |

- 运行时：`component_templates()` = 内置模板 + 导入的扁平模板 + 已打开 `.sedalib` 的展平结果。
- **拍平导出整个库**：遍历全部符号的全部 section。
  - 普通符号 → 每个 section 一个模板（共用 `symbol_id`，靠 `section` 区分）。
  - 电源符号 → 一个模板（单引脚、power 类型）。
  - 端口符号 / 图框符号 → **扁平格式无法表达**（没有 `Port` / `SheetSymbol` 概念），**跳过并汇总提示**（"跳过 3 个端口符号、1 个图框符号"）。
- 扁平格式 v2 的 `body` 已是 `StyledShape`，逐图元颜色/线宽可原样导出，**不再需要配色降级**。多单元用可选的 `section` / `section_count` / `section_suffix` 表达，缺省即单单元；导入按 `(symbol_id, section)` 合并。

### 6.2 电源符号的网络命名（新增规则）

现有命名链（`core/connectivity.cpp:318-350`）是：端口名 > 网络标签 > `net_N`。电源符号需要一个来源：

- 取 `PinElectricalType::Power` 引脚所在组件的 `value`（或该引脚 `name`）作为候选名。
- 优先级排在"端口 / 网络标签"之后、自动命名之前：显式标签永远优先，避免电源符号覆盖用户命名。
- 同一网络上出现两个不同电源名 → 复用现有 `label_conflicts` 机制报告冲突。

## 7. 编辑层改造

### 7.1 Document 增加 kind

```cpp
enum class DocumentKind { Schematic, Symbol };
```

- `Schematic`：Pin 必须有 `parent_id` 且父对象存在（现状）。
- `Symbol`：Pin 不要求 `parent_id`；其余校验不变。

`Document()` 默认构造保持原行为，现有 `qa` 用例无需改动。

### 7.2 EditorController 增加装载入口

```cpp
bool load_from_document(Document document);
```

照抄 `open_file` 后半段：替换文档 → 重建索引 → 清空选择与撤销栈 → `set_dirty(false)` → 发信号。

### 7.3 撤销边界

- 每个 section 独立撤销栈，切 tab 不清栈。
- 库级结构操作（新增/删除符号、增删/重排 section、类别与后缀样式、同质异质切换）不进撤销栈，直接改模型并标脏。
- 删除 section 与删除符号前弹确认框；同质符号删除中间单元时提示"将重排后续单元"。

## 8. 画布改造

```cpp
enum class CanvasMode { Sheet, Symbol };
```

| 位置 | Sheet | Symbol |
| --- | --- | --- |
| 页面背景 / 图框（`canvas.cpp:106-112`） | 纸张 + 装订带 + 标题栏 | 跳过 |
| 网格范围 | 框内 | 铺满视口 |
| 初始视图 | `fit_page()` | `fit_content()`（内容包围盒 + 余量，空文档 ±20 mm） |
| 原点标记 | 无 | 原点十字 + 小圆 |

构造函数签名不变，模式在构造后设置。

## 9. 工具集

| 工具 | 来源 | 是否复用 |
| --- | --- | --- |
| 选择 / 框选 | `select_action` | 复用 |
| 直线/矩形/圆/弧/折线/样条/点 | 现有 7 个 `*_draw_action` | 复用 |
| **引脚放置** | 新增 `PIN_PLACE_ACTION` | 见 9.1 |
| 删除、复制、粘贴、对齐、层级 | `EditorController` | 复用 |
| 布线/网络标签/端口/总线/图纸符号/器件放置 | — | **不加载** |

图框符号额外需要一个 **入口编辑器**（不是画布工具）：右侧面板中的列表（名称 / 方向 / 边 / 偏移），增删即时反映到画布上的入口标记。

### 9.1 引脚放置工具

- 按下吸附网格/锚点 → 记端点；拖拽方向定 `orientation`，拖拽长度定 `length`（0.635 倍数，最小 1.27）。
- 依赖 `anchor_point` 先补 `Pin` 分支（见第 3 节阻塞点 9），否则引脚放置吸附不到已有图元端点与引脚。
- 松开落库 `Pin`，`parent_id = 0`（符号模式允许）。
- 编号取当前 section 最大数字编号 +1。
- 端点与已有引脚重合时拒绝并提示。
- 电源/端口符号限制只能有 1 个引脚：已存在时再放则替换或拒绝（按类别提示）。

### 9.2 渲染

- `draw_pin`（`view/renderer.cpp:424`）用 `position + orientation_direction * length` 画线，天然支持无父对象，无需改动。
- `draw_component` 改为逐图元取 `StyledShape::style`。

## 10. UI 结构

`SYMBOL_EDITOR_WINDOW : QMainWindow`：

- **工具栏**：`Select | Line | Rect | Circle | Arc | Polyline | Spline | Point | Pin` + 网格/吸附/正交。
- **左侧符号树**：按类别分四个根节点——**普通 / 电源 / 端口 / 图框**；符号下列 section。双击 symbol 或 section 切换；右键：新增/重命名/删除符号、新增/复制 section、同质异质切换、后缀样式。
- **新建符号对话框**：先选类别（普通/电源/端口/图框），再填 `symbol_id`、名称、位号前缀（仅普通）、value（电源网络名）、分类。
- **中央**：`QTabWidget`，每 tab 一个 `CANVAS_SHOW`（Symbol 模式）。
- **右侧**：`GENERAL_PROPERTY_PANEL` + 类别专属面板：
  - 普通：位号前缀、同质/异质、后缀样式
  - 电源：网络名（value）
  - 端口：方向
  - 图框：入口列表编辑器
- **底部**：状态栏（坐标、网格、section 名、位号预览）。
- **菜单**：文件（新建库/打开库/保存/另存为/导出为扁平库/关闭）、编辑（撤销/重做/删除/复制/粘贴）、符号（新增符号/新增 section/重命名/删除）、视图（放大/缩小/适应内容）。

**入口**：元器件库面板加「编辑符号库」/「新建符号」；文件菜单加「新建符号库」。

## 11. 保存、脏状态与关闭

- 脏状态：任一 section 的 `is_dirty()`，或库结构被修改。
- 保存：遍历 section → `section_from_document` → 组装 `SymbolLibrary` → 写临时文件再 `rename` → 清 dirty。
- 关闭：有脏则询问"保存/不保存/取消"。
- 失败：抛异常 → 弹窗 + 保持 dirty，不留半写文件。

## 12. 与原理图的衔接（放置）

### 12.1 单元位号分配

```cpp
struct UnitAssignment {
    std::string reference;   // 基位号 "U1"
    std::uint32_t section = 0;
};

// 1. 若已有同 symbol 且同基位号、目标 section 空闲 → 复用基位号；
// 2. 否则分配新基位号（next_reference），占用指定 section；
// 3. section 越界或已占用 → 失败。
UnitAssignment allocate_unit(std::string_view prefix, std::string_view symbol_id,
                             std::uint32_t section, std::uint32_t section_count) const;
```

同质符号支持"自动挑空单元"；异质符号必须指定 section。

### 12.2 按类别分派放置

| 类别 | 放置实现 |
| --- | --- |
| 普通 | `PLACE_COMPONENT_ACTION` + `allocate_unit`，写 `section`/`section_count`/`section_suffix` |
| 电源 | 组件放置路径，`reference` 置空、`reference_prefix` 不参与编号、BOM 排除；网络名走 6.2 |
| 端口 | 复用 `PORT_PLACE_ACTION`，名称与方向来自符号定义 |
| 图框 | 复用 `SHEET_SYMBOL_PLACE_ACTION`，选择目标图纸，按 `frame_entries` 生成 `SheetEntry` 子对象 |

引脚局部坐标 → 世界坐标沿用现有逻辑（`place_component_action.cpp:174`），不改。

### 12.3 第二阶段（后续）

- ERC/BOM 完整性：整颗器件是否所有必要 section 都已放置。
- 同质符号单元交换（swap units）与"重新注解"。
- 网表按 `reference` 归并（现有逻辑天然支持）。

### 12.4 实例一致性校验

打开图纸时校验每个多单元 `Component`：

- `section >= section_count` → 告警（库重排或符号改版导致）。
- 同一 `reference` 下两个实例 `section` 相同 → 告警（重复单元）。

实现：`core/document_check.h` 的 `check_units(document)` 只读遍历，返回带组件 ID 的中文说明；`DOCUMENT_MANAGER::open_sheet` 打开成功后执行并存进上下文，`MainWindow` 弹一次「位号一致性告警」。

## 13. 改动清单

| 文件 | 改动 | 风险 |
| --- | --- | --- |
| `core/object.h` | `Shape` 由 `GeometryList` 派生（7 种）；`StyledShape`；`SymbolSection`/`SymbolDefinition`；`Component.body` → `shared_ptr<const SymbolSection>`；`SectionSuffixStyle`；`Component.section`/`section_count`/`section_suffix`；`reference_label` | **高**：body 归属与位号语义双改 |
| `core/geometry.cpp` | `transformed_bounds` 补圆/弧/折线/样条与镜像角度；`StyledShape` 版本 | 中 |
| `core/document.h/.cpp` | `DocumentKind` + 校验分支；`SymbolRegistry`；`allocate_unit` | 中 |
| `core/connectivity.cpp` | 电源名参与网络命名（6.2） | **中高**：影响网表与 ERC |
| `core/bom.cpp` | 排除电源符号 | 低 |
| `core/annotation.cpp` | 按基位号分组 + 单元后缀；同质重排后的一致性提示 | 中 |
| `core/erc.cpp` | 电源网络名与冲突沿用现有机制 | 低 |
| `core/io/json_fields.*` | `shape_json` 7 种 + 可选 `style` | 低 |
| `core/io/schematic_json.cpp` | body 内联写出 `StyledShape`；加载时构建/解析共享 `SymbolSection`；`Component` 新字段读写 | 中：旧文件兼容 |
| `core/symbol_library.h/.cpp` | 四类模型、类别校验、文档互转 | 中 |
| `core/io/symbol_library_json.h/.cpp` | `.sedalib` 读写（整库、四类） | 中 |
| `view/renderer.cpp` | 逐图元取样式；补新图元 | 中 |
| `view/canvas.cpp` | 位号文本改 `reference_label`；`CanvasMode`、`fit_content`、原点标记；`draw_annotations` 遍历 `StyledShape` | 中 |
| `schematic/interactions/snap.h` | `anchor_point` 补 `Pin` 等 4 种（引脚吸附前置） | 低 |
| `schematic/editor_controller.*` | `load_from_document`；粘贴按基位号重分配 | 低 |
| `schematic/tool_manager.*` | `ToolSet` 参数 | 低 |
| `schematic/interactions/pin_place_action.*` | 新增工具 | 低 |
| `schematic/interactions/place_component_action.cpp` | `allocate_unit` + section 字段 | 中 |
| `schematic/interactions/port_place_action.cpp` | 接受符号定义输入 | 低 |
| `schematic/interactions/sheet_symbol_place_action.cpp` | 按 `frame_entries` 生成入口 | 中 |
| `schematic/symbol_editor_window.*` | 新增窗口（约 1200–1600 行 UI） | 中 |
| `schematic/component_library.*` | 内置模板多 section；`template_from_symbol`；拍平导出 | 中：`qa/editor_controller_test.cpp:205` 依赖内置模板 |
| `dialogs/component_library_panel.cpp` | 树按类别 → 符号 → section；缩略图；入口按钮 | 中 |
| `dialogs/general_property_panel.cpp` | 位号改基位号 + 后缀只读；唯一性按基位号 | 中 |
| `dialogs/netlist_panel.cpp` | 显示 `reference_label` | 低 |
| `schematic/mainwindow.*` | 菜单项与打开窗口 | 低 |
| `qa/core/*` | body 变更、位号、命名链既有用例 | 中 |
| `qa/core/symbol_library_json_test.cpp` | 四类往返、多 section、整库、非法输入 | — |
| `qa/symbol_editor_test.cpp` | 引脚工具、section 切换、类别约束 | — |

## 14. 分阶段计划

| 阶段 | 内容 | 产出 | 估时 |
| --- | --- | --- | --- |
| P0 | 四类 `SymbolLibrary` 模型 + `.sedalib` IO + 类别校验 + `section_from/to_document` + 单测 | 可离线读写整库 | 4 天 |
| P1 | `Shape` 扩 7 种（依赖 shape 契约阶段 1–2）+ `StyledShape` + `Component.body` 共享化 + 渲染 + JSON 兼容 | 多色多图元、共享定义 | 5 天 |
| P2 | `DocumentKind` + 画布模式 + `fit_content` + `load_from_document` + 窗口骨架 + 类别树 + section tabs | 能开整库、切 section、画图元 | 4 天 |
| P3 | `PIN_PLACE_ACTION` + 属性面板 + 类别专属面板 + 图框入口编辑器 + 库级操作 | 能画四类符号并存盘 | 4 天 |
| P4 | 位号模型（`section`/`suffix`/`reference_label`/`allocate_unit`）+ 放置分派 + 电源命名 + 库面板 | 放置即显示 `U1A` / `U1-1` | 6 天 |
| P5 | 拍平导出 + 实例一致性校验 + 测试补全 + 文档 | — | 3 天 |

阶段状态（P5 收尾后）：P0–P5 全部完成，对应路线图 P4–P8。拍平导出与校验的实现口径见 `development-roadmap.md` 的 P8 节；`12.3` 三项（单元交换、重新注解、ERC 完整性）仍为后续项。

合计约 **26 个工作日**（单人，含测试；不含 12.3 与前置的图元契约阶段）。前置的 1.5 天（`shape-model-design.md` 阶段 1–2）是所有阶段的公共依赖，单列。

## 15. 风险与备选

| 风险 | 影响 | 缓解 |
| --- | --- | --- |
| `Component.body` 改为共享 `SymbolSection` | 编译面广；相等比较与 JSON 兼容易错 | P1 单独提交；`operator==` 按 `symbol_id` + `section` + 内容比较；补旧文件、粘贴、撤销回归 |
| 文件内联 body 与库定义不一致 | 实例图形与库不同步 | 优先文件自包含内容并标记"与库不同步"；后续提供"按库更新实例"命令 |
| 符号库改版不传播到已放置实例 | 图形陈旧 | 共享引用是前提；传播策略见 `development-roadmap.md` 决策 D3 |
| **位号语义拆分** | BOM/ERC/网表/画布文本全部依赖 `reference` | `reference` 定为基位号，显示统一走 `reference_label`；补单 section 回归用例 |
| 同质重排 | 已放置实例的 section 索引与库不一致 | 只重排库；打开图纸校验越界并告警；提供"重新注解" |
| 电源命名插入命名链 | 网表/ERC 结果变化 | 显式标签优先；补"电源符号 + 标签冲突"用例 |
| 图框符号入口与 SheetEntry 对齐 | 入口位置算错 | 用"边 + 偏移"表达，渲染与放置共用同一换算函数 |
| 旧 schematic 缺样式/新字段 | 颜色变化或 section 丢失 | 缺 `style` 回退对象级；缺 `section` 按 0 |
| 四类共用 `sections` | 类别特有字段被误用 | 保存时按类别强校验（2.5、9.1） |
| 拍平导出跳过 Port/Frame | 用户以为全部导出 | 导出前统计并明示跳过数量与原因 |
| 两套库格式不同步 | 导出过期 | 单向权威 `.sedalib` → `.json` |

**备选方案**

| 方案 | 优点 | 缺点 | 结论 |
| --- | --- | --- | --- |
| A. 复用 `Document`+`EditorController`+`CANVAS_SHOW`，独立窗口 | 撤销/选择/吸附/渲染免费 | 8 个核心改造点 | **推荐** |
| B. 自建 `SymbolDocument` 与独立渲染 | 模型最干净 | 撤销栈、索引、命中、工具全重写 | 不推荐 |
| C. 符号当作特殊原理图文档 | 不用新窗口 | 主窗口按类型全面分叉 | 不推荐 |
| D. 样式并行存数组 | 改动小 | 漏改即错位 | 不推荐 |
| E. `reference` 存完整位号（`U1A`） | 显示零改动 | BOM 把一颗器件拆成多行 | 不推荐 |
| F. 四类各建一套定义结构 | 语义最清晰 | 编辑器要写四套画布逻辑 | 不推荐（本版用类别字段 + 强校验） |

## 16. 验收标准

1. 打开一个含四类符号的 `.sedalib`，符号树按"普通/电源/端口/图框"分组显示，全部符号一次性载入。
2. 新建符号时先选类别；各类别只出现该有的编辑字段（电源无位号前缀、图框有入口列表）。
3. 同质符号（4 单元，数字后缀）与异质符号（3 单元，字母后缀）各建一个，画不同颜色图元与引脚，保存重开完全一致。
4. 同质符号删除中间单元后，剩余单元自动压缩重排（A/B/D → A/B/C）。
5. 每个 section 撤销/重做独立，切 tab 不串栈。
6. 符号画布无图框与标题栏，原点可见，默认视图在内容中心。
7. 引脚四向拖出、长度可调、编号自增、端点重合被拒；电源/端口符号第二个引脚被拒。
8. 放置第 1 个单元 → `U1A`；同符号第 2 单元 → `U1B`；数字样式 → `U1-1` / `U1-2`。
9. 电源符号放置后网络名取自符号 value，不进位号、不进 BOM。
10. 端口符号放置生成正确方向的 `Port`；图框符号生成 `SheetSymbol` + 与入口列表一致的 `SheetEntry`。
11. 拍平导出整个库：普通/电源生成模板，端口/图框跳过并汇总提示；配色降级有提示。
12. 旧 schematic 文件打开颜色不变，单 section 位号仍为 `R1`。
13. 关闭窗口脏状态提示正确，"取消"不丢改动。

## 17. 待确认

1. **电源符号网络名**：优先取符号 `value` 还是引脚 `name`？两者冲突时以谁为准？
2. **端口符号的图形**：使用固定旗标外形（输入/输出/双向三种预制），还是允许在画布里自由绘制？
3. **图框符号绑定图纸的时机**：库内就指定子图纸路径，还是放置时再选？
4. **同质重排后的已放置实例**：只告警 + 手动"重新注解"，还是提供批量修正命令？
