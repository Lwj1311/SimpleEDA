#include "component_library.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QStringList>
#include <algorithm>
#include <array>
#include <type_traits>

namespace {

constexpr int kLibraryFormatVersion = 1;
constexpr const char* kLibraryFormat = "simpleeda-component-library";

QJsonArray point_json(const eda::core::Point2& point)
{
    return QJsonArray{point.x(), point.y()};
}

bool read_point(const QJsonValue& value, eda::core::Point2& out, QString* error)
{
    const QJsonArray array = value.toArray();
    if (array.size() != 2 || !array[0].isDouble() || !array[1].isDouble()) {
        if (error) {
            *error = QObject::tr("点坐标格式应为 [x, y]");
        }
        return false;
    }
    out = eda::core::Point2(array[0].toDouble(), array[1].toDouble());
    return true;
}

QJsonArray points_json(const std::vector<eda::core::Point2>& points)
{
    QJsonArray array;
    for (const auto& point : points) {
        array.append(point_json(point));
    }
    return array;
}

bool read_points(const QJsonValue& value, std::vector<eda::core::Point2>& out, QString* error)
{
    const QJsonArray array = value.toArray();
    out.clear();
    for (const auto& item : array) {
        eda::core::Point2 point;
        if (!read_point(item, point, error)) {
            return false;
        }
        out.push_back(point);
    }
    return true;
}

QJsonObject shape_json(const eda::core::Shape& shape)
{
    using namespace eda::core;
    QJsonObject object;
    std::visit([&object](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Line>) {
            object["type"] = QStringLiteral("line");
            object["start"] = point_json(value.start);
            object["end"] = point_json(value.end);
        } else if constexpr (std::is_same_v<T, Rectangle>) {
            object["type"] = QStringLiteral("rectangle");
            object["position"] = point_json(value.position);
            object["size"] = point_json(value.size);
        } else if constexpr (std::is_same_v<T, Point>) {
            object["type"] = QStringLiteral("point");
            object["position"] = point_json(value.position);
        } else if constexpr (std::is_same_v<T, Circle>) {
            object["type"] = QStringLiteral("circle");
            object["center"] = point_json(value.center);
            object["radius"] = value.radius;
        } else if constexpr (std::is_same_v<T, Arc>) {
            object["type"] = QStringLiteral("arc");
            object["center"] = point_json(value.center);
            object["radius"] = value.radius;
            object["start_angle"] = value.start_angle;
            object["end_angle"] = value.end_angle;
        } else if constexpr (std::is_same_v<T, Polyline>) {
            object["type"] = QStringLiteral("polyline");
            object["points"] = points_json(value.points);
            object["closed"] = value.closed;
        } else if constexpr (std::is_same_v<T, Spline>) {
            object["type"] = QStringLiteral("spline");
            object["points"] = points_json(value.points);
        }
    }, shape);
    return object;
}

bool shape_from_json(const QJsonObject& object, eda::core::Shape& out, QString* error)
{
    using namespace eda::core;
    const QString type = object.value("type").toString();
    if (type == QStringLiteral("line")) {
        Line line;
        if (!read_point(object.value("start"), line.start, error) ||
            !read_point(object.value("end"), line.end, error)) {
            return false;
        }
        out = line;
    } else if (type == QStringLiteral("rectangle")) {
        Rectangle rectangle;
        if (!read_point(object.value("position"), rectangle.position, error) ||
            !read_point(object.value("size"), rectangle.size, error)) {
            return false;
        }
        out = rectangle;
    } else if (type == QStringLiteral("point")) {
        Point point;
        if (!read_point(object.value("position"), point.position, error)) {
            return false;
        }
        out = point;
    } else {
        if (error) {
            *error = QObject::tr("未知图元类型 %1").arg(type);
        }
        return false;
    }
    return true;
}

QString electrical_type_name(eda::core::PinElectricalType type)
{
    using Type = eda::core::PinElectricalType;
    switch (type) {
    case Type::Input:
        return QStringLiteral("input");
    case Type::Output:
        return QStringLiteral("output");
    case Type::Bidirectional:
        return QStringLiteral("bidirectional");
    case Type::Power:
        return QStringLiteral("power");
    case Type::Passive:
        return QStringLiteral("passive");
    case Type::Unspecified:
        break;
    }
    return QStringLiteral("unspecified");
}

eda::core::PinElectricalType electrical_type_from_name(const QString& name)
{
    using Type = eda::core::PinElectricalType;
    if (name == QStringLiteral("input")) {
        return Type::Input;
    }
    if (name == QStringLiteral("output")) {
        return Type::Output;
    }
    if (name == QStringLiteral("bidirectional")) {
        return Type::Bidirectional;
    }
    if (name == QStringLiteral("power")) {
        return Type::Power;
    }
    if (name == QStringLiteral("passive")) {
        return Type::Passive;
    }
    return Type::Unspecified;
}

QString orientation_name(eda::core::PinOrientation orientation)
{
    using Orientation = eda::core::PinOrientation;
    switch (orientation) {
    case Orientation::Left:
        return QStringLiteral("left");
    case Orientation::Up:
        return QStringLiteral("up");
    case Orientation::Down:
        return QStringLiteral("down");
    case Orientation::Right:
        break;
    }
    return QStringLiteral("right");
}

eda::core::PinOrientation orientation_from_name(const QString& name)
{
    using Orientation = eda::core::PinOrientation;
    if (name == QStringLiteral("left")) {
        return Orientation::Left;
    }
    if (name == QStringLiteral("up")) {
        return Orientation::Up;
    }
    if (name == QStringLiteral("down")) {
        return Orientation::Down;
    }
    return Orientation::Right;
}

