# 规模风险分析：30 万引脚量级下的对象模型与编辑路径

> 相关文档：`shape-model-design.md`（类型与穷尽性）、`symbol-library-editor-design.md`（符号库编辑器）、`development-roadmap.md`（合并后的开发计划）。
>
> 结论先行：`core/object.h` 的类型设计在 30 万 pin 规模下**不会直接崩溃**，真正拖垮系统的是围绕它的四条实现路径——网表推导的 O(T²) 两两比较、无裁剪的文字叠加绘制、每次变更都全量重建的空间索引、以及基于全表扫描的父子查找。本文只做分析，不涉及代码改动。

## 1. 规模假设

| 项 | 取值 |
| --- | --- |
| 器件数 | 10 万 |
| 平均引脚数 | 3 |
| 引脚总数 | 约 30 万 |
| 导线 / 标签 / 图元 | 约 5 万 |
| 文档对象总数 n | 约 35 万 |

`Object` 的单实例大小由 `Entity` 中最大的 `Component` 决定：两个 `Point2`、若干标量、5 个 `std::string`（reference / value / footprint / manufacturer_part_number / symbol，MSVC x64 下每个 32 字节）与一个 `vector<Shape>`，合计约 216 字节；加上 `ObjectId`、`Style`、布尔量与 `z_order`，整个 `Object` 约 260 字节。因此仅文档本身就在 90 MB 量级，而**一条 `Line` 也要为 `Component` 的 5 个字符串买单**。

## 2. 复杂度总表

| 路径 | 代码位置 | 当前复杂度 | 30 万 pin 下的表现 | 用户感知 |
| --- | --- | --- | --- | --- |
| 网表推导 | `core/connectivity.cpp:168` | O(T²)，T 为引脚 + 导线端点 | 约 10¹¹ 次距离比较 | 网表面板打开后每次编辑都触发，分钟到小时级 |
| 文字叠加绘制 | `view/canvas.cpp:324` | 每帧遍历全文档 + 全量排序 | 每帧 35 万次遍历 + 数万次 `drawText` | 个位数 FPS，全览几乎不可用 |
| 场景索引更新 | `core/scene.cpp:61` | 任何变更都 `rebuild` 全量 | 每次编辑 35 万次插入 | 单次编辑 50–200 ms |
| 父对象查找 | `core/document.cpp:132` | 每次 `children_of` 全表扫描 | 删除 1 万器件约 3×10⁹ 次判断 | 数十秒无响应 |
| 复制粘贴 | `schematic/editor_controller.cpp:665` | 每个对象一次 `publish_change` | 粘贴 500 个对象 = 500 次重建 | 40–100 秒无响应 |
| 位号分配 | `core/document.cpp:356` | O(n log n) 且全量字符串拷贝 | 粘贴 1000 器件 = 1000 次全表扫描 | 分钟级 |
| 命令收尾匹配 | `core/commands.cpp:511` | O(k²) | 移动 10 万对象 = 10¹⁰ 次比较 | 直接假死 |
| 选中判定 | `core/selection.cpp:7` | O(k) 线性查找 | 全选后平移 = 1.2×10¹¹ 次比较/帧 | 彻底挂死 |
| 保存 | `core/io/schematic_json.cpp:628` | 完整 JSON DOM 再 dump | DOM 为内存的 5–10 倍 | 峰值 GB 级 |
| 加载 | `core/io/schematic_json.cpp:685` | DOM + vector + map 三份并存 | 峰值约 3 倍内存 | 内存尖峰 |

## 3. 拷贝与粘贴

`EditorController::copy_selection` 把命中的 `Object` 逐个深拷贝进 `m_clipboard`（`schematic/editor_controller.cpp:602-611`）。全选复制意味着 35 万次深拷贝，一次性 90 MB 以上的分配与随之而来的释放，界面会停顿数秒。

粘贴路径上有三个相互叠加的问题。

### 3.1 每个对象一次全量重建索引

`paste_clipboard` 在循环体中逐对象调用 `publish_change`（`schematic/editor_controller.cpp:665`、`:684`、`:691`），而 `publish_change` → `Scene::apply_change` → 无条件 `rebuild`（`core/scene.cpp:61-65`）——它完全不看 `ChangeSet` 里到底改了几个对象。

