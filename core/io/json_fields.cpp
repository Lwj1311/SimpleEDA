#include "core/io/json_fields.h"

#include <cmath>
#include <limits>
#include <set>
#include <utility>

namespace eda::core {
namespace {

const Json& checked_object(const Json& value, const std::string& context)
{
    if (!value.is_object()) {
        fail_json(context + " must be an object");
    }
    return value;
}

} // namespace

void fail_json(const std::string& message)
{
    throw JsonFieldError(message);
}

const Json& required(const Json& value, const char* key, const std::string& context)
{
    const Json& object = checked_object(value, context);
    const auto iterator = object.find(key);
    if (iterator == object.end()) {
        fail_json(context + " is missing required field '" + key + "'");
    }
    return *iterator;
}

std::uint64_t read_u64(const Json& value, const std::string& context)
{
    if (value.is_number_unsigned()) {
        return value.get<std::uint64_t>();
    }
    if (value.is_number_integer()) {
        const auto signed_value = value.get<std::int64_t>();
        if (signed_value >= 0) {
            return static_cast<std::uint64_t>(signed_value);
        }
    }
    fail_json(context + " must be a non-negative integer");
}

std::int64_t read_i64(const Json& value, const std::string& context)
{
    if (value.is_number_unsigned()) {
        const auto unsigned_value = value.get<std::uint64_t>();
        if (unsigned_value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            fail_json(context + " exceeds int64 range");
        }
        return static_cast<std::int64_t>(unsigned_value);
    }
    if (value.is_number_integer()) {
        return value.get<std::int64_t>();
    }
    fail_json(context + " must be an integer");
}

std::uint32_t read_u32(const Json& value, const std::string& context)
{
    const std::uint64_t result = read_u64(value, context);
    if (result > std::numeric_limits<std::uint32_t>::max()) {
        fail_json(context + " exceeds uint32 range");
    }
    return static_cast<std::uint32_t>(result);
}

double read_double(const Json& value, const std::string& context)
{
    if (!value.is_number()) {
        fail_json(context + " must be a number");
    }
    const double result = value.get<double>();
    if (!std::isfinite(result)) {
        fail_json(context + " must be finite");
    }
    return result;
}

std::string read_string(const Json& value, const std::string& context)
{
    if (!value.is_string()) {
        fail_json(context + " must be a string");
    }
    return value.get<std::string>();
}

bool read_bool(const Json& value, const std::string& context)
{
    if (!value.is_boolean()) {
        fail_json(context + " must be a boolean");
    }
    return value.get<bool>();
}

Point2 read_point(const Json& value, const std::string& context)
{
    return Point2(read_double(required(value, "x", context), context + ".x"),
                  read_double(required(value, "y", context), context + ".y"));
}

Json point_json(const Point2& point)
{
    return Json{{"x", point.x()}, {"y", point.y()}};
}

std::vector<Point2> read_points(const Json& value, const std::string& context)
{
    if (!value.is_array()) {
        fail_json(context + " must be an array");
    }
    std::vector<Point2> points;
    points.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        points.push_back(read_point(value[index], context + "[" + std::to_string(index) + "]"));
    }
    return points;
}

Json points_json(const std::vector<Point2>& points)
{
    Json array = Json::array();
    for (const Point2& point : points) {
        array.push_back(point_json(point));
    }
    return array;
}

std::string_view electrical_type_name(PinElectricalType type) noexcept
{
    switch (type) {
    case PinElectricalType::Unspecified:
        return "unspecified";
    case PinElectricalType::Input:
        return "input";
    case PinElectricalType::Output:
        return "output";
    case PinElectricalType::Bidirectional:
        return "bidirectional";
    case PinElectricalType::Power:
        return "power";
    case PinElectricalType::Passive:
        return "passive";
    }
    return "unspecified";
}

PinElectricalType read_electrical_type(const Json& value, const std::string& context)
{
    const std::string text = read_string(value, context);
    if (text == "unspecified") {
        return PinElectricalType::Unspecified;
    }
    if (text == "input") {
        return PinElectricalType::Input;
    }
    if (text == "output") {
        return PinElectricalType::Output;
    }
    if (text == "bidirectional") {
        return PinElectricalType::Bidirectional;
    }
    if (text == "power") {
        return PinElectricalType::Power;
    }
    if (text == "passive") {
        return PinElectricalType::Passive;
    }
    fail_json(context + " has unknown electrical type '" + text + "'");
}

std::string_view orientation_name(PinOrientation orientation) noexcept
{
    switch (orientation) {
    case PinOrientation::Right:
        return "right";
    case PinOrientation::Left:
        return "left";
    case PinOrientation::Up:
        return "up";
    case PinOrientation::Down:
        return "down";
    }
    return "right";
}

PinOrientation read_orientation(const Json& value, const std::string& context)
{
    const std::string text = read_string(value, context);
    if (text == "right") {
        return PinOrientation::Right;
    }
    if (text == "left") {
        return PinOrientation::Left;
    }
    if (text == "up") {
        return PinOrientation::Up;
    }
    if (text == "down") {
        return PinOrientation::Down;
    }
    fail_json(context + " has unknown pin orientation '" + text + "'");
}

std::string_view port_direction_name(PortDirection direction) noexcept
{
    switch (direction) {
    case PortDirection::Input:
        return "input";
    case PortDirection::Output:
        return "output";
    case PortDirection::Bidirectional:
        return "bidirectional";
    case PortDirection::Passive:
        return "passive";
    }
    return "passive";
}

