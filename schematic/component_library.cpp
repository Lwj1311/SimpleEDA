#include "component_library.h"

#include "core/io/component_library_json.h"

#include <QObject>
#include <algorithm>
#include <filesystem>
#include <utility>
#include <vector>

namespace core = eda::core;

namespace {

core::LibrarySymbol to_symbol(const COMPONENT_TEMPLATE& item)
{
    core::LibrarySymbol symbol;
    symbol.symbol_id = item.symbol_id.toStdString();
    symbol.name = item.name.toStdString();
    symbol.category = item.category.toStdString();
    symbol.icon = item.icon.toStdString();
    symbol.reference_prefix = item.reference_prefix.toStdString();
    symbol.value = item.prototype.value;
    symbol.footprint = item.prototype.footprint;
    symbol.manufacturer_part_number = item.prototype.manufacturer_part_number;
    symbol.section = item.section;
    symbol.section_count = item.section_count;
    symbol.section_suffix = item.section_suffix;
    symbol.body = item.prototype.body_shapes();
    symbol.pins = item.pins;
    return symbol;
}

COMPONENT_TEMPLATE to_template(const core::LibrarySymbol& symbol)
{
    COMPONENT_TEMPLATE item;
    item.symbol_id = QString::fromStdString(symbol.symbol_id);
    item.name = QString::fromStdString(symbol.name);
    item.category = QString::fromStdString(symbol.category);
    if (item.category.isEmpty()) {
        item.category = QObject::tr("导入");
    }
    item.icon = QString::fromStdString(symbol.icon);
    item.reference_prefix = QString::fromStdString(symbol.reference_prefix);
    item.prototype.symbol = symbol.symbol_id;
    item.prototype.value = symbol.value;
    item.prototype.footprint = symbol.footprint;
    item.prototype.manufacturer_part_number = symbol.manufacturer_part_number;
    item.prototype.set_styled_shapes(symbol.body);
    item.pins = symbol.pins;
    item.section = symbol.section;
    item.section_count = std::max<std::uint32_t>(1, symbol.section_count);
    item.section_suffix = symbol.section_suffix;
    item.prototype.section = item.section;
    item.prototype.section_count = item.section_count;
    item.prototype.section_suffix = item.section_suffix;
    return item;
}

std::filesystem::path to_path(const QString& path)
{
    return std::filesystem::path(path.toStdWString());
}

} // namespace

std::vector<COMPONENT_TEMPLATE>& component_templates()
{
    static std::vector<COMPONENT_TEMPLATE> templates = builtin_component_templates();
    return templates;
}

bool import_component_library(const QString& path, QString* error)
{
    std::vector<core::LibrarySymbol> symbols;
    try {
        symbols = core::load_library_json(to_path(path));
    } catch (const std::exception& exception) {
        if (error) {
            *error = QObject::tr("无法读取元器件库 %1：%2")
                         .arg(path, QString::fromStdString(exception.what()));
        }
        return false;
    }

    auto& library = component_templates();
    for (const core::LibrarySymbol& symbol : symbols) {
        COMPONENT_TEMPLATE item = to_template(symbol);
        // 同一符号的多个单元共用 symbol_id，靠 section 区分。
        const auto existing = std::find_if(library.begin(), library.end(),
                                           [&item](const COMPONENT_TEMPLATE& candidate) {
                                               return candidate.symbol_id == item.symbol_id &&
                                                      candidate.section == item.section;
                                           });
        if (existing != library.end()) {
            *existing = std::move(item);
        } else {
            library.push_back(std::move(item));
        }
    }
    return true;
}

FLATTEN_RESULT flatten_symbol_library(const core::SymbolLibrary& library)
{
    FLATTEN_RESULT result;
    for (const core::SymbolDefinition& symbol : library.symbols) {
        if (symbol.symbol_class == core::SymbolClass::Port) {
            ++result.skipped_ports;
            continue;
        }
        if (symbol.symbol_class == core::SymbolClass::SheetFrame) {
            ++result.skipped_frames;
            continue;
        }

        const bool power = symbol.symbol_class == core::SymbolClass::Power;
        const std::size_t count = std::max<std::size_t>(1, symbol.sections.size());
        for (std::size_t index = 0; index < count; ++index) {
            COMPONENT_TEMPLATE item;
            item.symbol_id = QString::fromStdString(symbol.symbol_id);
            item.name = QString::fromStdString(symbol.name);
            item.category = QString::fromStdString(symbol.category);
            if (item.category.isEmpty()) {
                item.category = power ? QObject::tr("电源") : QObject::tr("导入");
            }
            item.icon = QString::fromStdString(symbol.icon);
            item.reference_prefix = QString::fromStdString(symbol.reference_prefix);
            item.power = power;
            item.section = static_cast<std::uint32_t>(index);
            item.section_count = static_cast<std::uint32_t>(count);
            item.section_suffix = symbol.suffix_style;

            item.prototype.symbol = symbol.symbol_id;
            item.prototype.value = symbol.value;
            item.prototype.footprint = symbol.footprint;
            item.prototype.manufacturer_part_number = symbol.manufacturer_part_number;
            item.prototype.section = item.section;
            item.prototype.section_count = item.section_count;
            item.prototype.section_suffix = item.section_suffix;

            const core::SymbolSection& section = symbol.sections[index];
            item.prototype.set_styled_shapes(section.body);
            item.pins.reserve(section.pins.size());
            for (const core::SymbolPin& source : section.pins) {
                core::Pin pin;
                pin.position = source.position;
                pin.number = source.number;
                pin.name = source.name;
                pin.electrical_type = source.electrical_type;
                pin.orientation = source.orientation;
                pin.length = source.length;
                item.pins.push_back(std::move(pin));
            }
            result.templates.push_back(std::move(item));
        }
    }

    if (result.skipped_ports > 0 || result.skipped_frames > 0) {
        result.notes.push_back(
            QObject::tr("扁平格式无法表达端口/图框，已跳过 %1 个端口符号、%2 个图框符号")
                .arg(result.skipped_ports)
                .arg(result.skipped_frames));
    }
    return result;
}

void merge_component_templates(std::vector<COMPONENT_TEMPLATE> incoming)
{
    auto& library = component_templates();
    for (COMPONENT_TEMPLATE& item : incoming) {
        const auto existing = std::find_if(library.begin(), library.end(),
                                           [&item](const COMPONENT_TEMPLATE& candidate) {
                                               return candidate.symbol_id == item.symbol_id &&
                                                      candidate.section == item.section;
                                           });
        if (existing != library.end()) {
            *existing = std::move(item);
        } else {
            library.push_back(std::move(item));
        }
    }
}

bool export_component_library(const QString& path, QString* error)
{
    std::vector<core::LibrarySymbol> symbols;
    symbols.reserve(component_templates().size());
    for (const COMPONENT_TEMPLATE& item : component_templates()) {
        symbols.push_back(to_symbol(item));
    }
    try {
        core::save_library_json(symbols, to_path(path));
    } catch (const std::exception& exception) {
        if (error) {
            *error = QObject::tr("无法写入元器件库 %1：%2")
                         .arg(path, QString::fromStdString(exception.what()));
        }
        return false;
    }
    return true;
}
