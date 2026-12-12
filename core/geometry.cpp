#include "core/geometry.h"

#include "core/object.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace eda::core {
namespace {

// 归一到 0..3 个 90° 步进，供精确整数旋转使用。
int quarter_turns(double rotation) noexcept {
    const double turns = rotation / 90.0;
    int value = static_cast<int>(std::llround(turns)) % 4;
    if (value < 0) {
        value += 4;
    }
    return value;
}

bool is_quarter_turn(double rotation) noexcept {
    const double turns = rotation / 90.0;
    return std::abs(turns - std::round(turns)) <= 1e-9;
}

Vector2 rotate_exact(const Vector2& value, int quarters) noexcept {
    switch (quarters) {
    case 1:
        return {-value.y(), value.x()};
    case 2:
        return {-value.x(), -value.y()};
    case 3:
        return {value.y(), -value.x()};
    default:
        return value;
    }
}

Vector2 rotate_general(const Vector2& value, double rotation) noexcept {
    const double radians = rotation * std::numbers::pi / 180.0;
    const double cosine = std::cos(radians);
    const double sine = std::sin(radians);
    return {cosine * value.x() - sine * value.y(), sine * value.x() + cosine * value.y()};
}

Vector2 nan_vector() noexcept {
    return Vector2::Constant(std::numeric_limits<double>::quiet_NaN());
}

} // namespace

Vector2 orientation_direction(PinOrientation orientation) noexcept {
    switch (orientation) {
    case PinOrientation::Right:
        return {1.0, 0.0};
    case PinOrientation::Left:
        return {-1.0, 0.0};
    case PinOrientation::Up:
        return {0.0, 1.0};
    case PinOrientation::Down:
        return {0.0, -1.0};
    }
    return {1.0, 0.0};
}

Vector2 transform_local(const Vector2& local, double rotation, bool mirrored) noexcept {
    if (!std::isfinite(rotation)) {
        return nan_vector();
    }
    Vector2 value = local;
    if (mirrored) {
        value.x() = -value.x();
    }
    if (is_quarter_turn(rotation)) {
        return rotate_exact(value, quarter_turns(rotation));
    }
    return rotate_general(value, rotation);
}

Vector2 inverse_transform_local(const Vector2& world_offset,
                                double rotation,
                                bool mirrored) noexcept {
    if (!std::isfinite(rotation)) {
        return nan_vector();
    }
    const Vector2 value = is_quarter_turn(rotation)
                              ? rotate_exact(world_offset, (4 - quarter_turns(rotation)) % 4)
                              : rotate_general(world_offset, -rotation);
    Vector2 result = value;
    if (mirrored) {
        result.x() = -result.x();
    }
    return result;
}

PinOrientation transform_orientation(PinOrientation orientation,
                                     double rotation,
                                     bool mirrored) noexcept {
    const Vector2 direction =
        transform_local(orientation_direction(orientation), rotation, mirrored);
    const std::array<PinOrientation, 4> candidates = {
        PinOrientation::Right,
        PinOrientation::Left,
        PinOrientation::Up,
        PinOrientation::Down,
    };
    PinOrientation best = PinOrientation::Right;
    double best_dot = -std::numeric_limits<double>::infinity();
    for (const PinOrientation candidate : candidates) {
        const double dot = direction.dot(orientation_direction(candidate));
        if (dot > best_dot) {
            best_dot = dot;
            best = candidate;
        }
    }
    return best;
}

Rect2 transformed_bounds(const Shape& local,
                         const Point2& origin,
                         double rotation,
                         bool mirrored) noexcept {
    return std::visit([&](const auto& value) -> Rect2 {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            const Point2 start = origin + transform_local(value.start, rotation, mirrored);
            const Point2 end = origin + transform_local(value.end, rotation, mirrored);
            return make_rect(start, end);
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            const std::array<Point2, 4> corners = {
                value.position,
                value.position + Vector2(value.size.x(), 0.0),
                value.position + value.size,
                value.position + Vector2(0.0, value.size.y()),
            };
            const Point2 first = origin + transform_local(corners[0], rotation, mirrored);
            Rect2 result(first, first);
            for (std::size_t index = 1; index < corners.size(); ++index) {
                const Point2 corner = origin + transform_local(corners[index], rotation, mirrored);
                result.extend(corner);
            }
            return result;
        } else {
            const Point2 position = origin + transform_local(value.position, rotation, mirrored);
            return Rect2(position, position);
        }
    }, local);
}

