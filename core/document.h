#pragma once

#include "core/object.h"
#include "core/symbol_registry.h"
#include "core/page.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace eda::core {

struct ChangeSet {
    std::uint64_t revision = 0;
    std::vector<ObjectId> added;
    std::vector<ObjectId> removed;
    std::vector<ObjectId> updated;

    [[nodiscard]] bool empty() const noexcept {
        return added.empty() && removed.empty() && updated.empty();
    }
};

// 文档类型决定 Pin 的父对象约束：
// Schematic 要求 Pin 有父 Component；Symbol 允许独立引脚（符号编辑器里画引脚）。
enum class DocumentKind {
    Schematic,
    Symbol,
};

class Document {
public:
    using ObjectMap = std::map<ObjectId, Object>;

    Document() = default;
    Document(const std::vector<Object>& objects, ObjectId next_id,
             DocumentKind kind = DocumentKind::Schematic);

    [[nodiscard]] DocumentKind kind() const noexcept { return kind_; }

    [[nodiscard]] std::size_t size() const noexcept { return objects_.size(); }
    [[nodiscard]] bool empty() const noexcept { return objects_.empty(); }
    [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }
    [[nodiscard]] ObjectId next_id() const noexcept { return next_id_; }
    [[nodiscard]] const PageSettings& page() const noexcept { return page_; }
    // 图纸幅面属于文档元数据：不改变对象表与 revision，保存时随文件持久化。
    void set_page(const PageSettings& page) noexcept { page_ = page; }

    [[nodiscard]] const Object* find(ObjectId id) const noexcept;
    [[nodiscard]] const ObjectMap& objects() const noexcept { return objects_; }
    // 文档级符号缓存：加载/粘贴后按内容去重，实例只持共享 section。
    [[nodiscard]] const SymbolRegistry& symbol_registry() const noexcept {
        return symbol_registry_;
    }

    // 返回 parent_id 指向 id 的子对象（当前即 Component 下的 Pin）。
    [[nodiscard]] std::vector<ObjectId> children_of(ObjectId id) const;

    // 返回 ids 及其级联影响的子对象（Component 的 Pin），排序去重。
    [[nodiscard]] std::vector<ObjectId> expand_with_children(const std::vector<ObjectId>& ids) const;

    ChangeSet add(Entity entity, Style style = {});
    // 原子写入一个 Component 及其全部 Pin：Pin 的 parent_id 由本函数赋值，
    // 全部校验通过后才落库，返回单个 ChangeSet（added 中 Component 在前）。
    ChangeSet add_component(Component component, std::vector<Pin> pins);
    // 原子写入一个 SheetSymbol 及其全部 SheetEntry：Entry 的 parent_id 由本函数赋值，
    // 全部校验通过后才落库，返回单个 ChangeSet（added 中 SheetSymbol 在前）。
    ChangeSet add_sheet_symbol(SheetSymbol symbol, std::vector<SheetEntry> entries);
    // 原子写入一条导线与自动规划出的连接点：全部校验通过后一次 revision，
    // 返回单个 ChangeSet（added 中 Wire 在前）。
    ChangeSet add_wire(Wire wire, std::vector<Junction> junctions, Style style = {});
    // 改变 Component 位姿，并同步重算其全部 Pin 的世界坐标与朝向；一次 revision。
    ChangeSet transform_component(ObjectId id, double rotation, bool mirrored);
    // 扫描同前缀位号，返回下一个可用位号（如 "R1" 已存在则返回 "R2"）。
    [[nodiscard]] std::string next_reference(std::string_view prefix) const;
    // 多单元位号分配：
    // 1. 同 symbol 的已有基位号里，若目标 section 空闲则复用该基位号；
    // 2. 否则用 next_reference 分配新基位号；
    // 3. section 越界返回 nullopt（同一基位号的该单元已被占用时也会走新基位号）。
    [[nodiscard]] std::optional<UnitAssignment> allocate_unit(std::string_view prefix,
                                                             std::string_view symbol_id,
                                                             std::uint32_t section,
                                                             std::uint32_t section_count) const;
    // 同质符号用：取已有基位号的第一个空闲单元；全部被占则新基位号的第 0 单元。
    [[nodiscard]] std::optional<UnitAssignment> allocate_free_unit(
        std::string_view prefix, std::string_view symbol_id,
        std::uint32_t section_count) const;
    ChangeSet restore(Object object);
    ChangeSet restore(const std::vector<Object>& objects);

    // 删除对象；若为 Component，则级联删除其 Pin，整体记为一次 revision。
    ChangeSet remove(ObjectId id);
    ChangeSet remove(const std::vector<ObjectId>& ids);

    // 移动对象；若为 Component，则其 Pin 同步平移，整体记为一次 revision。
    ChangeSet move(ObjectId id, const Vector2& delta);
    ChangeSet move(const std::vector<ObjectId>& ids, const Vector2& delta);

    ChangeSet update(Object object);
    ChangeSet update(const std::vector<Object>& objects);

private:
    [[nodiscard]] ChangeSet no_change() const noexcept;
    void index_object(const Object& object);
    void share_symbol_body(Entity& entity);
    void share_symbol_body(Component& component);
    void unindex_object(const Object& object);
    void index_reference(const std::string& reference);
    void unindex_reference(const std::string& reference);
    void insert_child(ObjectId parent_id, ObjectId child_id);

    ObjectMap objects_;
    DocumentKind kind_ = DocumentKind::Schematic;
    SymbolRegistry symbol_registry_;
    // children_ / parent_of_ 是 objects_ 的派生索引：Pin→Component、
    // SheetEntry→SheetSymbol；所有写路径必须成对维护。
    std::unordered_map<ObjectId, std::vector<ObjectId>> children_;
    std::unordered_map<ObjectId, ObjectId> parent_of_;
    // 位号索引：完整位号用于去重，prefix→最大序号用于 O(1) 分配。
    std::unordered_map<std::string, std::size_t> reference_counts_;
    std::unordered_map<std::string, std::uint64_t> reference_max_;
    std::unordered_map<std::string, std::map<std::uint64_t, std::size_t>> reference_numbers_;
    ObjectId next_id_{1};
    std::uint64_t revision_ = 0;
    PageSettings page_{};
};

} // namespace eda::core
