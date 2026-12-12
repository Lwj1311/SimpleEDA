#ifndef CORE_HIERARCHY_H
#define CORE_HIERARCHY_H

#include "core/document.h"
#include "core/project.h"

#include <cstdint>
#include <string>
#include <vector>

namespace eda::core {

// 图纸访问接口：层次校验按项目节点 id 获取图纸文档。
// 实现可优先返回已打开文档，未打开的从磁盘延迟加载。
class SHEET_PROVIDER {
public:
    virtual ~SHEET_PROVIDER() = default;

    // 返回图纸文档；图纸缺失或加载失败返回 nullptr。
    [[nodiscard]] virtual const Document* sheet_document(std::uint64_t sheet_id) = 0;
    // 返回项目中的图纸节点；不存在返回 nullptr。
    [[nodiscard]] virtual const ProjectNode* sheet_node(std::uint64_t sheet_id) const = 0;
    // 返回项目中全部图纸节点 id（顺序稳定）。
    [[nodiscard]] virtual std::vector<std::uint64_t> sheet_ids() const = 0;
};

enum class HIERARCHY_SEVERITY {
    Error,
    Warning,
};

struct HIERARCHY_ISSUE {
    HIERARCHY_SEVERITY severity = HIERARCHY_SEVERITY::Error;
    std::uint64_t sheet_id = 0; // 问题所在图纸
    ObjectId object_id{};       // 相关图元，可为空
    std::string message;        // 中文描述
};

// 图纸符号应具备的入口定义：由子图纸的端口推导（按端口在文档中的顺序）。
struct SHEET_ENTRY_DEFINITION {
    std::string name;
    PortDirection direction = PortDirection::Passive;
};

[[nodiscard]] std::vector<SHEET_ENTRY_DEFINITION> sheet_entry_definitions(const Document& child);

// 入口默认布局（mm）：沿符号左边框自上而下等距排列。
inline constexpr double kSheetEntrySpacing = 4.0;
inline constexpr double kSheetEntryTopMargin = 4.0;

// 计算入口在给定符号下的默认位置：index 为入口在子图纸端口列表中的序号。
[[nodiscard]] Point2 sheet_entry_position(const SheetSymbol& symbol, std::size_t index);

// 入口同步计划：新增缺失入口、移除已失效入口，保留仍然有效的入口及其位置。
struct ENTRY_SYNC_PLAN {
    std::vector<SheetEntry> add;  // 已完成定位（不含 parent_id，由写入方绑定）
    std::vector<ObjectId> remove; // 需要移除的入口对象
    [[nodiscard]] bool empty() const noexcept { return add.empty() && remove.empty(); }
};

// 依据子图纸端口计算父图纸中某个图纸符号需要新增/移除的入口。
ENTRY_SYNC_PLAN plan_entry_sync(const SheetSymbol& symbol, ObjectId symbol_id,
                                const Document& parent, const Document& child);

// 一层图纸实例：同一子图纸被多次引用时按实例路径区分。
struct SHEET_INSTANCE {
    std::uint64_t sheet_id = 0;
    std::string instance;              // 实例路径（顶层为空，子图纸形如 "PWR/"）
    std::size_t depth = 0;
    const Document* document = nullptr; // 缺失时为空
};

struct SHEET_INSTANCE_TREE {
    std::vector<SHEET_INSTANCE> instances;
    std::vector<std::string> errors;
};

// 从顶层图纸递归展开实例清单（同一图纸在祖先链上重复即报环并停止）。
[[nodiscard]] SHEET_INSTANCE_TREE collect_sheet_instances(
    SHEET_PROVIDER& provider, const std::vector<std::uint64_t>& root_sheet_ids);

// 全项目层次校验：入口与端口不匹配、端口未引出、方向冲突、实例名重复、
// 引用的图纸缺失、图纸循环引用。返回按图纸 id 排序的问题列表。
[[nodiscard]] std::vector<HIERARCHY_ISSUE> validate_hierarchy(SHEET_PROVIDER& provider);

} // namespace eda::core

#endif // CORE_HIERARCHY_H
