# 几何图元的数据建模：不要基类，要契约与穷尽性

> 相关文档：`scalability-analysis.md`（规模与内存）、`symbol-library-editor-design.md`（符号库编辑器）、`development-roadmap.md`（合并后的开发计划）。
>
> 结论：`Line / Circle / Arc / Spline` 这些 struct 不设公共父类是**正确选择**，因为它们是值类型，要参与拷贝、相等比较、JSON 往返与撤销快照，这些都是继承会打断的东西。真正缺的不是基类，而是**一处能被编译器检查的契约**，以及**加新类型时的一处编译错误**。

## 1. 现状核对

先摆事实，避免讨论落空。

**类型清单有两份，成员不同：**

```cpp
using Shape  = std::variant<Line, Rectangle, Point>;                 // object.h:122，3 种
using Entity = std::variant<Line, Rectangle, Point, Circle, Arc,     // object.h:331，19 种
                            Polyline, Spline, Component, Pin, Wire,
                            Junction, NetLabel, Port, SheetSymbol,
                            SheetEntry, Bus, BusEntry, NoConnect, Text>;
```

`Shape` 只服务于 `Component::body`，于是**元件符号画不出圆、圆弧、样条**——`transformed_bounds` 的签名直接写死吃 `Shape`（`object.h:405`）。这是"没有统一父类"的实际后果：同一概念"图元"被定义了两遍。

**同一批类型被枚举了十几处：**

| 文件 | 分派点 |
| --- | --- |
| `core/geometry.cpp` | `type_of` / `is_valid` / `bounds` / `translate` / `hit_test` / `intersects` / `transformed_bounds` |
| `view/renderer.cpp` | `draw_shape`、`draw_component` |
| `view/canvas.cpp` | `draw_annotations`（文字叠加） |
| `schematic/interactions/snap.h` | `anchor_point` |
| `core/io/schematic_json.cpp` | 实体读写 |
| `core/io/json_fields.cpp` | `shape_json` / `shape_from_json`（图纸与元件库共用同一套） |

而且它们已经**不一致**：`snap.h` 的 `anchor_point` 只处理 19 种里的 15 种（缺 `Pin`、`SheetSymbol`、`SheetEntry`、`NoConnect`），而 `hit_test` 处理全部 19 种。这可能是有意（吸附锚点 ≠ 可选对象），但代码里没有任何机制表达"这是故意的"。其中缺 `Pin` 会在符号编辑器的引脚放置中变成**功能阻塞**（引脚无法吸附到已有图元端点），不只是潜在的不一致。

**兜底分支让穷尽性失效：**

```cpp
// geometry.cpp:451 —— 加第 20 种类型，这里静默走 Text
} else {
    return ObjectType::Text;
}
```

编译通过、运行不报错、`is_valid` 还会拿 `rotation/height/text` 去校验一个几何体。这是当前设计**最实际的风险**，与"有没有父类"无关，纯属实现方式。

## 2. 为什么不能在现有接口上直接写 concept

现在的重载是**容器级**的：

```cpp
Rect2 bounds(const Shape&);    // 只认 variant
Rect2 bounds(const Entity&);   // 只认 variant
Rect2 bounds(const Object&);
```

没有 `bounds(const Line&)`。所以在 `Primitive<Line>` 上写 concept 会直接失败——这不是概念本身有问题，而是**接口层次错了**：操作定义在"联合体"上，而不是"元素"上，于是概念无从而立。

**但要说清楚现状**：`geometry.cpp` 里的分派已经是 `std::visit` + `if constexpr` 链，能正常工作，出问题的只是末尾那个兜底 `else`。所以第 3 节不是推倒重来，而是把 `if constexpr` 链换成"泛型 visit + 元素级重载"，让兜底无处可去。改动集中在一个文件，风险可控。

要补第一件事：**把操作下沉到元素级**。

## 3. 第一步：元素级重载 + 容器级一行转发

### 3.1 每个类型一个重载

