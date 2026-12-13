#pragma once

#include "core/document.h"

#include <cstddef>
#include <map>
#include <memory>
#include <vector>

namespace eda::core {

struct SceneOptions {
    std::size_t max_depth = 8;
    double min_node_size = 0.001;
    std::size_t node_capacity = 4;
};

class Scene {
public:
    explicit Scene(SceneOptions options = {});
    ~Scene();

    Scene(Scene&&) noexcept;
    Scene& operator=(Scene&&) noexcept;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    void rebuild(const Document& document);
    void apply_change(const Document& document, const ChangeSet& changes);

    [[nodiscard]] std::vector<ObjectId> query(const Rect2& rect) const;
    [[nodiscard]] std::vector<ObjectId> query_point(const Point2& point,
                                                    double tolerance = 0.0) const;

    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
    [[nodiscard]] bool empty() const noexcept { return entries_.empty(); }
    [[nodiscard]] std::size_t tree_depth() const noexcept;

private:
    struct Node;

    void insert(Node& node, ObjectId id, std::size_t depth);
    void remove(Node& node, ObjectId id);
    void split(Node& node, std::size_t depth);
    void query(const Node& node, const Rect2& rect, std::vector<ObjectId>& result) const;

    SceneOptions options_;
    std::map<ObjectId, Rect2> entries_;
    std::unique_ptr<Node> root_;
};

} // namespace eda::core