bool is_finite(const Point2& point) noexcept {
    return point.allFinite();
}

bool is_finite(const Rect2& rect) noexcept {
    return rect.min().allFinite() && rect.max().allFinite();
}

Rect2 make_rect(const Point2& first, const Point2& second) noexcept {
    return Rect2(first.cwiseMin(second), first.cwiseMax(second));
}

Rect2 expanded(const Rect2& rect, double amount) noexcept {
    if (rect.isEmpty()) {
        return rect;
    }
    const Vector2 offset = Vector2::Constant(amount);
    return Rect2(rect.min() - offset, rect.max() + offset);
}

double distance_squared(const Point2& point,
                        const Point2& segment_start,
                        const Point2& segment_end) noexcept {
    const Vector2 segment = segment_end - segment_start;
    const double length_squared = segment.squaredNorm();
    if (length_squared == 0.0) {
        return (point - segment_start).squaredNorm();
    }

    const double projection = std::clamp((point - segment_start).dot(segment) / length_squared,
                                         0.0,
                                         1.0);
    const Point2 closest = segment_start + projection * segment;
    return (point - closest).squaredNorm();
}

bool segment_intersects(const Point2& start, const Point2& end, const Rect2& rect) noexcept {
    if (rect.isEmpty() || !is_finite(start) || !is_finite(end) || !is_finite(rect) ||
        !make_rect(start, end).intersects(rect)) {
        return false;
    }

    const Vector2 delta = end - start;
    const std::array<double, 4> p = {-delta.x(), delta.x(), -delta.y(), delta.y()};
    const std::array<double, 4> q = {
        start.x() - rect.min().x(),
        rect.max().x() - start.x(),
        start.y() - rect.min().y(),
        rect.max().y() - start.y(),
    };

    double entering = 0.0;
    double leaving = 1.0;
    for (std::size_t index = 0; index < p.size(); ++index) {
        if (p[index] == 0.0) {
            if (q[index] < 0.0) {
                return false;
            }
            continue;
        }

        const double ratio = q[index] / p[index];
        if (p[index] < 0.0) {
            if (ratio > leaving) {
                return false;
            }
            entering = std::max(entering, ratio);
        } else {
            if (ratio < entering) {
                return false;
            }
            leaving = std::min(leaving, ratio);
        }
    }
    return entering <= leaving;
}

std::vector<Point2> sample_arc(const Point2& center, double radius, double start_degrees,
                               double end_degrees, int segments) {
    double sweep = end_degrees - start_degrees;
    while (sweep <= 0.0) {
        sweep += 360.0;
    }
    const int count = std::max(2, segments);
    std::vector<Point2> points;
    points.reserve(static_cast<std::size_t>(count) + 1);
    for (int index = 0; index <= count; ++index) {
        const double degrees = start_degrees + sweep * index / count;
        const double radians = degrees * std::numbers::pi / 180.0;
        points.emplace_back(center.x() + radius * std::cos(radians),
                            center.y() + radius * std::sin(radians));
    }
    return points;
}

