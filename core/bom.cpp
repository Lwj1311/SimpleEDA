#include "core/bom.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <limits>
#include <map>
#include <tuple>

namespace eda::core {
namespace {

struct ReferenceKey {
    std::string prefix;
    std::uint64_t number = 0;
    bool has_number = false;
};

// 拆分位号为字母前缀与首个数字段，用于自然排序。
ReferenceKey split_reference(const std::string& reference) {
    ReferenceKey key;
    std::size_t pos = 0;
    while (pos < reference.size() &&
           std::isdigit(static_cast<unsigned char>(reference[pos])) == 0) {
        ++pos;
    }
    key.prefix = reference.substr(0, pos);
    std::size_t end = pos;
    while (end < reference.size() &&
           std::isdigit(static_cast<unsigned char>(reference[end])) != 0) {
        ++end;
    }
    if (end > pos) {
        key.has_number = true;
        try {
            key.number = std::stoull(reference.substr(pos, end - pos));
        } catch (const std::exception&) {
            // 超出数值范围时按最大值处理，保证排序稳定。
            key.number = std::numeric_limits<std::uint64_t>::max();
        }
    }
    return key;
}

bool natural_less(const std::string& first, const std::string& second) {
    const ReferenceKey lhs = split_reference(first);
    const ReferenceKey rhs = split_reference(second);
    if (lhs.prefix != rhs.prefix) {
        return lhs.prefix < rhs.prefix;
    }
    if (lhs.has_number && rhs.has_number && lhs.number != rhs.number) {
        return lhs.number < rhs.number;
    }
    if (lhs.has_number != rhs.has_number) {
        return lhs.has_number;
    }
    return first < second;
}

std::string csv_escape(const std::string& field) {
    if (field.find_first_of(",\"\r\n") == std::string::npos) {
        return field;
    }
    std::string escaped = "\"";
    for (const char value : field) {
        if (value == '\"') {
            escaped += "\"\"";
        } else {
            escaped += value;
        }
    }
    escaped += '\"';
    return escaped;
}

// 电源符号不进 BOM：位号为空，或带 Power 类型引脚。
bool is_power_symbol(const Document& document, ObjectId id, const Component& component) {
    if (component.reference.empty()) {
        return true;
    }
    for (const ObjectId child_id : document.children_of(id)) {
        const Object* child = document.find(child_id);
        if (child == nullptr) {
            continue;
        }
        if (const Pin* pin = std::get_if<Pin>(&child->entity)) {
            if (pin->electrical_type == PinElectricalType::Power) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

std::vector<BomRow> derive_bom(const Document& document) {
    using GroupKey = std::tuple<std::string, std::string, std::string>;
    std::map<GroupKey, std::vector<std::string>> groups;
    for (const auto& [id, object] : document.objects()) {
        const Component* component = std::get_if<Component>(&object.entity);
        if (component == nullptr || is_power_symbol(document, id, *component)) {
            continue;
        }
        groups[GroupKey{component->value, component->footprint,
                        component->manufacturer_part_number}]
            .push_back(component->reference);
    }

    std::vector<BomRow> rows;
    rows.reserve(groups.size());
    for (auto& [key, references] : groups) {
        std::sort(references.begin(), references.end(), natural_less);
        BomRow row;
        row.value = std::get<0>(key);
        row.footprint = std::get<1>(key);
        row.manufacturer_part_number = std::get<2>(key);
        row.references = std::move(references);
        rows.push_back(std::move(row));
    }
    std::sort(rows.begin(), rows.end(), [](const BomRow& lhs, const BomRow& rhs) {
        return natural_less(lhs.references.front(), rhs.references.front());
    });
    return rows;
}

std::string bom_to_csv(const std::vector<BomRow>& rows) {
    std::string csv = "Item,Quantity,References,Value,Footprint,ManufacturerPartNumber\n";
    std::size_t item = 0;
    for (const BomRow& row : rows) {
        ++item;
        std::string references;
        for (const std::string& reference : row.references) {
            if (!references.empty()) {
                references += "; ";
            }
            references += reference;
        }
        csv += std::to_string(item);
        csv += ',' + std::to_string(row.quantity());
        csv += ',' + csv_escape(references);
        csv += ',' + csv_escape(row.value);
        csv += ',' + csv_escape(row.footprint);
        csv += ',' + csv_escape(row.manufacturer_part_number);
        csv += '\n';
    }
    return csv;
}

} // namespace eda::core
