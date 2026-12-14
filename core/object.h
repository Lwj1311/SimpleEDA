#pragma once

#include "core/geometry.h"

#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace eda::core {

struct ObjectId {
    std::uint64_t value = 0;

    constexpr explicit operator bool() const noexcept { return value != 0; }
    auto operator<=>(const ObjectId&) const = default;
};

struct Style {
    std::uint32_t stroke_color = 0xff000000;
    std::uint32_t fill_color = 0x00000000;
    double line_width = 0.2;

    bool operator==(const Style&) const = default;
};

// --- 装饰图形（无电气语义，可独立存在，也可作为 Component 的 body） ---

struct Line {
    Point2 start = Point2::Zero();
    Point2 end = Point2::Zero();

    bool operator==(const Line& other) const noexcept {
        return start.x() == other.start.x() && start.y() == other.start.y() &&
               end.x() == other.end.x() && end.y() == other.end.y();
    }
};

struct Rectangle {
    Point2 position = Point2::Zero();
    Vector2 size = Vector2::Zero();

    bool operator==(const Rectangle& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y() &&
               size.x() == other.size.x() && size.y() == other.size.y();
    }
};

struct Point {
    Point2 position = Point2::Zero();

    bool operator==(const Point& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y();
    }
};

// 圆：中心与半径（mm）。
struct Circle {
    Point2 center = Point2::Zero();
    double radius = 1.0;

    bool operator==(const Circle& other) const noexcept {
        return center.x() == other.center.x() && center.y() == other.center.y() &&
               radius == other.radius;
    }
};

// 圆弧：中心、半径与起止角（度，逆时针，0° 指向 +x）。
struct Arc {
    Point2 center = Point2::Zero();
    double radius = 1.0;
    double start_angle = 0.0;
    double end_angle = 90.0;

    bool operator==(const Arc& other) const noexcept {
        return center.x() == other.center.x() && center.y() == other.center.y() &&
               radius == other.radius && start_angle == other.start_angle &&
               end_angle == other.end_angle;
    }
};

// 折线：世界坐标顶点序列，closed 表示首尾闭合。
struct Polyline {
    std::vector<Point2> points;
    bool closed = false;

    bool operator==(const Polyline& other) const noexcept {
        if (closed != other.closed || points.size() != other.points.size()) {
            return false;
        }
        for (std::size_t index = 0; index < points.size(); ++index) {
            if (points[index].x() != other.points[index].x() ||
                points[index].y() != other.points[index].y()) {
                return false;
            }
        }
        return true;
    }
};

// 样条：世界坐标控制点，按 Catmull-Rom 平滑渲染。
struct Spline {
    std::vector<Point2> points;

    bool operator==(const Spline& other) const noexcept {
        if (points.size() != other.points.size()) {
            return false;
        }
        for (std::size_t index = 0; index < points.size(); ++index) {
            if (points[index].x() != other.points[index].x() ||
                points[index].y() != other.points[index].y()) {
                return false;
            }
        }
        return true;
    }
};

template <class... Types>
struct TypeList {
    static constexpr std::size_t size = sizeof...(Types);
};

template <class... Types>
constexpr std::variant<Types...> make_variant(TypeList<Types...>) noexcept {
    return {};
}

// 几何图元的单一清单：Shape / Entity 都从这里派生，新增图元只改这一处。
using GeometryList = TypeList<Line, Rectangle, Point, Circle, Arc, Polyline, Spline>;
using Geometry = decltype(make_variant(GeometryList{}));

// 兼容旧名字：所有既有调用点继续用 Shape。
using Shape = Geometry;

enum class PinElectricalType {
    Unspecified,
    Input,
    Output,
    Bidirectional,
    Power,
    Passive,
};

enum class PinOrientation {
    Right,
    Left,
    Up,
    Down,
};

// 一个图元 + 它自己的样式；符号 body 逐图元配色。
struct StyledShape {
    Shape shape;
    Style style;

    bool operator==(const StyledShape&) const = default;
};

// 符号库里的引脚：本地坐标，不带父对象；放置时复制成 Component 的子 Pin。
struct SymbolPin {
    Point2 position = Point2::Zero();
    std::string number;
    std::string name;
    PinElectricalType electrical_type = PinElectricalType::Unspecified;
    PinOrientation orientation = PinOrientation::Right;
    double length = 2.54;

