#pragma once

#include "core/document.h"

#include <cstddef>
#include <optional>
#include <unordered_set>
#include <vector>

namespace eda::core {

class Selection {
public:
    [[nodiscard]] const std::vector<ObjectId>& ids() const noexcept { return ids_; }
    [[nodiscard]] std::size_t size() const noexcept { return ids_.size(); }
    [[nodiscard]] bool empty() const noexcept { return ids_.empty(); }
    [[nodiscard]] bool contains(ObjectId id) const noexcept { return index_.contains(id); }

    void clear() noexcept {
        ids_.clear();
        index_.clear();
    }
    bool add(ObjectId id);
    bool remove(ObjectId id);
    void select_all(const Document& document,
                    std::optional<ObjectType> type_filter = std::nullopt);
    void prune(const Document& document);

private:
    // ids_ 保持稳定的选择顺序，index_ 把 contains 降到 O(1)。
    std::vector<ObjectId> ids_;
    std::unordered_set<ObjectId> index_;
};

} // namespace eda::core