粘贴 500 个对象即触发 500 次四分树全量重建，估算 40–100 秒，且全部发生在 UI 线程、没有任何进度反馈。同期还会发出 500 次 `document_changed`，每次触发重绘；若网表面板处于打开状态，每次还会跑一遍 O(T²) 的网表推导。

### 3.2 位号分配是 O(n log n) 的全表扫描

`Document::next_reference`（`core/document.cpp:356-389`）每次调用都遍历全部对象，把所有位号插入一个 `std::set<std::string>`。粘贴 1000 个器件 = 1000 次全表扫描 + 约 3000 万次字符串构造与比较，耗时到分钟级。

### 3.3 剪贴板内部是 O(k²)

粘贴时对每个 `Component` 再线性扫一遍 `m_clipboard` 找自己的 `Pin`（`schematic/editor_controller.cpp:653-660`）。剪贴板越大，这一段越接近平方级。

**改造方向**

- 粘贴改为"先在内存组装全部新对象 → 一次批量落库 → 一次 `publish_change`"。
- `apply_change` 按 `ChangeSet` 做增量增删，不再全量重建。
- 文档维护 `unordered_set<string>` 位号表与每个前缀的最大序号计数器，`next_reference` 降为 O(1)。
- 剪贴板按 `parent_id` 分组存储，避免粘贴时的嵌套扫描。

## 4. 删除

`Document::remove` 先调用 `expand_with_children`（`core/document.cpp:443`），后者对每个 `Component` 调用 `children_of`，而 `children_of` 是**遍历整个 map 比对 `parent_id`**（`core/document.cpp:132-143`）。

这条路径被放大了三次：

1. `CommandHistory::remove` 在调用文档层之前已经 expand 过一次（`core/commands.cpp:475`）；
2. `orphaned_junction_ids` 内部两次全表遍历（`core/commands.cpp:109`、`:120`）；
3. `point_supported` 对每个候选 `Junction` 再全表扫描（`core/commands.cpp:70`）。

删除 1 万器件（3 万对象）时，约 3 次 expand × 1 万父对象 × 35 万对象 = 10¹⁰ 量级的 `variant` 类型判断，实际表现为几十秒到分钟级假死。若选区里包含导线与连接点，`point_supported` 会再叠加 O(J×n)：5000 个 Junction × 35 万 = 1.7×10⁹ 次距离计算。

**改造方向**

- 增加 `unordered_map<ObjectId, small_vector<ObjectId>>` 反向索引，`children_of` 降为 O(children)。
- 级联删除改为"一次遍历分桶"，而不是对每个父对象各扫一遍。
- 连接点清理改为以旧端点坐标调 `Scene::query_point`，只检查局部候选。

## 5. 更新（移动 / 旋转 / 属性 / 撤销）

### 5.1 移动

`Document::move` 对每个目标对象执行 `Object copy = *current`、`translate`、再整对象 `==` 比较（`core/document.cpp:482-489`）。移动 10 万器件等于 40 万次 260 字节深拷贝（含字符串堆分配），单次拖动提交就有上百 MB 的分配与释放抖动。

### 5.2 命令收尾是平方级

`CommandHistory::move` 在末尾对每个 `updated` id 在 `original` 快照里做 `std::find_if`（`core/commands.cpp:511-519`），即 O(k²)。移动 10 万对象就是 10¹⁰ 次比较，这是当前实现里最直接的一处假死点。

同时 `expand_with_children` 在命令层与文档层各调用一次，重复劳动。

### 5.3 旋转

`Document::transform_component` 内部调用了两次 `children_of(id)`（`core/document.cpp:310`、`:317`），单次旋转即 2 次全表扫描。单次影响有限，但 Q/E 连按会累积成可感知的卡顿。

### 5.4 属性面板

每个字段提交都走 `update` → `publish_change` → 全量 `rebuild`。改一次位号就要重建 35 万条索引；若输入框连续提交或滑块拖动，会退化为逐次重建，肉眼可见掉帧。

### 5.5 撤销与重做

