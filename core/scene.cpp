#include "core/scene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace eda::core {

struct Scene::Node {
    explicit Node(const Rect2& node_bounds) : bounds(node_bounds) {}

    [[nodiscard]] bool leaf() const noexcept { return children[0] == nullptr; }

    Rect2 bounds;
    std::vector<ObjectId> items;
    std::array<std::unique_ptr<Node>, 4> children;
};

Scene::Scene(SceneOptions options) : options_(options) {
    if (!std::isfinite(options_.min_node_size) || options_.min_node_size <= 0.0 ||
        options_.node_capacity == 0) {
        throw std::invalid_argument("Invalid quadtree options");
    }
}

Scene::~Scene() = default;
Scene::Scene(Scene&&) noexcept = default;
Scene& Scene::operator=(Scene&&) noexcept = default;

void Scene::rebuild(const Document& document) {
    entries_.clear();
    root_.reset();

    for (const auto& [id, object] : document.objects()) {
        entries_.emplace(id, bounds(object));
    }
    if (entries_.empty()) {
        return;
    }

    Rect2 total = entries_.begin()->second;
    for (const auto& [id, entry_bounds] : entries_) {
        (void)id;
        total.extend(entry_bounds);
    }

    const double content_size = std::max(total.sizes().maxCoeff(), options_.min_node_size * 2.0);
    const double side = content_size + std::max(options_.min_node_size, content_size * 0.05) * 2.0;
    const Vector2 half_side = Vector2::Constant(side * 0.5);
    const Point2 center = total.center();
    root_ = std::make_unique<Node>(Rect2(center - half_side, center + half_side));

    for (const auto& [id, entry_bounds] : entries_) {
        (void)entry_bounds;
        insert(*root_, id, 0);
    }
}

void Scene::apply_change(const Document& document, const ChangeSet& changes) {
    if (changes.empty()) {
        return;
    }
    if (root_ == nullptr) {
        // 空场景首次出现对象：仍走一次建树，之后都是局部更新。
        rebuild(document);
        return;
    }

    for (const ObjectId id : changes.removed) {
        remove(*root_, id);
        entries_.erase(id);
    }

    for (const ObjectId id : changes.updated) {
        const Object* object = document.find(id);
        if (object == nullptr) {
            remove(*root_, id);
            entries_.erase(id);
            continue;
        }
        const auto entry = entries_.find(id);
        if (entry != entries_.end()) {
            remove(*root_, id);
        }
        const Rect2 object_bounds = bounds(*object);
        if (!root_->bounds.contains(object_bounds)) {
            // 对象移出当前根范围（例如远距离拖拽）：重新定根，避免查不到。
            rebuild(document);
            return;
        }
        entries_.insert_or_assign(id, object_bounds);
        insert(*root_, id, 0);
    }

    for (const ObjectId id : changes.added) {
        if (entries_.contains(id)) {
            continue;
        }
        const Object* object = document.find(id);
        if (object == nullptr) {
            continue;
        }
        const Rect2 object_bounds = bounds(*object);
        if (!root_->bounds.contains(object_bounds)) {
            rebuild(document);
            return;
        }
        entries_.emplace(id, object_bounds);
        insert(*root_, id, 0);
    }
}

void Scene::remove(Node& node, ObjectId id) {
    const auto item = std::find(node.items.begin(), node.items.end(), id);
    if (item != node.items.end()) {
        node.items.erase(item);
    }
    if (node.leaf()) {
        return;
    }

    const auto entry = entries_.find(id);
    if (entry == entries_.end()) {
        return;
    }
    for (const auto& child : node.children) {
        if (child != nullptr && child->bounds.intersects(entry->second)) {
            remove(*child, id);
        }
    }
}

void Scene::insert(Node& node, ObjectId id, std::size_t depth) {
    const Rect2& item_bounds = entries_.at(id);
    if (!node.leaf()) {
        for (const auto& child : node.children) {
            if (child->bounds.contains(item_bounds)) {
                insert(*child, id, depth + 1);
                return;
            }
        }
        node.items.push_back(id);
        return;
    }

    node.items.push_back(id);
    const Vector2 child_size = node.bounds.sizes() * 0.5;
    const bool can_split = depth < options_.max_depth &&
                           child_size.x() >= options_.min_node_size &&
                           child_size.y() >= options_.min_node_size;
    if (node.items.size() > options_.node_capacity && can_split) {
        split(node, depth);
    }
}

void Scene::split(Node& node, std::size_t depth) {
    const Point2 minimum = node.bounds.min();
    const Point2 maximum = node.bounds.max();
    const Point2 center = node.bounds.center();
    const Point2 x_split(center.x(), minimum.y());
    const Point2 y_split(minimum.x(), center.y());

    node.children[0] = std::make_unique<Node>(Rect2(minimum, center));
    node.children[1] = std::make_unique<Node>(Rect2(x_split, Point2(maximum.x(), center.y())));
    node.children[2] = std::make_unique<Node>(Rect2(y_split, Point2(center.x(), maximum.y())));
    node.children[3] = std::make_unique<Node>(Rect2(center, maximum));

    std::vector<ObjectId> items = std::move(node.items);
    node.items.clear();
    for (const ObjectId id : items) {
        bool inserted = false;
        for (const auto& child : node.children) {
            if (child->bounds.contains(entries_.at(id))) {
                insert(*child, id, depth + 1);
                inserted = true;
                break;
            }
        }
        if (!inserted) {
            node.items.push_back(id);
        }
    }
}

std::vector<ObjectId> Scene::query(const Rect2& rect) const {
    std::vector<ObjectId> result;
    if (root_ == nullptr || rect.isEmpty() || !is_finite(rect)) {
        return result;
    }

    query(*root_, rect, result);
    std::sort(result.begin(), result.end());
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

void Scene::query(const Node& node, const Rect2& rect, std::vector<ObjectId>& result) const {
    if (!node.bounds.intersects(rect)) {
        return;
    }

    for (const ObjectId id : node.items) {
        const auto entry = entries_.find(id);
        if (entry != entries_.end() && entry->second.intersects(rect)) {
            result.push_back(id);
        }
    }
    for (const auto& child : node.children) {
        if (child != nullptr) {
            query(*child, rect, result);
        }
    }
}

std::vector<ObjectId> Scene::query_point(const Point2& point, double tolerance) const {
    if (!is_finite(point) || !std::isfinite(tolerance)) {
        return {};
    }
    const Vector2 offset = Vector2::Constant(std::max(0.0, tolerance));
    return query(Rect2(point - offset, point + offset));
}

std::size_t Scene::tree_depth() const noexcept {
    if (root_ == nullptr) {
        return 0;
    }

    const auto depth = [](const auto& self, const Node& node) -> std::size_t {
        std::size_t result = 0;
        for (const auto& child : node.children) {
            if (child != nullptr) {
                result = std::max(result, self(self, *child) + 1);
            }
        }
        return result;
    };
    return depth(depth, *root_);
}

} // namespace eda::core
