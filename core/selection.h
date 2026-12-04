#pragma once

#include "core/document.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace eda::core {

class Selection {
public:
    [[nodiscard]] const std::vector<ObjectId>& ids() const noexcept { return ids_; }
    [[nodiscard]] std::size_t size() const noexcept { return ids_.size(); }
    [[nodiscard]] bool empty() const noexcept { return ids_.empty(); }
    [[nodiscard]] bool contains(ObjectId id) const noexcept;

    void clear() noexcept { ids_.clear(); }
    bool add(ObjectId id);
    bool remove(ObjectId id);
    void select_all(const Document& document,
                    std::optional<ObjectType> type_filter = std::nullopt);
    void prune(const Document& document);

private:
    std::vector<ObjectId> ids_;
};

} // namespace eda::core