`Command` 保存 `before` / `after` 的全量 `Object` 副本，且撤销栈**没有上限**（`core/commands.h:64-65`）。移动 10 万对象一步即约 60 MB（前后各一份），二十步就超过 1 GB；再叠加粘贴与删除的副本，容易直接 OOM。`restore` 还要对每个对象执行 `validate_pin_parent` 的 map 查找。

### 5.6 浮点精确比较

`move` 用 `copy.entity == current->entity` 做逐位浮点比较（`core/document.cpp:487`）。网格吸附后反复拖动，可能出现"几何实际未变却被判定为改动"，撤销栈里堆积无效步骤，进一步放大内存占用。

**改造方向**

- 命令层直接使用"提交前 id→Object 映射 + 提交后的 `changes.updated`"做线性归并，去掉 `find_if`。
- 几何比较引入 epsilon。
- 批量更新合并为一次 `ChangeSet`、一次索引更新、一次重绘。
- 撤销栈设置条数上限，并按"仅存变化字段"压缩快照。

## 6. 渲染

`CANVAS_SHOW::paintGL` 每帧做三遍全量工作：

1. `RENDERER::render_scene` 中 `scene.query(viewport)` 后全量排序，比较器内部对每个对象调用两次 `document.find`（`view/renderer.cpp:121-130`）。视口全览时裁剪完全失效（所有对象都在视口内），35 万可见对象约 700 万次 `std::map` 查找/帧。
2. 每个对象一次 `draw_shape`，固定管线立即模式。`Pin` 单独需要两组 `glBegin/glEnd`（`view/renderer.cpp:424-442`），30 万 pin 即 60 万个绘制批次/帧。
3. `draw_annotations` **完全不做视口裁剪**，遍历整个 document、全量排序、对每个可见对象用 QPainter 绘制文字（`view/canvas.cpp:324-346`）。这相当于每帧再扫 35 万对象并执行数十万次 `drawText`。

另有一处会直接假死：`Selection::contains` 是 `vector` 线性查找（`core/selection.cpp:7`），而渲染循环对每个对象都调用一次（`view/renderer.cpp:147`、`view/canvas.cpp:345`）。**全选 35 万对象后平移或缩放 = 35 万 × 35 万 ≈ 1.2×10¹¹ 次比较/帧**。`hidden` 列表同样是线性 `find`。

**改造方向**

- `Selection` 改为 `unordered_set<ObjectId>`，或"页内 id → bit index"位图，`contains` 降为 O(1)。
- 渲染列表改为按 z 预排序的扁平数组，比较键预计算为 `(z_order, id)`，避免在比较器中查 map。
- 图元合批：同色同线宽的线段与引脚合并为单个 `GL_LINES` 批次。
- 文字按视口裁剪，并使用字形缓存 / 纹理图集，避免逐条 `drawText`。

## 7. 打开与保存

`to_json` 先构建完整的 nlohmann JSON DOM 再 `dump`（`core/io/schematic_json.cpp:628-640`）。DOM 的每对象开销约为内存表示的 5–10 倍，35 万对象在保存峰值可达 GB 级。

加载更差：DOM、`vector<Object>` 与 `Document` 的 `map` 三份同时存在（`core/io/schematic_json.cpp:685-695`，`Document` 构造时再拷贝一遍），峰值约为 3 倍。

**改造方向**

- 保存改为流式写 `std::ostream`，不构建 DOM。
- 加载直接 `emplace` 进 `Document`，跳过中间 `vector`。

## 8. 规模化后暴露的正确性风险

性能之外，以下问题在 30 万规模下更容易被触发，且后果是"算错"而不是"变慢"。