```cpp
// core/geometry.h —— 新增声明（按现有实现逐条下沉）
[[nodiscard]] Rect2 bounds(const Line& line) noexcept;
[[nodiscard]] Rect2 bounds(const Rectangle& rectangle) noexcept;
[[nodiscard]] Rect2 bounds(const Point& point) noexcept;
[[nodiscard]] Rect2 bounds(const Circle& circle) noexcept;
[[nodiscard]] Rect2 bounds(const Arc& arc) noexcept;
[[nodiscard]] Rect2 bounds(const Polyline& polyline) noexcept;
[[nodiscard]] Rect2 bounds(const Spline& spline) noexcept;
// …其余 12 种电气实体同理
```

`is_valid` / `translate` / `hit_test` / `intersects` 照此办理。

### 3.2 容器级重载塌缩成一行

```cpp
Rect2 bounds(const Shape& shape) noexcept {
    return std::visit([](const auto& value) { return bounds(value); }, shape);
}
```

这一步同时解决了三件事：

1. **穷尽性**：泛型 lambda 遇到没有 `bounds` 重载的新类型会**直接编译失败**，报错精确指向缺失的重载。
2. **去重**：原来 7 个函数里各 19 个分支，变成"7 个一行转发 + 每类型 7 个小组件"。
3. **可测试**：`bounds(Circle{...})` 可以单独写单元测试，不用构造 `Object` 或 `Entity`。

代价是 `geometry.cpp` 行数不减反增，但**结构变浅**：每个类型的行为集中在一处 5–15 行，比 19 分支的大函数好读、好 review、diff 也干净。

### 3.3 注意重载解析

`Line` 同时可匹配 `bounds(const Line&)` 与 `bounds(const Shape&)`（隐式构造 variant），但精确匹配优先，不会歧义。只有在传 `Shape`/`Entity` 时才走 variant 版本。这点无需特判。

## 4. 契约：用 concept 声明"什么是图元"

### 4.1 概念定义

```cpp
#include <concepts>
#include <type_traits>

namespace eda::core {

// 一个"图元"在编译期必须满足的契约：有包围盒、可平移、可校验。
// 这里故意不要求 noexcept：Polyline 等未来可能需要分配。
template <class T>
concept Primitive =
    std::is_nothrow_move_constructible_v<T> &&
    requires(const T& value, T& mutable_value, const Vector2& delta) {
        { bounds(value) }   -> std::convertible_to<Rect2>;
        { is_valid(value) } -> std::convertible_to<bool>;
        translate(mutable_value, delta);
    };

} // namespace eda::core
```

几点说明：

- `bounds(value)` 是**非限定调用**，靠 ADL 找。`T` 在 `eda::core` 里就找得到；将来若有别的命名空间里的图元，它必须在自己命名空间提供同名重载——这正是"编译期可扩展"的形态，不需要改 core。
- `requires` 里的表达式是**不求值**的，纯编译期检查，零运行时开销、零生成代码。
- 不用 `std::same_as<Rect2>` 而用 `convertible_to`，是为了容许返回 `const Rect2&` 之类的实现。
- `translate` 返回 `void`，只要表达式合法即可，不约束返回类型。

### 4.2 让 concept 当 TODO 清单

```cpp
template <class... Ts>
struct TypeList { static constexpr std::size_t size = sizeof...(Ts); };

using GeometryList = TypeList<Line, Rectangle, Point, Circle, Arc, Polyline, Spline>;

template <class List> struct all_primitives;
template <class... Ts>
struct all_primitives<TypeList<Ts...>>
    : std::bool_constant<(Primitive<Ts> && ...)> {};

static_assert(all_primitives<GeometryList>::value,
              "每个几何类型都必须提供 bounds / is_valid / translate 重载");
```

现在**写代码的顺序反过来了**：先声明 `GeometryList`，再让 `static_assert` 逼你把 7 个类型的 21 个重载补齐。缺哪个，编译器点名哪个。这就是"契约"的实际作用——它不是文档，是编译门槛。

一个很有用的副作用：这个 `static_assert` 天然是**新人接手时的任务清单**。想知道"加一个图元要做什么"，把它塞进 `GeometryList`，编译器会逐条告诉你。

### 4.3 concept 能约束什么、不能约束什么

**能**：

