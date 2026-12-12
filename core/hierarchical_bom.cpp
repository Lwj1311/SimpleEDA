#include "core/hierarchical_bom.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <tuple>

namespace eda::core {

namespace {

// 自然顺序比较：R2 排在 R10 前；数字段按数值比较。
bool natural_less(const std::string& left, const std::string& right)
{
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < left.size() && j < right.size()) {
        const unsigned char a = static_cast<unsigned char>(left[i]);
        const unsigned char b = static_cast<unsigned char>(right[j]);
        if (std::isdigit(a) && std::isdigit(b)) {
            std::size_t i_end = i;
            std::size_t j_end = j;
            while (i_end < left.size() &&
                   std::isdigit(static_cast<unsigned char>(left[i_end]))) {
                ++i_end;
            }
            while (j_end < right.size() &&
                   std::isdigit(static_cast<unsigned char>(right[j_end]))) {
                ++j_end;
            }
            const long long left_value = std::stoll(left.substr(i, i_end - i));
            const long long right_value = std::stoll(right.substr(j, j_end - j));
            if (left_value != right_value) {
                return left_value < right_value;
            }
            i = i_end;
            j = j_end;
            continue;
        }
        if (a != b) {
            return a < b;
        }
        ++i;
        ++j;
    }
    return left.size() < right.size();
}

std::string csv_escape(const std::string& text)
{
    if (text.find_first_of(",\"\n") == std::string::npos) {
        return text;
    }
    std::string escaped = "\"";
    for (const char character : text) {
        if (character == '"') {
            escaped += '"';
        }
        escaped += character;
    }
    escaped += '"';
    return escaped;
}

} // namespace

std::vector<HIER_BOM_ROW> derive_hierarchical_bom(SHEET_PROVIDER& provider,
                                                  const std::vector<std::uint64_t>& root_sheet_ids)
{
    const SHEET_INSTANCE_TREE tree = collect_sheet_instances(provider, root_sheet_ids);

    // 分组键：值 + 封装 + 制造商料号。
    std::vector<HIER_BOM_ROW> rows;
    for (const SHEET_INSTANCE& instance : tree.instances) {
        if (instance.document == nullptr) {
            continue;
        }
        for (const auto& [object_id, object] : instance.document->objects()) {
            (void)object_id;
            const auto* component = std::get_if<Component>(&object.entity);
            if (component == nullptr) {
                continue;
            }
            const std::string reference = instance.instance + component->reference;
            const auto key = std::make_tuple(component->value, component->footprint,
                                             component->manufacturer_part_number);
            const auto found = std::find_if(
                rows.begin(), rows.end(), [&key](const HIER_BOM_ROW& row) {
                    return std::make_tuple(row.value, row.footprint,
                                           row.manufacturer_part_number) == key;
                });
            if (found == rows.end()) {
                HIER_BOM_ROW row;
                row.value = component->value;
                row.footprint = component->footprint;
                row.manufacturer_part_number = component->manufacturer_part_number;
                row.references.push_back(reference);
                rows.push_back(std::move(row));
            } else {
                found->references.push_back(reference);
            }
        }
    }

    for (HIER_BOM_ROW& row : rows) {
        std::sort(row.references.begin(), row.references.end(), natural_less);
    }
    std::sort(rows.begin(), rows.end(), [](const HIER_BOM_ROW& left, const HIER_BOM_ROW& right) {
        if (left.references.empty() || right.references.empty()) {
            return left.references.size() < right.references.size();
        }
        return natural_less(left.references.front(), right.references.front());
    });
    return rows;
}

std::string hierarchical_bom_to_csv(const std::vector<HIER_BOM_ROW>& rows)
{
    std::ostringstream stream;
    stream << "Item,Quantity,References,Value,Footprint,ManufacturerPartNumber\n";
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const HIER_BOM_ROW& row = rows[index];
        std::ostringstream references;
        for (std::size_t ref = 0; ref < row.references.size(); ++ref) {
            if (ref != 0) {
                references << ' ';
            }
            references << row.references[ref];
        }
        stream << (index + 1) << ',' << row.quantity() << ',' << csv_escape(references.str())
               << ',' << csv_escape(row.value) << ',' << csv_escape(row.footprint) << ','
               << csv_escape(row.manufacturer_part_number) << '\n';
    }
    return stream.str();
}

} // namespace eda::core