PortDirection read_port_direction(const Json& value, const std::string& context)
{
    if (!value.is_object() || !value.contains("direction")) {
        return PortDirection::Passive;
    }
    const std::string direction = read_string(value.at("direction"), context + ".direction");
    if (direction == "input") {
        return PortDirection::Input;
    }
    if (direction == "output") {
        return PortDirection::Output;
    }
    if (direction == "bidirectional") {
        return PortDirection::Bidirectional;
    }
    if (direction == "passive") {
        return PortDirection::Passive;
    }
    fail_json(context + " has unknown port direction '" + direction + "'");
}

Json shape_json(const Shape& shape)
{
    Json value = Json::object();
    value["type"] = std::string(type_name(type_of(shape)));
    std::visit(
        [&value](const auto& shape_value) {
            using T = std::decay_t<decltype(shape_value)>;
            if constexpr (std::is_same_v<T, Line>) {
                value["start"] = point_json(shape_value.start);
                value["end"] = point_json(shape_value.end);
            } else if constexpr (std::is_same_v<T, Rectangle>) {
                value["position"] = point_json(shape_value.position);
                value["size"] = point_json(shape_value.size);
            } else if constexpr (std::is_same_v<T, Point>) {
                value["position"] = point_json(shape_value.position);
            } else if constexpr (std::is_same_v<T, Circle>) {
                value["center"] = point_json(shape_value.center);
                value["radius"] = shape_value.radius;
            } else if constexpr (std::is_same_v<T, Arc>) {
                value["center"] = point_json(shape_value.center);
                value["radius"] = shape_value.radius;
                value["start_angle"] = shape_value.start_angle;
                value["end_angle"] = shape_value.end_angle;
            } else if constexpr (std::is_same_v<T, Polyline>) {
                value["points"] = points_json(shape_value.points);
                value["closed"] = shape_value.closed;
            } else if constexpr (std::is_same_v<T, Spline>) {
                value["points"] = points_json(shape_value.points);
            }
        },
        shape);
    return value;
}

Shape shape_from_json(const Json& value, const std::string& context)
{
    const std::string type = read_string(required(value, "type", context), context + ".type");
    if (type == "line") {
        return Line{
            read_point(required(value, "start", context), context + ".start"),
            read_point(required(value, "end", context), context + ".end"),
        };
    }
    if (type == "rectangle") {
        return Rectangle{
            read_point(required(value, "position", context), context + ".position"),
            read_point(required(value, "size", context), context + ".size"),
        };
    }
    if (type == "point") {
        return Point{read_point(required(value, "position", context), context + ".position")};
    }
    if (type == "circle") {
        Circle circle;
        circle.center = read_point(required(value, "center", context), context + ".center");
        circle.radius = read_double(required(value, "radius", context), context + ".radius");
        return circle;
    }
    if (type == "arc") {
        Arc arc;
        arc.center = read_point(required(value, "center", context), context + ".center");
        arc.radius = read_double(required(value, "radius", context), context + ".radius");
        arc.start_angle =
            read_double(required(value, "start_angle", context), context + ".start_angle");
        arc.end_angle =
            read_double(required(value, "end_angle", context), context + ".end_angle");
        return arc;
    }
    if (type == "polyline") {
        Polyline polyline;
        polyline.points =
            read_points(required(value, "points", context), context + ".points");
        polyline.closed = read_bool(required(value, "closed", context), context + ".closed");
        return polyline;
    }
    if (type == "spline") {
        Spline spline;
        spline.points =
            read_points(required(value, "points", context), context + ".points");
        return spline;
    }
    fail_json(context + " has unsupported body shape type '" + type + "'");
}

Style read_style(const Json& value, const std::string& context)
{
    Style style;
    style.stroke_color = read_u32(required(value, "stroke_color", context),
                                  context + ".stroke_color");
    style.fill_color = read_u32(required(value, "fill_color", context), context + ".fill_color");
    style.line_width =
        read_double(required(value, "line_width", context), context + ".line_width");
    if (!is_valid(style)) {
        fail_json(context + ".line_width must be finite and non-negative");
    }
    return style;
}

Json style_json(const Style& style)
{
    return Json{
        {"stroke_color", style.stroke_color},
        {"fill_color", style.fill_color},
        {"line_width", style.line_width},
    };
}

Json styled_shape_json(const StyledShape& shape)
{
    Json value = shape_json(shape.shape);
    value["style"] = style_json(shape.style);
    return value;
}

StyledShape styled_shape_from_json(const Json& value, const std::string& context,
                                   const Style& fallback)
{
    StyledShape result;
    result.shape = shape_from_json(value, context);
    if (const auto iterator = value.find("style"); iterator != value.end()) {
        result.style = read_style(*iterator, context + ".style");
    } else {
        result.style = fallback;
    }
    return result;
}

void write_pin_fields(Json& value, const Pin& pin)
{
    value["position"] = point_json(pin.position);
    value["number"] = pin.number;
    value["name"] = pin.name;
    value["electrical_type"] = std::string(electrical_type_name(pin.electrical_type));
    value["orientation"] = std::string(orientation_name(pin.orientation));
    value["length"] = pin.length;
}

Pin read_pin_fields(const Json& value, const std::string& context)
{
    Pin pin;
    pin.position = read_point(required(value, "position", context), context + ".position");
    pin.number = read_string(required(value, "number", context), context + ".number");
    pin.name = read_string(required(value, "name", context), context + ".name");
    pin.electrical_type = read_electrical_type(required(value, "electrical_type", context),
                                               context + ".electrical_type");
    pin.orientation =
        read_orientation(required(value, "orientation", context), context + ".orientation");
    pin.length = read_double(required(value, "length", context), context + ".length");
    if (!pin.position.allFinite() || !std::isfinite(pin.length) || pin.length < 0.0) {
        fail_json(context + " is not a valid pin");
    }
    return pin;
}

} // namespace eda::core