```cpp
// 泛型算法：批量求包围盒，不关心具体类型
template <Primitive... Ts>
Rect2 union_bounds(const std::variant<Ts...>& value) noexcept {
    return std::visit([](const auto& v) { return bounds(v); }, value);
}

// 元件库缩略图：任何图元都能算尺寸
template <Primitive T>
double diagonal(const T& value) noexcept { return bounds(value).sizes().norm(); }
```

**不能**：

- 不提供运行时多态。`std::vector<std::unique_ptr<Primitive>>` 不成立（concept 不是类型）。需要异构运行时集合，仍然靠 `variant`——这正是本项目的用法。
- 不替代分派。concept 只保证"接口齐全"，具体走哪个分支还是 `std::visit` / 重载解析。
- 不做 ABI 隔离。改了 `Primitive` 的约束，所有实例化点重编译，和模板一样。

## 5. 穷尽性：把"忘记更新"变成编译错误

### 5.1 三道闸，从弱到强

**闸一：泛型 visit + 元素级重载。** 上面 3.2 已经做到。新类型缺任何一个操作，编译期立刻失败。

**闸二：类型名表与 variant 尺寸对齐。**

```cpp
// object.h
inline constexpr std::array<std::string_view, std::variant_size_v<Entity>> kTypeNames{
    "line", "rectangle", "point", "circle", "arc", "polyline", "spline",
    "component", "pin", "wire", "junction", "netlabel", "port",
    "sheet_symbol", "sheet_entry", "bus", "bus_entry", "no_connect", "text",
};
static_assert(kTypeNames.size() == std::variant_size_v<Entity>,
              "新增 Entity 类型后必须同步 kTypeNames");
```

`std::array` 的尺寸由模板推导，少写一个字符串就是编译错误——比现在 `type_name` 里 `switch` 末尾 `return "unknown"` + 静默兜底可靠得多。

如果还想再强一档，把 `ObjectType` 改成基于 `Entity::index()` 取值，并加一条编译期断言验证顺序一致：

```cpp
enum class ObjectType : std::size_t { /* 与 Entity 顺序严格一致 */ };

template <std::size_t... I>
constexpr bool names_match(std::index_sequence<I...>) {
    // 每个 ObjectType{I} 的 type_name 必须等于 kTypeNames[I]
    return ((type_name(static_cast<ObjectType>(I)) == kTypeNames[I]) && ...);
}
static_assert(names_match(std::make_index_sequence<std::variant_size_v<Entity>>{}));
```

**闸三：`switch` 不留 default。** `type_name`、JSON 反序列化的 kind 分派这类基于枚举的 switch，去掉 `default` 并开启 `-Wswitch`（MSVC 为 `/w14061 /w14062`），新增枚举值时得到警告而非静默。

### 5.2 一个必须有的回归测试

```cpp
TEST(TypeModel, EveryAlternativeHasName) {
    for (const ObjectType type : kAllObjectTypes) {
        EXPECT_NE(type_name(type), "unknown") << "类型 " << static_cast<int>(type);
    }
}
```

编译期闸门挡"忘了写"，运行期测试挡"写错顺序"。两者互补。

## 6. 统一 `Shape` 与 `Entity`

### 6.1 单一清单

```cpp
// GeometryList 沿用 4.2 的定义，不再重复声明
template <class... Ts>
constexpr std::variant<Ts...> make_variant(TypeList<Ts...>);
using Geometry = decltype(make_variant(GeometryList{}));

// 兼容旧名字，避免一次性改所有调用点
using Shape = Geometry;
```

`Component::body` 从 `vector<Shape>` 变成 `vector<Geometry>`，语义立刻正确：符号可以画圆弧、圆、样条。

再补一条"子集关系"的编译期保证：

```cpp
template <class T, class V> inline constexpr bool variant_has = false;
template <class T, class... Ts>
inline constexpr bool variant_has<T, std::variant<Ts...>> =
    (std::is_same_v<T, Ts> || ...);

template <class List, class V> struct subset_of;
template <class... Ts, class V>
struct subset_of<TypeList<Ts...>, V>
    : std::bool_constant<(variant_has<Ts, V> && ...)> {};

static_assert(subset_of<GeometryList, Entity>::value,
              "Geometry 的每个成员都必须也是 Entity 的成员");
```

