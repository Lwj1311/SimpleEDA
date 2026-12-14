#pragma once

// 符号库模型：一个 .sedalib 是一个库，库里是若干符号定义，每个符号含 1..N 个单元。
// 四类符号（普通/电源/端口/图框）共用同一份 sections 容器，差别只在元数据与校验。

#include "core/document.h"
#include "core/object.h"

#include <string>
#include <string_view>
#include <vector>

namespace eda::core {

enum class SymbolClass {
    Part,
    Power,
    Port,
    SheetFrame,
};

// 普通符号的单元同质性：同质 = 各单元引脚可互换（如四运放）。
enum class UnitKind {
    Homogeneous,
    Heterogeneous,
};

enum class FrameEdge {
    Left,
    Right,
    Top,
    Bottom,
};

// 图框符号的边框入口，对应子图纸上的同名端口。
struct FrameEntry {
    std::string name;
    PortDirection direction = PortDirection::Input;
    FrameEdge edge = FrameEdge::Left;
    double offset = 0.0;

    bool operator==(const FrameEntry&) const = default;
};

struct SymbolDefinition {
    SymbolClass symbol_class = SymbolClass::Part;
    // 库内唯一 ID，如 "builtin.lm358"。
    std::string symbol_id;
    std::string name;
    std::string category;
    std::string icon;
    std::string reference_prefix = "U";
    // 电源符号的网络名默认值。
    std::string value;
    std::string footprint;
    std::string manufacturer_part_number;
    std::string description;
    UnitKind unit_kind = UnitKind::Heterogeneous;
    SectionSuffixStyle suffix_style = SectionSuffixStyle::Letter;
    // 至少 1 个；电源/端口/图框固定单 section。
    std::vector<SymbolSection> sections;
    PortDirection port_direction = PortDirection::Input;
    std::vector<FrameEntry> frame_entries;

    [[nodiscard]] bool is_multi_section() const noexcept { return sections.size() > 1; }
};

struct SymbolLibrary {
    std::vector<SymbolDefinition> symbols;
};

// 类别名与枚举互转；未知名字返回 Part / "part"。
[[nodiscard]] std::string_view symbol_class_name(SymbolClass value) noexcept;
[[nodiscard]] SymbolClass symbol_class_from_name(std::string_view name) noexcept;
[[nodiscard]] std::string_view unit_kind_name(UnitKind value) noexcept;
[[nodiscard]] UnitKind unit_kind_from_name(std::string_view name) noexcept;
[[nodiscard]] std::string_view frame_edge_name(FrameEdge value) noexcept;
[[nodiscard]] FrameEdge frame_edge_from_name(std::string_view name) noexcept;
[[nodiscard]] std::string_view section_suffix_style_name(SectionSuffixStyle value) noexcept;
[[nodiscard]] SectionSuffixStyle section_suffix_style_from_name(std::string_view name) noexcept;

// 类别硬约束。返回空串表示通过，否则是可读错误。
[[nodiscard]] std::string validate_symbol(const SymbolDefinition& symbol);

// 图框入口在边框上的落点：edge 决定贴哪条边，offset 为沿该边自左/自下起的距离。
// 画布绘制与 SheetEntry 生成共用这一个换算，避免两处口径漂移。
[[nodiscard]] Point2 frame_entry_point(const FrameEntry& entry, const Rect2& frame);

// 编辑态 Document ↔ 落盘 SymbolSection。只接受 7 种几何图元与 Pin。
[[nodiscard]] SymbolSection section_from_document(const Document& document);
[[nodiscard]] Document section_to_document(const SymbolSection& section);

} // namespace eda::core