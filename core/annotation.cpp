#include "core/annotation.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>

namespace eda::core {

namespace {

// 位号前缀：reference 开头的连续非数字字符；为空时按 "U" 处理。
std::string reference_prefix(const std::string& reference)
{
    std::string prefix;
    for (const char character : reference) {
        if (std::isdigit(static_cast<unsigned char>(character)) != 0) {
            break;
        }
        prefix += character;
    }
    return prefix.empty() ? std::string("U") : prefix;
}

} // namespace

std::vector<Object> plan_reference_annotation(const Document& document)
{
    std::map<std::string, std::vector<const Object*>> groups;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (object.locked) {
            continue;
        }
        const auto* component = std::get_if<Component>(&object.entity);
        if (component == nullptr) {
            continue;
        }
        groups[reference_prefix(component->reference)].push_back(&object);
    }

    std::vector<Object> updated;
    for (auto& [prefix, components] : groups) {
        // 自上而下（y 递减）、自左向右（x 递增），最后按 id 保证确定性。
        std::sort(components.begin(), components.end(),
                  [](const Object* left, const Object* right) {
                      const auto& a = std::get<Component>(left->entity);
                      const auto& b = std::get<Component>(right->entity);
                      if (a.position.y() != b.position.y()) {
                          return a.position.y() > b.position.y();
                      }
                      if (a.position.x() != b.position.x()) {
                          return a.position.x() < b.position.x();
                      }
                      return left->id.value < right->id.value;
                  });
        int index = 1;
        for (const Object* object : components) {
            const auto& component = std::get<Component>(object->entity);
            const std::string reference = prefix + std::to_string(index++);
            if (component.reference == reference) {
                continue;
            }
            Object copy = *object;
            std::get<Component>(copy.entity).reference = reference;
            updated.push_back(std::move(copy));
        }
    }
    return updated;
}

} // namespace eda::core
