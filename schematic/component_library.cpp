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
