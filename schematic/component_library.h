#ifndef COMPONENT_LIBRARY_H
#define COMPONENT_LIBRARY_H

#include "core/object.h"
#include "core/symbol_library.h"

#include <QByteArray>
#include <QMimeData>
#include <QString>
#include <cstdint>
#include <vector>

// 元器件库拖拽使用的 MIME 类型；载荷为内置模板下标。
inline QByteArray component_mime_type()
{
    return QByteArrayLiteral("application/x-simpleeda-component");
}

inline QMimeData* make_component_mime_data(int index, std::uint32_t section = 0)
{
    auto* data = new QMimeData;
    data->setData(component_mime_type(),
                  QByteArray::number(index) + ':' + QByteArray::number(section));
    data->setText(QStringLiteral("component:%1:%2")
                      .arg(index)
                      .arg(static_cast<int>(section)));
    return data;
}

inline int component_index_from_mime(const QMimeData* data)
{
    if (data == nullptr || !data->hasFormat(component_mime_type())) {
        return -1;
    }
    const QByteArray payload = data->data(component_mime_type());
    const int separator = payload.indexOf(':');
    const QByteArray head = separator < 0 ? payload : payload.left(separator);
    bool ok = false;
    const int index = head.toInt(&ok);
    return ok ? index : -1;
}

// 拖拽载荷里的目标单元号；缺省或解析失败按 0 处理。
inline std::uint32_t component_section_from_mime(const QMimeData* data)
{
    if (data == nullptr || !data->hasFormat(component_mime_type())) {
        return 0;
    }
    const QByteArray payload = data->data(component_mime_type());
    const int separator = payload.indexOf(':');
    if (separator < 0) {
        return 0;
    }
    bool ok = false;
    const int section = payload.mid(separator + 1).toInt(&ok);
    return ok && section >= 0 ? static_cast<std::uint32_t>(section) : 0;
}

// 内置示例元器件模板：提供 R / C / U 三个基础件，可再导入外部库。
// prototype.body 与 pins[].position 均为本地坐标（相对器件原点），随放置位姿变换。
struct COMPONENT_TEMPLATE {
    QString symbol_id;   // 库内唯一符号 ID，如 builtin.resistor
    QString name;
    QString category;
    QString icon;
    QString reference_prefix;
    eda::core::Component prototype;
    std::vector<eda::core::Pin> pins;
    // 多单元与类别元数据：放置时写入实例。
    std::uint32_t section = 0;  // 该模板代表的单元号（拍平导出时按 section 拆分）
    std::uint32_t section_count = 1;
    eda::core::SectionSuffixStyle section_suffix = eda::core::SectionSuffixStyle::Letter;
    // 电源符号：不进位号/BOM，网络名取 value。
    bool power = false;
};

namespace component_library_detail {

inline eda::core::Pin make_pin(const char* number,
                               double x,
                               double y,
                               eda::core::PinElectricalType type,
                               eda::core::PinOrientation orientation,
                               double length)
{
    eda::core::Pin pin;
    pin.number = number;
    pin.position = eda::core::Point2(x, y);
    pin.electrical_type = type;
    pin.orientation = orientation;
    pin.length = length;
    return pin;
}

} // namespace component_library_detail

inline const std::vector<COMPONENT_TEMPLATE>& builtin_component_templates()
{
    using namespace eda::core;
    using namespace component_library_detail;

    // 电阻：矩形本体，左右各一引脚。
    auto resistor = [] {
        COMPONENT_TEMPLATE item;
        item.symbol_id = QStringLiteral("builtin.resistor");
        item.name = QStringLiteral("电阻");
        item.category = QStringLiteral("基础");
        item.icon = QStringLiteral(":/icon/resistor.svg");
        item.reference_prefix = QStringLiteral("R");
        item.prototype.value = "10k";
        item.prototype.footprint = "0603";
        item.prototype.set_shapes(
            {Rectangle{Point2(-2.54, -1.27), Vector2(5.08, 2.54)}});
        item.pins = {
            make_pin("1", -5.08, 0.0, PinElectricalType::Passive, PinOrientation::Right, 2.54),
            make_pin("2", 5.08, 0.0, PinElectricalType::Passive, PinOrientation::Left, 2.54),
        };
        return item;
    }();

    // 电容：双极板，左右各一引脚，引脚线端点正好接到极板。
    auto capacitor = [] {
        COMPONENT_TEMPLATE item;
        item.symbol_id = QStringLiteral("builtin.capacitor");
        item.name = QStringLiteral("电容");
        item.category = QStringLiteral("基础");
        item.icon = QStringLiteral(":/icon/capacitor.svg");
        item.reference_prefix = QStringLiteral("C");
        item.prototype.value = "100nF";
        item.prototype.footprint = "0603";
        item.prototype.set_shapes({
            Line{Point2(-0.762, -2.54), Point2(-0.762, 2.54)},
            Line{Point2(0.762, -2.54), Point2(0.762, 2.54)},
        });
        item.pins = {
            make_pin("1", -5.08, 0.0, PinElectricalType::Passive, PinOrientation::Right, 4.318),
            make_pin("2", 5.08, 0.0, PinElectricalType::Passive, PinOrientation::Left, 4.318),
        };
        return item;
    }();

    // 芯片：矩形本体，左侧两输入、右侧一输出。
    auto chip = [] {
        COMPONENT_TEMPLATE item;
        item.symbol_id = QStringLiteral("builtin.chip");
        item.name = QStringLiteral("芯片");
        item.category = QStringLiteral("芯片");
        item.icon = QStringLiteral(":/icon/chip.svg");
        item.reference_prefix = QStringLiteral("U");
        item.prototype.value = "LM358";
        item.prototype.footprint = "SOIC-8";
        item.prototype.set_shapes(
            {Rectangle{Point2(-5.08, -3.81), Vector2(10.16, 7.62)}});
        item.pins = {
            make_pin("1", -7.62, 2.54, PinElectricalType::Input, PinOrientation::Right, 2.54),
            make_pin("2", -7.62, -2.54, PinElectricalType::Input, PinOrientation::Right, 2.54),
            make_pin("3", 7.62, 0.0, PinElectricalType::Output, PinOrientation::Left, 2.54),
        };
        return item;
    }();

    static const std::vector<COMPONENT_TEMPLATE> templates = {resistor, capacitor, chip};
    return templates;
}

// 当前库（内置 + 导入）的可变模板列表；索引用于放置工具与拖拽 MIME 载荷。
std::vector<COMPONENT_TEMPLATE>& component_templates();

// 拍平符号库的结果：普通符号每个 section 一个模板，电源符号一个模板；
// 端口/图框在扁平格式里没有对应物，跳过并计数，由 notes 汇总给界面。
struct FLATTEN_RESULT {
    std::vector<COMPONENT_TEMPLATE> templates;
    int skipped_ports = 0;
    int skipped_frames = 0;
    std::vector<QString> notes;
};

FLATTEN_RESULT flatten_symbol_library(const eda::core::SymbolLibrary& library);

// 按 (symbol_id, section) 合并模板：同键覆盖，否则追加。
void merge_component_templates(std::vector<COMPONENT_TEMPLATE> incoming);

// 元器件库 JSON 读写：format_version = 1；导入时按 symbol_id（缺失时按名称）覆盖同名符号。
bool import_component_library(const QString& path, QString* error);
bool export_component_library(const QString& path, QString* error);

#endif // COMPONENT_LIBRARY_H