### 6.2 补齐 `transformed_bounds` 的数学（这是关键细节）

`Shape` 扩到 7 种后，`transformed_bounds` 必须处理新增的 4 种。它们不能像 `Point` 那样只变换 `position`：

```cpp
// 圆：只有圆心动，半径不变（当前仅旋转/镜像，不涉及非等比缩放，所以圆仍是圆）
Circle transform_circle(const Circle& circle, const Point2& origin,
                        double rotation, bool mirrored) noexcept {
    Circle result = circle;
    result.center = origin + transform_local(circle.center, rotation, mirrored);
    return result;
}

// 圆弧：圆心随位姿变换；镜像会翻转扫掠方向，必须交换起止角并取补角
Arc transform_arc(const Arc& arc, const Point2& origin,
                  double rotation, bool mirrored) noexcept {
    Arc result = arc;
    result.center = origin + transform_local(arc.center, rotation, mirrored);
    if (mirrored) {
        // 关于 x 轴镜像：角度 a -> 180° - a，逆时针扫掠变成顺时针
        result.start_angle = 180.0 - arc.end_angle;
        result.end_angle = 180.0 - arc.start_angle;
    }
    // transform_local 的语义是"先镜像再旋转"，所以角度后加 rotation
    result.start_angle += rotation;
    result.end_angle += rotation;
    return result;
}

// 折线 / 样条：逐点变换
Polyline transform_polyline(const Polyline& polyline, const Point2& origin,
                            double rotation, bool mirrored) noexcept {
    Polyline result = polyline;
    for (Point2& point : result.points) {
        point = origin + transform_local(point, rotation, mirrored);
    }
    return result;
}
```

镜像角度这条是最容易写错的地方：**只取 `180° - a` 而不交换起止，会让圆弧方向反转**，渲染上表现为"弧从另一头开始画"，在 `hit_test` 靠采样的情况下不一定报错，但渲染和导出图的走向会不一致。这段必须配单元测试：镜像后 `sample_arc` 的首尾点应等于镜像变换后的原首尾点（按交换后的对应关系）。

### 6.3 影响面

| 文件 | 需要改的内容 |
| --- | --- |
| `core/object.h` | 定义 `GeometryList` / `Geometry`；`Component::body` 由内联改为共享 `SymbolSection`（见符号库文档 §5.4） |
| `core/geometry.cpp` | `transformed_bounds` 补 4 种；`bounds/is_valid` 对新增成员本就存在，只需保证在 `Geometry` 里可达 |
| `view/renderer.cpp` | `draw_component` 已对 `Shape` 做 visit，扩到 7 种后需补 Circle/Arc/Polyline/Spline 分支（可复用 `draw_shape` 的实现） |
| `view/canvas.cpp` | `draw_annotations` 遍历 `body` 的 visit 同步扩展 |
| `core/io/json_fields.cpp` | `shape_json` / `shape_from_json` 补 4 种（图纸与元件库共用） |
| `core/io/schematic_json.cpp` | `Component` body 读写适配（内部调用 `json_fields`） |
| `schematic/interactions/snap.h` | `anchor_point` 补 `Pin` 等 4 种（符号编辑器引脚吸附前置） |

注意这里暴露了另一件事：`Shape` 目前只有**一套**序列化——在 `core/io/json_fields.cpp`，图纸与元件库都复用它，原稿所称的"元件库 Qt JSON 第二套"已经不存在。因此加 4 种图元只需改这一处，表里其余项都是消费方。

## 7. 逃生口：给"开放世界"留一个口子

如果将来真要支持插件图元或 DXF 导入实体，**不要把整个模型改成继承**，只加一个 alternative：

```cpp
// 外部图元：唯一的运行时多态点，其余保持值语义
struct ShapePlugin {
    virtual ~ShapePlugin() = default;
    virtual Rect2 bounds() const = 0;
    virtual void translate(const Vector2& delta) = 0;
    virtual std::unique_ptr<ShapePlugin> clone() const = 0;   // 供撤销快照 COW 使用
};

struct ExternalShape {
    std::shared_ptr<const ShapePlugin> impl;   // 不可变共享，拷贝即引用计数
};
```

