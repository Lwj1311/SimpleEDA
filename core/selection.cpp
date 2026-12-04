#include "core/selection.h"

#include <algorithm>

namespace eda::core {

bool Selection::contains(ObjectId id) const noexcept {
    return std::find(ids_.begin(), ids_.end(), id) != ids_.end();
}

bool Selection::add(ObjectId id) {
    if (!id || contains(id)) {
        return false;
    }
    ids_.push_back(id);
    return true;
}

bool Selection::remove(ObjectId id) {
    const auto iterator = std::find(ids_.begin(), ids_.end(), id);
    if (iterator == ids_.end()) {
        return false;
    }
    ids_.erase(iterator);
    return true;
}

void Selection::select_all(const Document& document, std::optional<ObjectType> type_filter) {
    ids_.clear();
    for (const auto& [id, object] : document.objects()) {
        if (!type_filter || type_of(object) == *type_filter) {
            ids_.push_back(id);
        }
    }
}

void Selection::prune(const Document& document) {
    std::erase_if(ids_, [&document](const ObjectId id) {
        return document.find(id) == nullptr;
    });
}

} // namespace eda::core