std::vector<Point2> sample_spline(const std::vector<Point2>& points, int samples_per_segment) {
    if (points.size() < 2) {
        return points;
    }
    const int steps = std::max(1, samples_per_segment);
    std::vector<Point2> result;
    result.reserve((points.size() - 1) * static_cast<std::size_t>(steps) + 1);
    result.push_back(points.front());
    for (std::size_t index = 0; index + 1 < points.size(); ++index) {
        const Point2& p0 = points[index == 0 ? 0 : index - 1];
        const Point2& p1 = points[index];
        const Point2& p2 = points[index + 1];
        const Point2& p3 = points[index + 2 < points.size() ? index + 2 : points.size() - 1];
        for (int step = 1; step <= steps; ++step) {
            const double t = static_cast<double>(step) / steps;
            const double t2 = t * t;
            const double t3 = t2 * t;
            const Point2 value =
                0.5 * ((2.0 * p1) + (-p0 + p2) * t +
                       (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2 +
                       (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3);
            result.push_back(value);
        }
    }
    return result;
}

namespace {

// Component body 图形在世界坐标下的包围盒（应用位置、旋转与镜像）。
Rect2 component_world_bounds(const Component& component) noexcept {
    Rect2 result;
    bool has_geometry = false;
    for (const Shape& local : component.body) {
        const Rect2 world = transformed_bounds(local, component.position, component.rotation,
                                               component.mirrored);
        if (world.isEmpty()) {
            continue;
        }
        if (!has_geometry) {
            result = world;
            has_geometry = true;
        } else {
            result.extend(world);
        }
    }
    if (!has_geometry) {
        // body 为空时退化为以原点为中心的微小框，保证可命中。
        const Vector2 half = Vector2::Constant(0.5);
        return Rect2(component.position - half, component.position + half);
    }
    return result;
}

// 点实体（Pin/Junction/NetLabel）以 position 为中心的包围盒。
Rect2 point_entity_bounds(const Point2& position, double padding) noexcept {
    const Vector2 half = Vector2::Constant(std::max(padding, 0.5));
    return Rect2(position - half, position + half);
}

// 文字估算包围盒：按最长行估算宽度，行距为 1.2 × 字高；
// position 是首行基线的左/中/右对齐锚点，后续行沿本地下方向排列。
Rect2 text_bounds(const Text& text) noexcept {
    std::size_t max_characters = 0;
    std::size_t line_count = 1;
    std::size_t line_start = 0;
    for (std::size_t index = 0; index <= text.text.size(); ++index) {
        if (index != text.text.size() && text.text[index] != '\n') {
            continue;
        }
        max_characters = std::max(max_characters, index - line_start);
        if (index != text.text.size()) {
            ++line_count;
            line_start = index + 1;
        }
    }

    const double width = std::max(0.5, 0.6 * text.height *
                                           static_cast<double>(max_characters));
    const double line_spacing = 1.2 * text.height;
    double left = 0.0;
    double right = width;
    if (text.alignment == TextAlignment::Center) {
        left = -width * 0.5;
        right = width * 0.5;
    } else if (text.alignment == TextAlignment::Right) {
        left = -width;
        right = 0.0;
    }
    const double bottom = -static_cast<double>(line_count - 1) * line_spacing;
    const double top = std::max(0.5, text.height);
    const double radians = text.rotation * 3.14159265358979323846 / 180.0;
    const Vector2 along(std::cos(radians), std::sin(radians));
    const Vector2 up(-std::sin(radians), std::cos(radians));
    Rect2 result(text.position + left * along + bottom * up,
                 text.position + left * along + bottom * up);
    result.extend(text.position + right * along + bottom * up);
    result.extend(text.position + left * along + top * up);
    result.extend(text.position + right * along + top * up);
    return result;
}

Rect2 points_bounds(const std::vector<Point2>& points) noexcept {
    if (points.empty()) {
        return Rect2();
    }
    Rect2 result(points.front(), points.front());
    for (const Point2& point : points) {
        result.extend(point);
    }
    return result;
}

bool points_hit(const std::vector<Point2>& points, bool closed, const Point2& point,
                double radius_squared) noexcept {
    if (points.empty()) {
        return false;
    }
    if (points.size() == 1) {
        return (point - points.front()).squaredNorm() <= radius_squared;
    }
    for (std::size_t index = 0; index + 1 < points.size(); ++index) {
        if (distance_squared(point, points[index], points[index + 1]) <= radius_squared) {
            return true;
        }
    }
    return closed && points.size() > 2 &&
           distance_squared(point, points.back(), points.front()) <= radius_squared;
}

bool points_intersect(const std::vector<Point2>& points, bool closed, const Rect2& rect,
                      double padding) noexcept {
    if (points.empty()) {
        return false;
    }
    const Rect2 expanded_rect = expanded(rect, padding);
    if (points.size() == 1) {
        return expanded_rect.contains(points.front());
    }
    for (std::size_t index = 0; index + 1 < points.size(); ++index) {
        if (segment_intersects(points[index], points[index + 1], expanded_rect)) {
            return true;
        }
    }
    return closed && points.size() > 2 &&
           segment_intersects(points.back(), points.front(), expanded_rect);
}

} // namespace

ObjectType type_of(const Shape& shape) noexcept {
    return std::visit([](const auto& value) -> ObjectType {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            return ObjectType::Line;
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            return ObjectType::Rectangle;
        } else {
            return ObjectType::Point;
        }
    }, shape);
}

ObjectType type_of(const Entity& entity) noexcept {
    return std::visit([](const auto& value) -> ObjectType {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            return ObjectType::Line;
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            return ObjectType::Rectangle;
        } else if constexpr (std::is_same_v<T, Point>) {
            return ObjectType::Point;
        } else if constexpr (std::is_same_v<T, Circle>) {
            return ObjectType::Circle;
        } else if constexpr (std::is_same_v<T, Arc>) {
            return ObjectType::Arc;
        } else if constexpr (std::is_same_v<T, Polyline>) {
            return ObjectType::Polyline;
        } else if constexpr (std::is_same_v<T, Spline>) {
            return ObjectType::Spline;
        } else if constexpr (std::is_same_v<T, Component>) {
            return ObjectType::Component;
        } else if constexpr (std::is_same_v<T, Pin>) {
            return ObjectType::Pin;
        } else if constexpr (std::is_same_v<T, Wire>) {
            return ObjectType::Wire;
        } else if constexpr (std::is_same_v<T, Junction>) {
            return ObjectType::Junction;
        } else if constexpr (std::is_same_v<T, NetLabel>) {
            return ObjectType::NetLabel;
        } else if constexpr (std::is_same_v<T, Port>) {
            return ObjectType::Port;
        } else if constexpr (std::is_same_v<T, SheetSymbol>) {
            return ObjectType::SheetSymbol;
        } else if constexpr (std::is_same_v<T, SheetEntry>) {
            return ObjectType::SheetEntry;
        } else if constexpr (std::is_same_v<T, Bus>) {
            return ObjectType::Bus;
        } else if constexpr (std::is_same_v<T, BusEntry>) {
            return ObjectType::BusEntry;
        } else if constexpr (std::is_same_v<T, NoConnect>) {
            return ObjectType::NoConnect;
        } else {
            return ObjectType::Text;
        }
    }, entity);
}