    bool operator==(const SymbolPin& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y() &&
               number == other.number && name == other.name &&
               electrical_type == other.electrical_type &&
               orientation == other.orientation && length == other.length;
    }
};

// 多单元符号的后缀风格：A/B/C 或 1/2/3。
enum class SectionSuffixStyle {
    Letter,
    Number,
};

// 一个可实例化的符号单元。实例只持 shared_ptr，不内联复制图元。
struct SymbolSection {
    std::string name;
    std::vector<StyledShape> body;
    // 符号库里带引脚；图纸实例的共享 section 通常为空。
    std::vector<SymbolPin> pins;

    bool operator==(const SymbolSection&) const = default;
};

[[nodiscard]] inline std::shared_ptr<const SymbolSection>
make_symbol_section(std::vector<StyledShape> body, std::string name = {}) {
    SymbolSection section;
    section.name = std::move(name);
    section.body = std::move(body);
    return std::make_shared<const SymbolSection>(std::move(section));
}

// 内容比较：两个实例可能引用不同 section 对象但几何相同。
[[nodiscard]] inline bool
symbol_sections_equal(const std::shared_ptr<const SymbolSection>& first,
                      const std::shared_ptr<const SymbolSection>& second) noexcept {
    if (first == second) {
        return true;
    }
    if (first == nullptr || second == nullptr) {
        return false;
    }
    return *first == *second;
}

// --- 电气语义类型 ---

// 引脚：作为 Component 的子对象，存世界坐标；position 是导线连接的端点。
struct Pin {
    ObjectId parent_id;        // 所属 Component
    Point2 position = Point2::Zero();
    std::string number;        // 引脚编号，如 "1"
    std::string name;          // 引脚名称，如 "VCC"，可空
    PinElectricalType electrical_type = PinElectricalType::Unspecified;
    PinOrientation orientation = PinOrientation::Right;
    double length = 2.5;       // 引脚长度 mm（从 body 边缘伸出）

    bool operator==(const Pin& other) const noexcept {
        return parent_id == other.parent_id && position.x() == other.position.x() &&
               position.y() == other.position.y() && number == other.number &&
               name == other.name && electrical_type == other.electrical_type &&
               orientation == other.orientation && length == other.length;
    }
};

// 元器件实例：符号装饰图形引用共享的 SymbolSection，引脚作为独立子对象
// 通过 parent_id 关联；实例本身不内联 body。
struct Component {
    Point2 position = Point2::Zero();   // 世界原点
    double rotation = 0.0;              // 角度（预留，90° 倍数）
    bool mirrored = false;              // 预留
    std::string reference;              // 位号，如 "R1"
    std::string value;                  // 值，如 "10k"
    std::string footprint;              // 封装，如 "0603"
    std::string manufacturer_part_number;
    // 库符号 ID（如 builtin.resistor）。
    std::string symbol;
    // 多单元器件：单元索引（0 起）、单元总数与后缀样式；单单元符号保持 0/1/Letter。
    std::uint32_t section = 0;
    std::uint32_t section_count = 1;
    SectionSuffixStyle section_suffix = SectionSuffixStyle::Letter;
    // 共享符号外形（本地坐标，随 position/rotation 变换）。
    std::shared_ptr<const SymbolSection> section_body;

    [[nodiscard]] const std::vector<StyledShape>& body_shapes() const noexcept {
        static const std::vector<StyledShape> empty;
        return section_body == nullptr ? empty : section_body->body;
    }

    // 便捷入口：给每个图元套同一个样式。
    void set_shapes(std::vector<Shape> shapes, Style style = {}) {
        std::vector<StyledShape> styled;
        styled.reserve(shapes.size());
        for (Shape& shape : shapes) {
            styled.push_back(StyledShape{std::move(shape), style});
        }
        section_body = make_symbol_section(std::move(styled));
    }

    void set_styled_shapes(std::vector<StyledShape> shapes) {
        section_body = make_symbol_section(std::move(shapes));
    }

    bool operator==(const Component& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y() &&
               rotation == other.rotation && mirrored == other.mirrored &&
               reference == other.reference && value == other.value &&
               footprint == other.footprint &&
               manufacturer_part_number == other.manufacturer_part_number &&
               symbol == other.symbol && section == other.section &&
               section_count == other.section_count && section_suffix == other.section_suffix &&
               symbol_sections_equal(section_body, other.section_body);
    }
};