QJsonObject template_json(const COMPONENT_TEMPLATE& item)
{
    QJsonObject object;
    object["symbol_id"] = item.symbol_id;
    object["name"] = item.name;
    object["category"] = item.category;
    object["icon"] = item.icon;
    object["reference_prefix"] = item.reference_prefix;
    object["value"] = QString::fromStdString(item.prototype.value);
    object["footprint"] = QString::fromStdString(item.prototype.footprint);
    object["manufacturer_part_number"] =
        QString::fromStdString(item.prototype.manufacturer_part_number);

    QJsonArray body;
    for (const auto& shape : item.prototype.body) {
        body.append(shape_json(shape));
    }
    object["body"] = body;

    QJsonArray pins;
    for (const auto& pin : item.pins) {
        QJsonObject pin_object;
        pin_object["position"] = point_json(pin.position);
        pin_object["number"] = QString::fromStdString(pin.number);
        pin_object["name"] = QString::fromStdString(pin.name);
        pin_object["electrical_type"] = electrical_type_name(pin.electrical_type);
        pin_object["orientation"] = orientation_name(pin.orientation);
        pin_object["length"] = pin.length;
        pins.append(pin_object);
    }
    object["pins"] = pins;
    return object;
}

bool template_from_json(const QJsonObject& object, COMPONENT_TEMPLATE& item, QString* error)
{
    item = COMPONENT_TEMPLATE{};
    item.symbol_id = object.value("symbol_id").toString();
    item.name = object.value("name").toString().trimmed();
    if (item.name.isEmpty()) {
        if (error) {
            *error = QObject::tr("符号缺少 name");
        }
        return false;
    }
    item.category = object.value("category").toString(QObject::tr("导入"));
    item.icon = object.value("icon").toString();
    item.reference_prefix = object.value("reference_prefix").toString(QStringLiteral("U"));
    item.prototype.value = object.value("value").toString().toStdString();
    item.prototype.footprint = object.value("footprint").toString().toStdString();
    item.prototype.manufacturer_part_number =
        object.value("manufacturer_part_number").toString().toStdString();

    for (const auto& value : object.value("body").toArray()) {
        eda::core::Shape shape;
        if (!shape_from_json(value.toObject(), shape, error)) {
            return false;
        }
        item.prototype.body.push_back(std::move(shape));
    }

    for (const auto& value : object.value("pins").toArray()) {
        const QJsonObject pin_object = value.toObject();
        eda::core::Pin pin;
        if (!read_point(pin_object.value("position"), pin.position, error)) {
            return false;
        }
        pin.number = pin_object.value("number").toString().toStdString();
        pin.name = pin_object.value("name").toString().toStdString();
        pin.electrical_type =
            electrical_type_from_name(pin_object.value("electrical_type").toString());
        pin.orientation = orientation_from_name(pin_object.value("orientation").toString());
        pin.length = pin_object.value("length").toDouble(2.54);
        item.pins.push_back(std::move(pin));
    }

    if (item.symbol_id.isEmpty()) {
        item.symbol_id = QStringLiteral("imported.") + item.name;
    }
    return true;
}

} // namespace

std::vector<COMPONENT_TEMPLATE>& component_templates()
{
    static std::vector<COMPONENT_TEMPLATE> templates = builtin_component_templates();
    return templates;
}

bool import_component_library(const QString& path, QString* error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QObject::tr("无法打开 %1").arg(path);
        }
        return false;
    }
    QJsonParseError parse_error{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parse_error);
    if (parse_error.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) {
            *error = QObject::tr("JSON 解析失败：%1").arg(parse_error.errorString());
        }
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value("format").toString() != QLatin1String(kLibraryFormat)) {
        if (error) {
            *error = QObject::tr("不是 SimpleEDA 元器件库文件");
        }
        return false;
    }
    const int version = root.value("format_version").toInt(0);
    if (version != kLibraryFormatVersion) {
        if (error) {
            *error = QObject::tr("不支持的元器件库版本 %1（当前支持 %2）")
                         .arg(version)
                         .arg(kLibraryFormatVersion);
        }
        return false;
    }

    std::vector<COMPONENT_TEMPLATE> imported;
    for (const auto& value : root.value("symbols").toArray()) {
        COMPONENT_TEMPLATE item;
        if (!template_from_json(value.toObject(), item, error)) {
            return false;
        }
        imported.push_back(std::move(item));
    }
    if (imported.empty()) {
        if (error) {
            *error = QObject::tr("库文件不包含任何符号");
        }
        return false;
    }

    auto& library = component_templates();
    for (auto& item : imported) {
        const auto existing = std::find_if(library.begin(), library.end(),
                                           [&item](const COMPONENT_TEMPLATE& candidate) {
                                               return candidate.symbol_id == item.symbol_id;
                                           });
        if (existing != library.end()) {
            *existing = std::move(item);
        } else {
            library.push_back(std::move(item));
        }
    }
    return true;
}

bool export_component_library(const QString& path, QString* error)
{
    QJsonObject root;
    root["format"] = QLatin1String(kLibraryFormat);
    root["format_version"] = kLibraryFormatVersion;
    QJsonArray symbols;
    for (const auto& item : component_templates()) {
        symbols.append(template_json(item));
    }
    root["symbols"] = symbols;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) {
            *error = QObject::tr("无法写入 %1").arg(path);
        }
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}