ObjectType type_of(const Object& object) noexcept {
    return type_of(object.entity);
}

bool z_order_less(const Object& first, const Object& second) noexcept {
    if (first.z_order != second.z_order) {
        return first.z_order < second.z_order;
    }
    return first.id < second.id;
}

std::string_view type_name(ObjectType type) noexcept {
    switch (type) {
    case ObjectType::Line:
        return "line";
    case ObjectType::Rectangle:
        return "rectangle";
    case ObjectType::Point:
        return "point";
    case ObjectType::Circle:
        return "circle";
    case ObjectType::Arc:
        return "arc";
    case ObjectType::Polyline:
        return "polyline";
    case ObjectType::Spline:
        return "spline";
    case ObjectType::Component:
        return "component";
    case ObjectType::Pin:
        return "pin";
    case ObjectType::Wire:
        return "wire";
    case ObjectType::Junction:
        return "junction";
    case ObjectType::NetLabel:
        return "netlabel";
    case ObjectType::Port:
        return "port";
    case ObjectType::SheetSymbol:
        return "sheet_symbol";
    case ObjectType::SheetEntry:
        return "sheet_entry";
    case ObjectType::Bus:
        return "bus";
    case ObjectType::BusEntry:
        return "bus_entry";
    case ObjectType::NoConnect:
        return "no_connect";
    case ObjectType::Text:
        return "text";
    }
    return "unknown";
}