// 多单元位号分配结果：基位号 + 单元索引。
struct UnitAssignment {
    std::string reference;
    std::uint32_t section = 0;
};

// 单元后缀文本：Letter → A/B/…/Z/AA（26 进制），Number → 1/2/3…
[[nodiscard]] inline std::string section_suffix_text(std::uint32_t section,
                                                     SectionSuffixStyle style)
{
    if (style == SectionSuffixStyle::Number) {
        return std::to_string(static_cast<std::uint64_t>(section) + 1);
    }
    std::string text;
    std::uint32_t value = section + 1;
    while (value > 0) {
        const std::uint32_t remainder = (value - 1) % 26;
        text.insert(text.begin(), static_cast<char>('A' + remainder));
        value = (value - 1) / 26;
    }
    return text;
}

// 显示位号：单单元返回基位号，多单元追加 A/B/C 或 -1/-2 后缀。
// 位号本身（Component::reference）始终是基位号，BOM/ERC/网表按它分组。
[[nodiscard]] inline std::string reference_label(const Component& component)
{
    if (component.reference.empty() || component.section_count <= 1) {
        return component.reference;
    }
    if (component.section_suffix == SectionSuffixStyle::Number) {
        return component.reference + "-" +
               std::to_string(static_cast<std::uint64_t>(component.section) + 1);
    }
    return component.reference +
           section_suffix_text(component.section, SectionSuffixStyle::Letter);
}

// 导线：两个世界端点。
struct Wire {
    Point2 start = Point2::Zero();
    Point2 end = Point2::Zero();

    bool operator==(const Wire& other) const noexcept {
        return start.x() == other.start.x() && start.y() == other.start.y() &&
               end.x() == other.end.x() && end.y() == other.end.y();
    }
};

// 连接点：表示多条导线在该位置的电气连接。
struct Junction {
    Point2 position = Point2::Zero();

    bool operator==(const Junction& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y();
    }
};

// 网络标签：命名网络；同位置或同网络上的标签决定网络名。
struct NetLabel {
    Point2 position = Point2::Zero();
    std::string text;          // 网络名
    double rotation = 0.0;     // 角度

    bool operator==(const NetLabel& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y() &&
               text == other.text && rotation == other.rotation;
    }
};

enum class PortDirection {
    Input,
    Output,
    Bidirectional,
    Passive,
};

// 端口：层次接口，命名语义与 NetLabel 一致（所在网络以端口名命名），
// 同一网络上端口名与标签名不一致时按冲突报告。
struct Port {
    Point2 position = Point2::Zero();
    std::string name;          // 端口名
    double rotation = 0.0;     // 角度
    // 旧文件未保存方向时按无源处理，不参与多驱动检查。
    PortDirection direction = PortDirection::Passive;

    bool operator==(const Port& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y() &&
               name == other.name && rotation == other.rotation && direction == other.direction;
    }
};

// 图纸符号：在父图纸中引用项目里的另一张图纸（按 sheet_id 引用项目节点）。
// position 为左上角，size 为宽高（mm）；同一子图纸可被多次实例化，
// 用 name 区分实例，符号边框上的连接点由 SheetEntry 子对象表示。
struct SheetSymbol {
    Point2 position = Point2::Zero();   // 左上角
    Vector2 size = Vector2(40.0, 25.0); // 宽高 mm（均为正）
    std::string name;                   // 实例名（显示在符号顶部）
    std::string sheet_path;             // 子图纸相对路径（仅用于展示与容错定位）
    std::uint64_t sheet_id = 0;         // 引用的项目图纸节点 id

    bool operator==(const SheetSymbol& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y() &&
               size.x() == other.size.x() && size.y() == other.size.y() &&
               name == other.name && sheet_path == other.sheet_path &&
               sheet_id == other.sheet_id;
    }
};

// 图纸入口：图纸符号边框上的连接点，名称需与子图纸中的 Port 同名。
// 作为 SheetSymbol 的子对象，position 是导线连接的端点（符号边框上）。
struct SheetEntry {
    ObjectId parent_id;                 // 所属 SheetSymbol
    Point2 position = Point2::Zero();   // 边框上的连接锚点
    std::string name;                   // 入口名，对应子图纸端口名
    PortDirection direction = PortDirection::Passive;
    PinOrientation orientation = PinOrientation::Right; // 指向符号内部

