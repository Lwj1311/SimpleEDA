#include "core/selection.h"

#include <algorithm>

namespace eda::core {

bool Selection::add(ObjectId id) {
    if (!id) {
        return false;
    }
    const auto [iterator, inserted] = index_.insert(id);
    if (!inserted) {
        return false;
    }
    ids_.push_back(id);
    return true;
}

bool Selection::remove(ObjectId id) {
    if (index_.erase(id) == 0) {
        return false;
    }
    const auto iterator = std::find(ids_.begin(), ids_.end(), id);
    if (iterator != ids_.end()) {
        ids_.erase(iterator);
    }
    return true;
}

void Selection::select_all(const Document& document, std::optional<ObjectType> type_filter) {
    clear();
    for (const auto& [id, object] : document.objects()) {
        if (!type_filter || type_of(object) == *type_filter) {
            ids_.push_back(id);
            index_.insert(id);
        }
    }
}

void Selection::prune(const Document& document) {
    std::erase_if(ids_, [this, &document](const ObjectId id) {
        if (document.find(id) != nullptr) {
            return false;
        }
        index_.erase(id);
        return true;
    });
}

} // namespace eda::core