bool is_valid(const Shape& shape) noexcept {
    return std::visit([](const auto& value) {
        if constexpr (std::is_same_v<std::decay_t<decltype(value)>, Line>) {
            return value.start.allFinite() && value.end.allFinite();
        } else if constexpr (std::is_same_v<std::decay_t<decltype(value)>, Rectangle>) {
            return value.position.allFinite() && value.size.allFinite();
        } else {
            return value.position.allFinite();
        }
    }, shape);
}

bool is_valid(const Entity& entity) noexcept {
    return std::visit([](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            return value.start.allFinite() && value.end.allFinite();
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            return value.position.allFinite() && value.size.allFinite();
        } else if constexpr (std::is_same_v<T, Point>) {
            return value.position.allFinite();
        } else if constexpr (std::is_same_v<T, Circle>) {
            return value.center.allFinite() && std::isfinite(value.radius) && value.radius > 0.0;
        } else if constexpr (std::is_same_v<T, Arc>) {
            return value.center.allFinite() && std::isfinite(value.radius) && value.radius > 0.0 &&
                   std::isfinite(value.start_angle) && std::isfinite(value.end_angle);
        } else if constexpr (std::is_same_v<T, Polyline>) {
            if (value.points.size() < 2) {
                return false;
            }
            return std::all_of(value.points.begin(), value.points.end(),
                               [](const Point2& point) { return point.allFinite(); });
        } else if constexpr (std::is_same_v<T, Spline>) {
            if (value.points.size() < 2) {
                return false;
            }
            return std::all_of(value.points.begin(), value.points.end(),
                               [](const Point2& point) { return point.allFinite(); });
        } else if constexpr (std::is_same_v<T, Component>) {
            if (!value.position.allFinite() || !std::isfinite(value.rotation)) {
                return false;
            }
            for (const Shape& local : value.body) {
                if (!is_valid(local)) {
                    return false;
                }
            }
            return true;
        } else if constexpr (std::is_same_v<T, Pin>) {
            return static_cast<bool>(value.parent_id) && value.position.allFinite() &&
                   std::isfinite(value.length) && value.length >= 0.0;
        } else if constexpr (std::is_same_v<T, Wire>) {
            return value.start.allFinite() && value.end.allFinite();
        } else if constexpr (std::is_same_v<T, Junction>) {
            return value.position.allFinite();
        } else if constexpr (std::is_same_v<T, NetLabel>) {
            return value.position.allFinite() && std::isfinite(value.rotation);
        } else if constexpr (std::is_same_v<T, Port>) {
            return value.position.allFinite() && std::isfinite(value.rotation) &&
                   !value.name.empty();
        } else if constexpr (std::is_same_v<T, SheetSymbol>) {
            return value.position.allFinite() && value.size.allFinite() &&
                   value.size.x() > 0.0 && value.size.y() > 0.0 && value.sheet_id != 0;
        } else if constexpr (std::is_same_v<T, SheetEntry>) {
            return static_cast<bool>(value.parent_id) && value.position.allFinite();
        } else if constexpr (std::is_same_v<T, Bus> || std::is_same_v<T, BusEntry>) {
            return value.start.allFinite() && value.end.allFinite();
        } else if constexpr (std::is_same_v<T, NoConnect>) {
            return value.position.allFinite();
        } else {
            return value.position.allFinite() && std::isfinite(value.rotation) &&
                   std::isfinite(value.height) && value.height > 0.0 && !value.text.empty();
        }
    }, entity);
}

bool is_valid(const Style& style) noexcept {
    return std::isfinite(style.line_width) && style.line_width >= 0.0;
}

bool is_valid(const Object& object) noexcept {
    return static_cast<bool>(object.id) && is_valid(object.entity) && is_valid(object.style);
}

Rect2 bounds(const Shape& shape) noexcept {
    return std::visit([](const auto& value) -> Rect2 {
        if constexpr (std::is_same_v<std::decay_t<decltype(value)>, Line>) {
            return make_rect(value.start, value.end);
        } else if constexpr (std::is_same_v<std::decay_t<decltype(value)>, Rectangle>) {
            return make_rect(value.position, value.position + value.size);
        } else {
            return Rect2(value.position, value.position);
        }
    }, shape);
}

