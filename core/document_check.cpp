#include "core/document_check.h"

#include <map>
#include <utility>

namespace eda::core {

std::vector<UnitIssue> check_units(const Document& document)
{
    std::vector<UnitIssue> issues;
    // (基位号, 单元号) → 首个占用者，用于发现同一单元被放两次。
    std::map<std::pair<std::string, std::uint32_t>, ObjectId> occupied;

    for (const auto& [id, object] : document.objects()) {
        const auto* component = std::get_if<Component>(&object.entity);
        if (component == nullptr || component->reference.empty()) {
            // 空位号是电源符号等不进位号的器件，不参与单元校验。
            continue;
        }
        const std::uint32_t count = component->section_count == 0 ? 1 : component->section_count;
        if (component->section >= count) {
            issues.push_back(
                UnitIssue{id, "位号 " + component->reference + " 的单元索引 " +
                                  std::to_string(component->section) + " 越界（共 " +
                                  std::to_string(count) + " 个单元）"});
            continue;
        }
        const auto key = std::make_pair(component->reference, component->section);
        const auto [iterator, inserted] = occupied.try_emplace(key, id);
        if (!inserted) {
            issues.push_back(UnitIssue{id, "位号 " + component->reference + " 的单元 " +
                                              section_suffix_text(component->section,
                                                                  component->section_suffix) +
                                              " 重复放置（与另一个实例冲突）"});
        }
    }
    return issues;
}

} // namespace eda::core