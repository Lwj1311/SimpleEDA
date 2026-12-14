#include "core/symbol_library.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace eda::core {
namespace {

std::string trimmed(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\n\r");
    return text.substr(first, last - first + 1);
}

std::optional<Shape> as_shape(const Entity& entity)
{
    // Entity 与 Shape 是两个 variant，但共享 7 种几何成员。
    return std::visit(
        [](const auto& value) -> std::optional<Shape> {
            using T = std::decay_t<decltype(value)>;
            if constexpr (variant_has<T, Shape>) {
                return Shape{value};
            } else {
                return std::nullopt;
            }
        },
        entity);
}

std::string class_specific_error(const SymbolDefinition& symbol)
{
    if (symbol.sections.empty()) {
        return "symbol '" + symbol.symbol_id + "' must have at least one section";
    }
    if (symbol.symbol_class != SymbolClass::Part && symbol.sections.size() != 1) {
        return "only part symbols may have multiple sections";
    }
    return {};
}

} // namespace

std::string_view symbol_class_name(SymbolClass value) noexcept
{
    switch (value) {
    case SymbolClass::Part:
        return "part";
    case SymbolClass::Power:
        return "power";
    case SymbolClass::Port:
        return "port";
    case SymbolClass::SheetFrame:
        return "sheet_frame";
    }
    return "part";
}

SymbolClass symbol_class_from_name(std::string_view name) noexcept
{
    if (name == "power") {
        return SymbolClass::Power;
    }
    if (name == "port") {
        return SymbolClass::Port;
    }
    if (name == "sheet_frame") {
        return SymbolClass::SheetFrame;
    }
    return SymbolClass::Part;
}

std::string_view unit_kind_name(UnitKind value) noexcept
{
    return value == UnitKind::Homogeneous ? "homogeneous" : "heterogeneous";
}

UnitKind unit_kind_from_name(std::string_view name) noexcept
{
    return name == "homogeneous" ? UnitKind::Homogeneous : UnitKind::Heterogeneous;
}

std::string_view frame_edge_name(FrameEdge value) noexcept
{
    switch (value) {
    case FrameEdge::Left:
        return "left";
    case FrameEdge::Right:
        return "right";
    case FrameEdge::Top:
        return "top";
    case FrameEdge::Bottom:
        return "bottom";
    }
    return "left";
}

FrameEdge frame_edge_from_name(std::string_view name) noexcept
{
    if (name == "right") {
        return FrameEdge::Right;
    }
    if (name == "top") {
        return FrameEdge::Top;
    }
    if (name == "bottom") {
        return FrameEdge::Bottom;
    }
    return FrameEdge::Left;
}

std::string_view section_suffix_style_name(SectionSuffixStyle value) noexcept
{
    return value == SectionSuffixStyle::Number ? "number" : "letter";
}

SectionSuffixStyle section_suffix_style_from_name(std::string_view name) noexcept
{
    return name == "number" ? SectionSuffixStyle::Number : SectionSuffixStyle::Letter;
}

std::string validate_symbol(const SymbolDefinition& symbol)
{
    if (trimmed(symbol.symbol_id).empty()) {
        return "symbol_id must not be empty";
    }
    if (trimmed(symbol.name).empty()) {
        return "symbol '" + symbol.symbol_id + "' must have a name";
    }
    if (const std::string message = class_specific_error(symbol); !message.empty()) {
        return message;
    }

    for (const SymbolSection& section : symbol.sections) {
        for (const SymbolPin& pin : section.pins) {
            if (!pin.position.allFinite() || !std::isfinite(pin.length) || pin.length < 0.0) {
                return "symbol '" + symbol.symbol_id + "' has an invalid pin";
            }
        }
    }

    if (symbol.symbol_class == SymbolClass::Power) {
        const SymbolSection& section = symbol.sections.front();
        std::size_t power_pins = 0;
        for (const SymbolPin& pin : section.pins) {
            if (pin.electrical_type == PinElectricalType::Power) {
                ++power_pins;
            }
        }
        if (power_pins != 1) {
            return "power symbol '" + symbol.symbol_id + "' must have exactly one power pin";
        }
    }

    if (symbol.symbol_class == SymbolClass::Port) {
        const SymbolSection& section = symbol.sections.front();
        if (section.pins.size() != 1) {
            return "port symbol '" + symbol.symbol_id + "' must have exactly one pin";
        }
    }

    if (symbol.symbol_class == SymbolClass::SheetFrame) {
        const SymbolSection& section = symbol.sections.front();
        std::size_t rectangles = 0;
        for (const StyledShape& item : section.body) {
            if (std::holds_alternative<Rectangle>(item.shape)) {
                ++rectangles;
                if (!is_valid(std::get<Rectangle>(item.shape))) {
                    return "sheet frame symbol '" + symbol.symbol_id +
                           "' has an invalid frame rectangle";
                }
            }
        }
        if (rectangles != 1) {
            return "sheet frame symbol '" + symbol.symbol_id +
                   "' must have exactly one frame rectangle";
        }
        for (const FrameEntry& entry : symbol.frame_entries) {
            if (!std::isfinite(entry.offset) || entry.offset < 0.0) {
                return "sheet frame symbol '" + symbol.symbol_id + "' has an invalid entry offset";
            }
        }
    }

    return {};
}

SymbolSection section_from_document(const Document& document)
{
    SymbolSection section;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (const std::optional<Shape> shape = as_shape(object.entity); shape.has_value()) {
            section.body.push_back(StyledShape{*shape, object.style});
            continue;
        }
        if (const Pin* pin = std::get_if<Pin>(&object.entity); pin != nullptr) {
            SymbolPin converted;
            converted.position = pin->position;
            converted.number = pin->number;
            converted.name = pin->name;
            converted.electrical_type = pin->electrical_type;
            converted.orientation = pin->orientation;
            converted.length = pin->length;
            section.pins.push_back(std::move(converted));
            continue;
        }
        throw std::invalid_argument(std::string("symbol section cannot contain ") +
                                    std::string(type_name(type_of(object))));
    }
    return section;
}

Point2 frame_entry_point(const FrameEntry& entry, const Rect2& frame)
{
    const double offset = std::max(0.0, entry.offset);
    const double left = frame.min().x();
    const double right = frame.max().x();
    const double bottom = frame.min().y();
    const double top = frame.max().y();
    switch (entry.edge) {
    case FrameEdge::Left:
        return Point2(left, std::min(top, bottom + offset));
    case FrameEdge::Right:
        return Point2(right, std::min(top, bottom + offset));
    case FrameEdge::Top:
        return Point2(std::min(right, left + offset), top);
    case FrameEdge::Bottom:
        return Point2(std::min(right, left + offset), bottom);
    }
    return frame.center();
}

Document section_to_document(const SymbolSection& section)
{
    std::vector<Object> objects;
    objects.reserve(section.body.size() + section.pins.size());
    ObjectId next_id{1};

    for (const StyledShape& item : section.body) {
        const Entity entity = std::visit([](const auto& value) { return Entity{value}; },
                                         item.shape);
        objects.push_back(Object{next_id, entity, item.style, true, false});
        ++next_id.value;
    }
    for (const SymbolPin& pin : section.pins) {
        Pin converted;
        converted.position = pin.position;
        converted.number = pin.number;
        converted.name = pin.name;
        converted.electrical_type = pin.electrical_type;
        converted.orientation = pin.orientation;
        converted.length = pin.length;
        objects.push_back(Object{next_id, Entity{std::move(converted)}, Style{}, true, false});
        ++next_id.value;
    }
    return Document(objects, next_id, DocumentKind::Symbol);
}

} // namespace eda::core