`Entity` 末尾追加 `ExternalShape` 后：

- `bounds(ExternalShape)` 等重载各自转发到 `impl`，其余 19 种类型完全不受影响；
- 拷贝成本是原子自增，撤销快照依然便宜；
- 因为 `variant` 的尺寸早已被 `Component` 撑到 216 字节，**这个逃生口的边际成本接近零**（8 字节）。

要点是：**开放点收敛到一处**，而不是把闭合集合打开。这是 variant 模型与继承模型的关键差别——前者可以"局部开放"，后者是"整体开放"。

## 8. 之后再考虑 SoA

如果规模继续涨到百万级，真正的瓶颈不在 variant，而在 `std::map<ObjectId, Object>` 的节点分散，以及每条 `Line` 都要付 `Component` 的 216 字节。那时的做法是：

```cpp
struct GeometryStore {
    std::vector<Line> lines;
    std::vector<Rectangle> rectangles;
    // …
    struct Ref { GeometryKind kind; std::uint32_t index; };
    std::vector<Ref> order;   // 供 z 序与渲染批次
};
```

共享的 `SymbolSection.body`（实例只持引用，见符号库文档 §5.4）变成 `std::vector<Ref>`。值得注意的是：**SoA 与 concept 并不冲突**——元素级重载此时就是"每张表一套算法"，比现在的 15 个 `if constexpr` 分支更容易向量化。

触发条件写清楚，避免过早优化：对象数 < 50 万、单次编辑 < 16 ms 时不做。

## 9. 落地顺序

| 阶段 | 内容 | 可独立合并 | 验收方式 |
| --- | --- | --- | --- |
| 1 | 元素级重载下沉 + 容器级一行 visit + `Primitive` concept + `static_assert` | 是 | 故意加一个 `struct Dummy{}` 到 `GeometryList`，编译必须失败并指出缺 `bounds/is_valid/translate` |
| 2 | `kTypeNames` 表驱动 + 尺寸断言 + 全类型 `type_name` 测试 | 是 | 删掉一个表项，编译失败；打乱顺序，测试失败 |
| 3 | `Geometry` 统一到 7 种 + `transformed_bounds` 补 4 种 + 圆弧镜像单测 | 是 | 镜像圆弧的首尾点与 `sample_arc` 结果一致；元件库可加载含圆的符号 |
| 4 | `json_fields` 补齐 4 种图元；元件库与图纸往返一致 | 否（依赖 3） | 含圆/弧/样条的符号经元件库格式与图纸格式往返后，几何与样式一致 |
| 5 | `ExternalShape` 逃生口 | 是（独立） | 一个测试插件能被放置、渲染、保存、撤销 |
| 6 | SoA 存储（按需） | 否 | 百万对象下编辑延迟与内存达标 |

第 1、2 阶段合计约一天到一天半的量级，收益是**把"新增图元时静默走错分支"变成编译错误**——这是当前模型最薄弱的一环，且与是否引入父类毫无关系。

## 10. 结论

不设公共父类的 struct + `variant`，在本项目是合适的：它保住了值语义（撤销快照、相等比较）、连续存储、零堆分配、无工厂序列化，而这些恰好是继承要付出大代价才能保住的。

缺的三样东西都能在不改类型体系的前提下补上：

1. **契约**：元素级重载 + `concept Primitive` + `static_assert`，让"什么算图元"成为编译期事实；
2. **穷尽性**：泛型 visit + 表驱动 `type_name` + 不留 `default` 的 switch，让"忘了更新"变成编译错误；
3. **概念统一**：`Shape` 与 `Entity` 共用一份 `GeometryList`，顺带把 `Component::body` 从 3 种扩到 7 种，并补上圆弧镜像的角度数学。

只有在"图元类型必须由第三方在运行时扩展"成为真实需求时，才值得动第 5 阶段的逃生口；在那之前，父类只是把编译期的确定性换成运行时的间接。