    bool operator==(const SheetEntry& other) const noexcept {
        return parent_id == other.parent_id && position.x() == other.position.x() &&
               position.y() == other.position.y() && name == other.name &&
               direction == other.direction && orientation == other.orientation;
    }
};

// 总线：粗线段的命名载体（如 A[7:0]）。原型语义：不短接任何网络，
// 仅按名字展开成员网络清单（A7..A0），供网表面板展示与核对。
struct Bus {
    Point2 start = Point2::Zero();
    Point2 end = Point2::Zero();
    std::string name;          // 可空；带 [msb:lsb] 时展开成员

    bool operator==(const Bus& other) const noexcept {
        return start.x() == other.start.x() && start.y() == other.start.y() &&
               end.x() == other.end.x() && end.y() == other.end.y() && name == other.name;
    }
};

// 总线入口：start 落在总线上，end 接入某个总线成员网络。
// 两端不做电气短接，仅 end 作为导线侧终端参与连通推导。
struct BusEntry {
    Point2 start = Point2::Zero();
    Point2 end = Point2::Zero();

    bool operator==(const BusEntry& other) const noexcept {
        return start.x() == other.start.x() && start.y() == other.start.y() &&
               end.x() == other.end.x() && end.y() == other.end.y();
    }
};

// 空脚标记（No Connect）：画在引脚上的 X 形标记，声明该引脚有意不连接。
// 它不参与连通推导，仅用于抑制 ERC 的未连接引脚告警。
struct NoConnect {
    Point2 position = Point2::Zero();

    bool operator==(const NoConnect& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y();
    }
};

enum class TextAlignment {
    Left,
    Center,
    Right,
};

// 文字：纯装饰文本，不参与电气推导；height 为字高（mm）。
// position 为首行基线的对齐锚点，'\n' 分隔后续行。
struct Text {
    Point2 position = Point2::Zero();
    std::string text;
    double rotation = 0.0;     // 角度
    double height = 2.5;       // 字高 mm
    TextAlignment alignment = TextAlignment::Left;
    bool bold = false;
    bool italic = false;

    bool operator==(const Text& other) const noexcept {
        return position.x() == other.position.x() && position.y() == other.position.y() &&
               text == other.text && rotation == other.rotation && height == other.height &&
               alignment == other.alignment && bold == other.bold && italic == other.italic;
    }
};

// 顶层实体 variant：装饰图形 + 电气实体。
using Entity = std::variant<Line, Rectangle, Point, Circle, Arc, Polyline, Spline, Component, Pin,
                            Wire, Junction, NetLabel, Port, SheetSymbol, SheetEntry, Bus, BusEntry,
                            NoConnect, Text>;

struct Object {
    ObjectId id;
    Entity entity = Line{};
    Style style;
    bool visible = true;
    bool locked = false;
    // 绘制与命中层级；相同层级时 ObjectId 较大者在上。旧文件缺省为 0。
    std::int64_t z_order = 0;

    bool operator==(const Object&) const = default;
};

enum class ObjectType {
    Line,
    Rectangle,
    Point,
    Circle,
    Arc,
    Polyline,
    Spline,
    Component,
    Pin,
    Wire,
    Junction,
    NetLabel,
    Port,
    SheetSymbol,
    SheetEntry,
    Bus,
    BusEntry,
    NoConnect,
    Text,
};

[[nodiscard]] ObjectType type_of(const Shape& shape) noexcept;
[[nodiscard]] ObjectType type_of(const Entity& entity) noexcept;
[[nodiscard]] ObjectType type_of(const Object& object) noexcept;
// 从下到上的稳定层级顺序：先比较 z_order，再比较 ObjectId。
[[nodiscard]] bool z_order_less(const Object& first, const Object& second) noexcept;
[[nodiscard]] std::string_view type_name(ObjectType type) noexcept;

[[nodiscard]] bool is_valid(const Shape& shape) noexcept;
[[nodiscard]] bool is_valid(const Entity& entity) noexcept;
[[nodiscard]] bool is_valid(const Style& style) noexcept;
[[nodiscard]] bool is_valid(const Object& object) noexcept;