Rect2 bounds(const Entity& entity) noexcept {
    return std::visit([](const auto& value) -> Rect2 {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            return make_rect(value.start, value.end);
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            return make_rect(value.position, value.position + value.size);
        } else if constexpr (std::is_same_v<T, Point>) {
            return Rect2(value.position, value.position);
        } else if constexpr (std::is_same_v<T, Circle>) {
            const Vector2 half = Vector2::Constant(value.radius);
            return Rect2(value.center - half, value.center + half);
        } else if constexpr (std::is_same_v<T, Arc>) {
            return points_bounds(sample_arc(value.center, value.radius, value.start_angle,
                                            value.end_angle, 96));
        } else if constexpr (std::is_same_v<T, Polyline>) {
            return points_bounds(value.points);
        } else if constexpr (std::is_same_v<T, Spline>) {
            return points_bounds(sample_spline(value.points));
        } else if constexpr (std::is_same_v<T, Component>) {
            return component_world_bounds(value);
        } else if constexpr (std::is_same_v<T, SheetSymbol>) {
            return make_rect(value.position, value.position + value.size);
        } else if constexpr (std::is_same_v<T, Pin> || std::is_same_v<T, SheetEntry>) {
            return point_entity_bounds(value.position, 0.5);
        } else if constexpr (std::is_same_v<T, Wire> || std::is_same_v<T, Bus> ||
                             std::is_same_v<T, BusEntry>) {
            return make_rect(value.start, value.end);
        } else if constexpr (std::is_same_v<T, Junction>) {
            return point_entity_bounds(value.position, 0.5);
        } else if constexpr (std::is_same_v<T, NoConnect>) {
            return point_entity_bounds(value.position, 0.6);
        } else if constexpr (std::is_same_v<T, Text>) {
            return text_bounds(value);
        } else {
            return point_entity_bounds(value.position, 0.5);
        }
    }, entity);
}

Rect2 bounds(const Object& object) noexcept {
    return expanded(bounds(object.entity), std::max(0.0, object.style.line_width) * 0.5);
}

void translate(Shape& shape, const Vector2& delta) noexcept {
    std::visit([&delta](auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            value.start += delta;
            value.end += delta;
        } else {
            value.position += delta;
        }
    }, shape);
}

void translate(Entity& entity, const Vector2& delta) noexcept {
    std::visit([&delta](auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            value.start += delta;
            value.end += delta;
        } else if constexpr (std::is_same_v<T, Wire> || std::is_same_v<T, Bus> ||
                             std::is_same_v<T, BusEntry>) {
            value.start += delta;
            value.end += delta;
        } else if constexpr (std::is_same_v<T, Component>) {
            // body 为本地坐标，仅移动原点。
            value.position += delta;
        } else if constexpr (std::is_same_v<T, SheetSymbol>) {
            value.position += delta;
        } else if constexpr (std::is_same_v<T, Circle> || std::is_same_v<T, Arc>) {
            value.center += delta;
        } else if constexpr (std::is_same_v<T, Polyline> || std::is_same_v<T, Spline>) {
            for (Point2& point : value.points) {
                point += delta;
            }
        } else if constexpr (std::is_same_v<T, Rectangle> || std::is_same_v<T, Point> ||
                             std::is_same_v<T, Pin> || std::is_same_v<T, Junction> ||
                             std::is_same_v<T, NetLabel> || std::is_same_v<T, Port> ||
                             std::is_same_v<T, SheetEntry> || std::is_same_v<T, NoConnect> ||
                             std::is_same_v<T, Text>) {
            value.position += delta;
        }
    }, entity);
}

Shape translated(Shape shape, const Vector2& delta) noexcept {
    translate(shape, delta);
    return shape;
}

Entity translated(Entity entity, const Vector2& delta) noexcept {
    translate(entity, delta);
    return entity;
}

