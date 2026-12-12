#include "core/io/schematic_json.h"

#include <nlohmann/json.hpp>

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <sstream>
#include <utility>
#include <vector>

namespace eda::core {
namespace {

using Json = nlohmann::json;

constexpr std::string_view kFormat = "simpleeda-schematic";
// v3 新增层次图元（sheet_symbol / sheet_entry），读取时仍接受 v2 文件。
constexpr std::uint64_t kFormatVersion = 3;
constexpr std::uint64_t kMinReadableVersion = 2;

[[noreturn]] void fail(const std::string& message) {
    throw SchematicJsonError(message);
}

const Json& required(const Json& value, const char* key, const std::string& context) {
    if (!value.is_object()) {
        fail(context + " must be an object");
    }
    const auto iterator = value.find(key);
    if (iterator == value.end()) {
        fail(context + " is missing required field '" + key + "'");
    }
    return *iterator;
}

std::uint64_t read_u64(const Json& value, const std::string& context) {
    if (value.is_number_unsigned()) {
        return value.get<std::uint64_t>();
    }
    if (value.is_number_integer()) {
        const auto signed_value = value.get<std::int64_t>();
        if (signed_value >= 0) {
            return static_cast<std::uint64_t>(signed_value);
        }
    }
    fail(context + " must be a non-negative integer");
}

std::int64_t read_i64(const Json& value, const std::string& context) {
    if (value.is_number_unsigned()) {
        const auto unsigned_value = value.get<std::uint64_t>();
        if (unsigned_value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            fail(context + " exceeds int64 range");
        }
        return static_cast<std::int64_t>(unsigned_value);
    }
    if (value.is_number_integer()) {
        return value.get<std::int64_t>();
    }
    fail(context + " must be an integer");
}

std::uint32_t read_u32(const Json& value, const std::string& context) {
    const std::uint64_t result = read_u64(value, context);
    if (result > std::numeric_limits<std::uint32_t>::max()) {
        fail(context + " exceeds uint32 range");
    }
    return static_cast<std::uint32_t>(result);
}

double read_double(const Json& value, const std::string& context) {
    if (!value.is_number()) {
        fail(context + " must be a number");
    }
    const double result = value.get<double>();
    if (!std::isfinite(result)) {
        fail(context + " must be finite");
    }
    return result;
}

Point2 read_point(const Json& value, const std::string& context) {
    return Point2(read_double(required(value, "x", context), context + ".x"),
                  read_double(required(value, "y", context), context + ".y"));
}

Json point_json(const Point2& point) {
    return Json{{"x", point.x()}, {"y", point.y()}};
}

Json points_json(const std::vector<Point2>& points) {
    Json array = Json::array();
    for (const Point2& point : points) {
        array.push_back(point_json(point));
    }
    return array;
}

std::vector<Point2> read_points(const Json& value, const std::string& context) {
    if (!value.is_array()) {
        fail(context + " must be an array");
    }
    std::vector<Point2> points;
    points.reserve(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
        points.push_back(read_point(value[index],
                                    context + "[" + std::to_string(index) + "]"));
    }
    return points;
}

Style read_style(const Json& value, const std::string& context) {
    Style style;
    style.stroke_color = read_u32(required(value, "stroke_color", context),
                                  context + ".stroke_color");
    style.fill_color = read_u32(required(value, "fill_color", context), context + ".fill_color");
    style.line_width = read_double(required(value, "line_width", context), context + ".line_width");
    if (!is_valid(style)) {
        fail(context + ".line_width must be finite and non-negative");
    }
    return style;
}

Json style_json(const Style& style) {
    return Json{
        {"stroke_color", style.stroke_color},
        {"fill_color", style.fill_color},
        {"line_width", style.line_width},
    };
}

std::string read_string(const Json& value, const std::string& context) {
    if (!value.is_string()) {
        fail(context + " must be a string");
    }
    return value.get<std::string>();
}

bool read_bool(const Json& value, const std::string& context) {
    if (!value.is_boolean()) {
        fail(context + " must be a boolean");
    }
    return value.get<bool>();
}

std::string_view electrical_type_name(PinElectricalType type) noexcept {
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

PinElectricalType read_electrical_type(const Json& value, const std::string& context) {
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
    fail(context + " has unknown electrical type '" + text + "'");
}

std::string_view orientation_name(PinOrientation orientation) noexcept {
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

PinOrientation read_orientation(const Json& value, const std::string& context) {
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
    fail(context + " has unknown pin orientation '" + text + "'");
}

// 端口/图纸入口的电气方向；缺省字段按无源处理，保持旧文件可加载。
PortDirection read_port_direction(const Json& value, const std::string& context) {
    if (!value.contains("direction")) {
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
    fail(context + " has unknown port direction '" + direction + "'");
}

std::string_view port_direction_name(PortDirection direction) noexcept {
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

Json shape_json(const Shape& shape) {    Json value = Json::object();
    value["type"] = std::string(type_name(type_of(shape)));
    std::visit([&value](const auto& shape_value) {
        using T = std::decay_t<decltype(shape_value)>;
        if constexpr (std::is_same_v<T, Line>) {
            value["start"] = point_json(shape_value.start);
            value["end"] = point_json(shape_value.end);
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            value["position"] = point_json(shape_value.position);
            value["size"] = point_json(shape_value.size);
        } else {
            value["position"] = point_json(shape_value.position);
        }
    }, shape);
    return value;
}

Shape shape_from_json(const Json& value, const std::string& context) {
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
    fail(context + " has unsupported body shape type '" + type + "'");
}

Entity read_entity(const Json& value, const std::string& type, const std::string& context) {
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
        arc.start_angle = read_double(required(value, "start_angle", context),
                                      context + ".start_angle");
        arc.end_angle = read_double(required(value, "end_angle", context),
                                    context + ".end_angle");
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
    if (type == "wire") {
        return Wire{
            read_point(required(value, "start", context), context + ".start"),
            read_point(required(value, "end", context), context + ".end"),
        };
    }
    if (type == "junction") {
        return Junction{read_point(required(value, "position", context), context + ".position")};
    }
    if (type == "netlabel") {
        NetLabel label;
        label.position = read_point(required(value, "position", context), context + ".position");
        label.text = read_string(required(value, "text", context), context + ".text");
        label.rotation = read_double(required(value, "rotation", context), context + ".rotation");
        return label;
    }
    if (type == "port") {
        Port port;
        port.position = read_point(required(value, "position", context), context + ".position");
        port.name = read_string(required(value, "name", context), context + ".name");
        port.rotation = read_double(required(value, "rotation", context), context + ".rotation");
        // v2 早期文件没有 direction；缺省为 passive，保持旧文件可加载。
        port.direction = read_port_direction(value, context);
        return port;
    }
    if (type == "sheet_symbol") {
        SheetSymbol symbol;
        symbol.position = read_point(required(value, "position", context), context + ".position");
        symbol.size = read_point(required(value, "size", context), context + ".size");
        symbol.name = read_string(required(value, "name", context), context + ".name");
        if (value.contains("sheet_path")) {
            symbol.sheet_path = read_string(value.at("sheet_path"), context + ".sheet_path");
        }
        symbol.sheet_id = read_u64(required(value, "sheet_id", context), context + ".sheet_id");
        return symbol;
    }
    if (type == "sheet_entry") {
        SheetEntry entry;
        entry.parent_id =
            ObjectId{read_u64(required(value, "parent_id", context), context + ".parent_id")};
        entry.position = read_point(required(value, "position", context), context + ".position");
        entry.name = read_string(required(value, "name", context), context + ".name");
        entry.direction = read_port_direction(value, context);
        entry.orientation = read_orientation(required(value, "orientation", context),
                                            context + ".orientation");
        return entry;
    }
    if (type == "bus") {
        Bus bus;
        bus.start = read_point(required(value, "start", context), context + ".start");
        bus.end = read_point(required(value, "end", context), context + ".end");
        bus.name = read_string(required(value, "name", context), context + ".name");
        return bus;
    }
    if (type == "bus_entry") {
        return BusEntry{
            read_point(required(value, "start", context), context + ".start"),
            read_point(required(value, "end", context), context + ".end"),
        };
    }
    if (type == "no_connect") {
        return NoConnect{
            read_point(required(value, "position", context), context + ".position")};
    }
    if (type == "text") {
        Text text;
        text.position = read_point(required(value, "position", context), context + ".position");
        text.text = read_string(required(value, "text", context), context + ".text");
        text.rotation = read_double(required(value, "rotation", context), context + ".rotation");
        text.height = read_double(required(value, "height", context), context + ".height");
        // 排版字段均为可选，确保旧版文字对象按原来的左对齐常规字体加载。
        if (value.contains("alignment")) {
            const std::string alignment =
                read_string(value.at("alignment"), context + ".alignment");
            if (alignment == "left") {
                text.alignment = TextAlignment::Left;
            } else if (alignment == "center") {
                text.alignment = TextAlignment::Center;
            } else if (alignment == "right") {
                text.alignment = TextAlignment::Right;
            } else {
                fail(context + " has unknown text alignment '" + alignment + "'");
            }
        }
        if (value.contains("bold")) {
            text.bold = read_bool(value.at("bold"), context + ".bold");
        }
        if (value.contains("italic")) {
            text.italic = read_bool(value.at("italic"), context + ".italic");
        }
        return text;
    }
    if (type == "component") {
        Component component;
        component.position =
            read_point(required(value, "position", context), context + ".position");
        component.rotation =
            read_double(required(value, "rotation", context), context + ".rotation");
        component.mirrored = read_bool(required(value, "mirrored", context), context + ".mirrored");
        component.reference =
            read_string(required(value, "reference", context), context + ".reference");
        component.value = read_string(required(value, "value", context), context + ".value");
        component.footprint =
            read_string(required(value, "footprint", context), context + ".footprint");
        component.manufacturer_part_number =
            read_string(required(value, "manufacturer_part_number", context),
                        context + ".manufacturer_part_number");
        if (value.contains("symbol")) {
            component.symbol = read_string(value.at("symbol"), context + ".symbol");
        }

        const Json& body = required(value, "body", context);
        if (!body.is_array()) {
            fail(context + ".body must be an array");
        }
        for (std::size_t index = 0; index < body.size(); ++index) {
            component.body.push_back(shape_from_json(
                body[index], context + ".body[" + std::to_string(index) + "]"));
        }
        return component;
    }
    if (type == "pin") {
        Pin pin;
        pin.parent_id =
            ObjectId{read_u64(required(value, "parent_id", context), context + ".parent_id")};
        pin.position = read_point(required(value, "position", context), context + ".position");
        pin.number = read_string(required(value, "number", context), context + ".number");
        pin.name = read_string(required(value, "name", context), context + ".name");
        pin.electrical_type =
            read_electrical_type(required(value, "electrical_type", context),
                                 context + ".electrical_type");
        pin.orientation = read_orientation(required(value, "orientation", context),
                                           context + ".orientation");
        pin.length = read_double(required(value, "length", context), context + ".length");
        return pin;
    }
    fail(context + " has unknown object type '" + type + "'");
}

Object read_object(const Json& value, std::size_t index) {
    const std::string context = "objects[" + std::to_string(index) + "]";
    Object object;
    object.id = ObjectId{read_u64(required(value, "id", context), context + ".id")};
    if (!object.id) {
        fail(context + ".id must be greater than zero");
    }

    const std::string type = read_string(required(value, "type", context), context + ".type");
    object.entity = read_entity(value, type, context);

    object.style = read_style(required(value, "style", context), context + ".style");
    object.visible = read_bool(required(value, "visible", context), context + ".visible");
    object.locked = read_bool(required(value, "locked", context), context + ".locked");
    if (value.contains("z_order")) {
        object.z_order = read_i64(value.at("z_order"), context + ".z_order");
    }
    if (!is_valid(object)) {
        fail(context + " is not a valid object");
    }
    return object;
}

Json object_json(const Object& object) {
    Json value = Json::object();
    value["id"] = object.id.value;
    value["type"] = std::string(type_name(type_of(object)));
    value["style"] = style_json(object.style);
    value["visible"] = object.visible;
    value["locked"] = object.locked;
    value["z_order"] = object.z_order;

    std::visit([&value](const auto& entity) {
        using T = std::decay_t<decltype(entity)>;
        if constexpr (std::is_same_v<T, Line>) {
            value["start"] = point_json(entity.start);
            value["end"] = point_json(entity.end);
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            value["position"] = point_json(entity.position);
            value["size"] = point_json(entity.size);
        } else if constexpr (std::is_same_v<T, Point>) {
            value["position"] = point_json(entity.position);
        } else if constexpr (std::is_same_v<T, Circle>) {
            value["center"] = point_json(entity.center);
            value["radius"] = entity.radius;
        } else if constexpr (std::is_same_v<T, Arc>) {
            value["center"] = point_json(entity.center);
            value["radius"] = entity.radius;
            value["start_angle"] = entity.start_angle;
            value["end_angle"] = entity.end_angle;
        } else if constexpr (std::is_same_v<T, Polyline>) {
            value["points"] = points_json(entity.points);
            value["closed"] = entity.closed;
        } else if constexpr (std::is_same_v<T, Spline>) {
            value["points"] = points_json(entity.points);
        } else if constexpr (std::is_same_v<T, Wire>) {
            value["start"] = point_json(entity.start);
            value["end"] = point_json(entity.end);
        } else if constexpr (std::is_same_v<T, Junction>) {
            value["position"] = point_json(entity.position);
        } else if constexpr (std::is_same_v<T, NetLabel>) {
            value["position"] = point_json(entity.position);
            value["text"] = entity.text;
            value["rotation"] = entity.rotation;
        } else if constexpr (std::is_same_v<T, Port>) {
            value["position"] = point_json(entity.position);
            value["name"] = entity.name;
            value["rotation"] = entity.rotation;
            switch (entity.direction) {
            case PortDirection::Input:
                value["direction"] = "input";
                break;
            case PortDirection::Output:
                value["direction"] = "output";
                break;
            case PortDirection::Bidirectional:
                value["direction"] = "bidirectional";
                break;
            case PortDirection::Passive:
                value["direction"] = "passive";
                break;
            }
        } else if constexpr (std::is_same_v<T, SheetSymbol>) {
            value["position"] = point_json(entity.position);
            value["size"] = point_json(entity.size);
            value["name"] = entity.name;
            value["sheet_path"] = entity.sheet_path;
            value["sheet_id"] = entity.sheet_id;
        } else if constexpr (std::is_same_v<T, SheetEntry>) {
            value["parent_id"] = entity.parent_id.value;
            value["position"] = point_json(entity.position);
            value["name"] = entity.name;
            value["direction"] = std::string(port_direction_name(entity.direction));
            value["orientation"] = std::string(orientation_name(entity.orientation));
        } else if constexpr (std::is_same_v<T, Bus>) {
            value["start"] = point_json(entity.start);
            value["end"] = point_json(entity.end);
            value["name"] = entity.name;
        } else if constexpr (std::is_same_v<T, BusEntry>) {
            value["start"] = point_json(entity.start);
            value["end"] = point_json(entity.end);
        } else if constexpr (std::is_same_v<T, NoConnect>) {
            value["position"] = point_json(entity.position);
        } else if constexpr (std::is_same_v<T, Text>) {
            value["position"] = point_json(entity.position);
            value["text"] = entity.text;
            value["rotation"] = entity.rotation;
            value["height"] = entity.height;
            switch (entity.alignment) {
            case TextAlignment::Left:
                value["alignment"] = "left";
                break;
            case TextAlignment::Center:
                value["alignment"] = "center";
                break;
            case TextAlignment::Right:
                value["alignment"] = "right";
                break;
            }
            value["bold"] = entity.bold;
            value["italic"] = entity.italic;
        } else if constexpr (std::is_same_v<T, Component>) {
            value["position"] = point_json(entity.position);
            value["rotation"] = entity.rotation;
            value["mirrored"] = entity.mirrored;
            value["reference"] = entity.reference;
            value["value"] = entity.value;
            value["footprint"] = entity.footprint;
            value["manufacturer_part_number"] = entity.manufacturer_part_number;
            value["symbol"] = entity.symbol;
            Json body = Json::array();
            for (const Shape& shape : entity.body) {
                body.push_back(shape_json(shape));
            }
            value["body"] = std::move(body);
        } else if constexpr (std::is_same_v<T, Pin>) {
            value["parent_id"] = entity.parent_id.value;
            value["position"] = point_json(entity.position);
            value["number"] = entity.number;
            value["name"] = entity.name;
            value["electrical_type"] = std::string(electrical_type_name(entity.electrical_type));
            value["orientation"] = std::string(orientation_name(entity.orientation));
            value["length"] = entity.length;
        }
    }, object.entity);
    return value;
}

} // namespace

std::string to_json(const Document& document, int indent) {
    Json root = {
        {"format", std::string(kFormat)},
        {"format_version", kFormatVersion},
        {"page", Json{{"size", std::string(page_size_name(document.page().size))}}},
        {"next_id", document.next_id().value},
        {"objects", Json::array()},
    };
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        root["objects"].push_back(object_json(object));
    }
    return root.dump(indent);
}

Document from_json(std::string_view text) {
    try {
        const Json root = Json::parse(text.begin(), text.end());
        if (!root.is_object()) {
            fail("Schematic root must be an object");
        }

        const std::string format = required(root, "format", "root").get<std::string>();
        if (format != kFormat) {
            fail("Unsupported schematic format");
        }
        const std::uint64_t version = read_u64(required(root, "format_version", "root"),
                                               "format_version");
        if (version < kMinReadableVersion) {
            fail("unsupported format version " + std::to_string(version) +
                 ": please recreate the schematic in version " +
                 std::to_string(kFormatVersion));
        }
        if (version > kFormatVersion) {
            fail("Unsupported schematic format version");
        }
        const ObjectId next_id{read_u64(required(root, "next_id", "root"), "next_id")};
        if (!next_id) {
            fail("next_id must be greater than zero");
        }

        // 图纸幅面为可选字段：旧文件缺省按 A4 打开，保证兼容。
        PageSettings page;
        if (root.contains("page")) {
            const Json& page_json = root.at("page");
            const std::string size_name =
                read_string(required(page_json, "size", "page"), "page.size");
            if (!page_size_from_name(size_name, page.size)) {
                fail("page.size has unknown page size '" + size_name + "'");
            }
        }

        const Json& objects_json = required(root, "objects", "root");
        if (!objects_json.is_array()) {
            fail("objects must be an array");
        }

        std::vector<Object> objects;
        objects.reserve(objects_json.size());
        std::set<ObjectId> ids;
        for (std::size_t index = 0; index < objects_json.size(); ++index) {
            Object object = read_object(objects_json[index], index);
            if (!ids.insert(object.id).second) {
                fail("Duplicate object ID " + std::to_string(object.id.value));
            }
            objects.push_back(std::move(object));
        }
        Document document(objects, next_id);
        document.set_page(page);
        return document;
    } catch (const SchematicJsonError&) {
        throw;
    } catch (const std::exception& error) {
        throw SchematicJsonError(std::string("Invalid schematic JSON: ") + error.what());
    }
}

void load_from_json(Document& document, std::string_view text) {
    Document temporary = from_json(text);
    document = std::move(temporary);
}

void save_json(const Document& document, const std::filesystem::path& path, int indent) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        throw SchematicJsonError("Cannot open schematic for writing: " + path.string());
    }

    const std::string text = to_json(document, indent);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.flush();
    if (!stream) {
        throw SchematicJsonError("Cannot write schematic: " + path.string());
    }
}

Document load_json(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw SchematicJsonError("Cannot open schematic for reading: " + path.string());
    }

    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (stream.bad()) {
        throw SchematicJsonError("Cannot read schematic: " + path.string());
    }
    return from_json(text);
}

void load_json(Document& document, const std::filesystem::path& path) {
    Document temporary = load_json(path);
    document = std::move(temporary);
}

} // namespace eda::core