[[nodiscard]] Rect2 bounds(const Shape& shape) noexcept;
[[nodiscard]] Rect2 bounds(const Entity& entity) noexcept;
[[nodiscard]] Rect2 bounds(const Object& object) noexcept;

void translate(Shape& shape, const Vector2& delta) noexcept;
void translate(Entity& entity, const Vector2& delta) noexcept;
[[nodiscard]] Shape translated(Shape shape, const Vector2& delta) noexcept;
[[nodiscard]] Entity translated(Entity entity, const Vector2& delta) noexcept;

// 位姿变换：局部偏移先镜像 x，再按 rotation（度，逆时针）旋转。
[[nodiscard]] Vector2 transform_local(const Vector2& local,
                                      double rotation,
                                      bool mirrored) noexcept;
// transform_local 的逆变换：由世界偏移还原局部偏移。
[[nodiscard]] Vector2 inverse_transform_local(const Vector2& world_offset,
                                              double rotation,
                                              bool mirrored) noexcept;
// 引脚朝向随位姿一起变换。
[[nodiscard]] PinOrientation transform_orientation(PinOrientation orientation,
                                                   double rotation,
                                                   bool mirrored) noexcept;
// 引脚朝向对应的单位方向向量。
[[nodiscard]] Vector2 orientation_direction(PinOrientation orientation) noexcept;
// 本地图形在给定位姿下的世界包围盒。
[[nodiscard]] Rect2 transformed_bounds(const Shape& local,
                                       const Point2& origin,
                                       double rotation,
                                       bool mirrored) noexcept;

[[nodiscard]] bool hit_test(const Object& object,
                            const Point2& point,
                            double tolerance = 0.0) noexcept;
[[nodiscard]] bool intersects(const Object& object, const Rect2& rect) noexcept;

// --- 元素级重载 ---------------------------------------------------------
// 容器级 API（Shape/Entity/Object）只做一层 std::visit 转发；新增图元或
// 实体类型时，这里缺一个重载就会在编译期报错，而不会静默退化成点。
[[nodiscard]] bool is_valid(const Line& value) noexcept;
[[nodiscard]] bool is_valid(const Rectangle& value) noexcept;
[[nodiscard]] bool is_valid(const Point& value) noexcept;
[[nodiscard]] bool is_valid(const Circle& value) noexcept;
[[nodiscard]] bool is_valid(const Arc& value) noexcept;
[[nodiscard]] bool is_valid(const Polyline& value) noexcept;
[[nodiscard]] bool is_valid(const Spline& value) noexcept;
[[nodiscard]] bool is_valid(const Component& value) noexcept;
[[nodiscard]] bool is_valid(const Pin& value) noexcept;
[[nodiscard]] bool is_valid(const Wire& value) noexcept;
[[nodiscard]] bool is_valid(const Junction& value) noexcept;
[[nodiscard]] bool is_valid(const NetLabel& value) noexcept;
[[nodiscard]] bool is_valid(const Port& value) noexcept;
[[nodiscard]] bool is_valid(const SheetSymbol& value) noexcept;
[[nodiscard]] bool is_valid(const SheetEntry& value) noexcept;
[[nodiscard]] bool is_valid(const Bus& value) noexcept;
[[nodiscard]] bool is_valid(const BusEntry& value) noexcept;
[[nodiscard]] bool is_valid(const NoConnect& value) noexcept;
[[nodiscard]] bool is_valid(const Text& value) noexcept;

[[nodiscard]] Rect2 bounds(const Line& value) noexcept;
[[nodiscard]] Rect2 bounds(const Rectangle& value) noexcept;
[[nodiscard]] Rect2 bounds(const Point& value) noexcept;
[[nodiscard]] Rect2 bounds(const Circle& value) noexcept;
[[nodiscard]] Rect2 bounds(const Arc& value) noexcept;
[[nodiscard]] Rect2 bounds(const Polyline& value) noexcept;
[[nodiscard]] Rect2 bounds(const Spline& value) noexcept;
[[nodiscard]] Rect2 bounds(const Component& value) noexcept;
[[nodiscard]] Rect2 bounds(const Pin& value) noexcept;
[[nodiscard]] Rect2 bounds(const Wire& value) noexcept;
[[nodiscard]] Rect2 bounds(const Junction& value) noexcept;
[[nodiscard]] Rect2 bounds(const NetLabel& value) noexcept;
[[nodiscard]] Rect2 bounds(const Port& value) noexcept;
[[nodiscard]] Rect2 bounds(const SheetSymbol& value) noexcept;
[[nodiscard]] Rect2 bounds(const SheetEntry& value) noexcept;
[[nodiscard]] Rect2 bounds(const Bus& value) noexcept;
[[nodiscard]] Rect2 bounds(const BusEntry& value) noexcept;
[[nodiscard]] Rect2 bounds(const NoConnect& value) noexcept;
[[nodiscard]] Rect2 bounds(const Text& value) noexcept;