| 问题 | 位置 | 说明 |
| --- | --- | --- |
| 单独删除 Pin 不被阻止 | `core/document.cpp:441` | 只做级联展开，不校验父子关系；删除后器件静默缺脚，网表与 ERC 给出错误结论 |
| 批量写非原子 | `core/document.cpp:547` | 先 `++revision_` 再逐条写入；中途 `bad_alloc` 会留下 revision 已递增、对象只改一半的文档，撤销栈按完整快照记录，undo 将错位 |
| 索引重建无异常安全 | `core/scene.cpp:32` | 先 `clear()` 再逐条插入；中途抛异常会留下半棵树，而它紧接着被渲染使用 |
| 世界坐标双写的顺序依赖 | `core/document.cpp:327` | `transform_component` 依赖"读旧写新"；若为性能改为原地先写 `Component` 再算 `Pin`，会出现部分引脚用新位姿、部分用旧位姿的混合状态，`is_valid` 只查有限性，查不出来 |
| 精确浮点比较 | `core/document.cpp:487` | 与 5.6 同源，既影响撤销栈体积，也让"是否有改动"的判定不可靠 |

## 9. 修复优先级

按"改动成本 / 收益"排序：

1. **网表推导去 O(T²)**：端点按 `(round(x/ε), round(y/ε))` 分桶，只与同桶及 8 邻桶比较，降为 O(T)。这是唯一一个"一开面板就永久卡死"的点。
2. **`Selection` 哈希化**：一处改动同时救活渲染与命中测试，全选场景从死机变为流畅。
3. **`Scene` 增量更新**：`apply_change` 依据 `added/removed/updated` 局部增删，这是所有编辑操作的公共分母。
4. **父对象反向索引**：解决 `children_of` 引发的删除、移动、旋转三重扫描。
5. **批量命令 + 一次发布**：粘贴、删除、多选移动统一为"一次 `ChangeSet`、一次索引更新、一次重绘"。

模型层最值得动的一刀是**把 `Component::body` 外置为共享的 `SymbolSection`**（`shared_ptr<const SymbolSection>`，设计见 `symbol-library-editor-design.md` §5.4）。真正撑爆拷贝成本的是每个 `Object` 里那 5 个 `std::string`；共享符号定义后 `Object` 可压到几十字节，拷贝、撤销快照、剪贴板与空间索引的内存会同时下降一个数量级，并顺带解决"修改库符号不传播到实例"的问题。

**这一步的排序很重要**：它必须排在符号库编辑器的 P1（`Component.body` 改造）之前拍板，否则符号库方案会先用内联的 `vector<StyledShape>` 落地，随后再为共享定义返工一遍 JSON 与相等比较。具体取舍见 `symbol-library-editor-design.md` §5.4。

另外，30 万对象这个规模假设本身需要先确认：若实际目标是万级以内，本文第 2 节里只有渲染路径（`Selection`）与编辑路径（`Scene::apply_change`）的退化会在日常使用中出现，其余改造可降级为预留项，按实测触发（见 `development-roadmap.md` 阶段 P9）。

## 10. 验收预算

上述改造完成后，30 万对象量级的合理目标是：

| 指标 | 目标 |
| --- | --- |
| 文档内存 | < 90 MB（含索引） |
| 单次编辑（移动一个器件） | < 5 ms |
| 全量重建索引（打开文件） | < 200 ms |
| 全览帧率 | 只取决于视口内实际可见的数千个对象，与文档总规模基本无关 |
| 网表推导（35 万终端） | < 100 ms |
| 撤销栈 | 有上限，单步快照与 selection 大小线性相关而非与文档规模相关 |

## 附录：估算口径

- `Object` 尺寸按 MSVC x64 实测口径估算：`std::string` 32 字节，`Eigen::Vector2d` 16 字节，`std::vector` 24 字节，`Style` 16 字节。
- 数量级估算基于"每条路径每字节/每元素一次内存访问"的模型，用于判断是否会跨越交互阈值（16 ms / 帧）与"无响应"阈值（数秒），不作为精确基准。
- 所有"秒级/分钟级"表述均为复杂度推导的结果，实际数值受编译优化、缓存命中与数据分布影响。
- 热点路径（`connectivity.cpp:168`、`scene.cpp:61`、`selection.cpp:7`、`document.cpp:132`、`geometry.cpp` 的兜底分支）已按 2026-12-13 的代码快照抽查属实；其余行号随代码演进可能有 ±3 行偏移，实施前以符号名为准重新定位。
- `Component` 的字符串数量已按当前代码修正为 5 个（原稿按 6 个估算，导致对象尺寸偏大约 30 字节）。