bool hit_test(const Object& object, const Point2& point, double tolerance) noexcept {
    if (!is_finite(point) || !std::isfinite(tolerance)) {
        return false;
    }

    const double radius = std::max(0.0, object.style.line_width) * 0.5 +
                          std::max(0.0, tolerance);
    return std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            return distance_squared(point, value.start, value.end) <= radius * radius;
        } else if constexpr (std::is_same_v<T, Wire> || std::is_same_v<T, Bus> ||
                             std::is_same_v<T, BusEntry>) {
            return distance_squared(point, value.start, value.end) <= radius * radius;
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            return bounds(object).contains(point);
        } else if constexpr (std::is_same_v<T, Component>) {
            return bounds(object).contains(point);
        } else if constexpr (std::is_same_v<T, SheetSymbol>) {
            return bounds(object).contains(point);
        } else if constexpr (std::is_same_v<T, Text>) {
            return bounds(object).contains(point);
        } else if constexpr (std::is_same_v<T, Point>) {
            return (point - value.position).squaredNorm() <= radius * radius;
        } else if constexpr (std::is_same_v<T, Circle>) {
            return points_hit(sample_arc(value.center, value.radius, 0.0, 360.0, 64), true, point,
                              radius * radius);
        } else if constexpr (std::is_same_v<T, Arc>) {
            return points_hit(sample_arc(value.center, value.radius, value.start_angle,
                                         value.end_angle, 48),
                              false, point, radius * radius);
        } else if constexpr (std::is_same_v<T, Polyline>) {
            return points_hit(value.points, value.closed, point, radius * radius);
        } else if constexpr (std::is_same_v<T, Spline>) {
            return points_hit(sample_spline(value.points), false, point, radius * radius);
        } else if constexpr (std::is_same_v<T, Pin> || std::is_same_v<T, Junction> ||
                             std::is_same_v<T, NetLabel> || std::is_same_v<T, Port> ||
                             std::is_same_v<T, SheetEntry> || std::is_same_v<T, NoConnect>) {
            return (point - value.position).squaredNorm() <= radius * radius;
        }
        return false;
    }, object.entity);
}

bool intersects(const Object& object, const Rect2& rect) noexcept {
    if (rect.isEmpty() || !is_finite(rect)) {
        return false;
    }

    const double padding = std::max(0.0, object.style.line_width) * 0.5;
    return std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            return segment_intersects(value.start, value.end, expanded(rect, padding));
        } else if constexpr (std::is_same_v<T, Wire> || std::is_same_v<T, Bus> ||
                             std::is_same_v<T, BusEntry>) {
            return segment_intersects(value.start, value.end, expanded(rect, padding));
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            return bounds(object).intersects(rect);
        } else if constexpr (std::is_same_v<T, Component>) {
            return bounds(object).intersects(rect);
        } else if constexpr (std::is_same_v<T, SheetSymbol>) {
            return bounds(object).intersects(rect);
        } else if constexpr (std::is_same_v<T, Text>) {
            return bounds(object).intersects(rect);
        } else if constexpr (std::is_same_v<T, Point>) {
            return expanded(rect, padding).contains(value.position);
        } else if constexpr (std::is_same_v<T, Circle>) {
            return points_intersect(sample_arc(value.center, value.radius, 0.0, 360.0, 64), true,
                                    rect, padding);
        } else if constexpr (std::is_same_v<T, Arc>) {
            return points_intersect(sample_arc(value.center, value.radius, value.start_angle,
                                               value.end_angle, 48),
                                    false, rect, padding);
        } else if constexpr (std::is_same_v<T, Polyline>) {
            return points_intersect(value.points, value.closed, rect, padding);
        } else if constexpr (std::is_same_v<T, Spline>) {
            return points_intersect(sample_spline(value.points), false, rect, padding);
        } else if constexpr (std::is_same_v<T, Pin> || std::is_same_v<T, Junction> ||
                             std::is_same_v<T, NetLabel> || std::is_same_v<T, Port> ||
                             std::is_same_v<T, SheetEntry> || std::is_same_v<T, NoConnect>) {
            return expanded(rect, padding).contains(value.position);
        }
        return false;
    }, object.entity);
}

} // namespace eda::core