void translate(Line& value, const Vector2& delta) noexcept;
void translate(Rectangle& value, const Vector2& delta) noexcept;
void translate(Point& value, const Vector2& delta) noexcept;
void translate(Circle& value, const Vector2& delta) noexcept;
void translate(Arc& value, const Vector2& delta) noexcept;
void translate(Polyline& value, const Vector2& delta) noexcept;
void translate(Spline& value, const Vector2& delta) noexcept;
void translate(Component& value, const Vector2& delta) noexcept;
void translate(Pin& value, const Vector2& delta) noexcept;
void translate(Wire& value, const Vector2& delta) noexcept;
void translate(Junction& value, const Vector2& delta) noexcept;
void translate(NetLabel& value, const Vector2& delta) noexcept;
void translate(Port& value, const Vector2& delta) noexcept;
void translate(SheetSymbol& value, const Vector2& delta) noexcept;
void translate(SheetEntry& value, const Vector2& delta) noexcept;
void translate(Bus& value, const Vector2& delta) noexcept;
void translate(BusEntry& value, const Vector2& delta) noexcept;
void translate(NoConnect& value, const Vector2& delta) noexcept;
void translate(Text& value, const Vector2& delta) noexcept;

// --- 图元契约 -----------------------------------------------------------
// 任何放进 Shape/Entity 的图元都必须完整实现这三件事；只实现一部分的
// 类型会在下面的 static_assert 处暴露。
template <class T>
concept Primitive = std::is_nothrow_move_constructible_v<T> &&
                    requires(const T& value, T& mutable_value, const Vector2& delta) {
                        { bounds(value) } -> std::convertible_to<Rect2>;
                        { is_valid(value) } -> std::convertible_to<bool>;
                        translate(mutable_value, delta);
                    };

template <class List>
struct all_primitives;

template <class... Types>
struct all_primitives<TypeList<Types...>>
    : std::bool_constant<(Primitive<Types> && ...)> {};

static_assert(all_primitives<GeometryList>::value,
              "GeometryList 中有类型不满足 Primitive 契约");

template <class T, class V>
inline constexpr bool variant_has = false;

template <class T, class... Ts>
inline constexpr bool variant_has<T, std::variant<Ts...>> =
    (std::is_same_v<T, Ts> || ...);

template <class List, class V>
struct subset_of;

template <class... Types, class V>
struct subset_of<TypeList<Types...>, V>
    : std::bool_constant<(variant_has<Types, V> && ...)> {};

static_assert(subset_of<GeometryList, Entity>::value,
              "Geometry 的每个成员都必须也是 Entity 的成员");

// 类型名表与 Entity 的 variant 顺序一一对应；漏写、多写或顺序错位都会在
// 下面的 static_assert 或运行期测试中暴露。
inline constexpr auto kTypeNames = std::to_array<std::string_view>({
    "line",        "rectangle",   "point",       "circle",      "arc",
    "polyline",    "spline",      "component",   "pin",         "wire",
    "junction",    "netlabel",    "port",        "sheet_symbol", "sheet_entry",
    "bus",         "bus_entry",   "no_connect",  "text",
});
static_assert(kTypeNames.size() == std::variant_size_v<Entity>,
              "kTypeNames 与 Entity 的图元数量不一致");
static_assert(static_cast<std::size_t>(ObjectType::Text) + 1 ==
                  std::variant_size_v<Entity>,
              "ObjectType 与 Entity 的枚举顺序不一致");

} // namespace eda::core

namespace std {

template <>
struct hash<eda::core::ObjectId> {
    std::size_t operator()(eda::core::ObjectId id) const noexcept {
        return std::hash<std::uint64_t>{}(id.value);
    }
};

} // namespace std
