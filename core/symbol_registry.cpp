#include "core/symbol_registry.h"

#include <cstring>
#include <type_traits>
#include <variant>

namespace eda::core {
namespace {

std::uint64_t double_bits(double value) noexcept
{
    // +0 与 -0 几何相同，统一成 +0，避免同一外形被算成两份。
    if (value == 0.0) {
        value = 0.0;
    }
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

void append(std::string& key, std::uint64_t value)
{
    key.push_back('|');
    key += std::to_string(value);
}

void append_style(std::string& key, const Style& style)
{
    append(key, style.stroke_color);
    append(key, style.fill_color);
    append(key, double_bits(style.line_width));
}

void append_shape(std::string& key, const Shape& shape)
{
    append(key, static_cast<std::uint64_t>(shape.index()));
    std::visit(
        [&key](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, Line>) {
                append(key, double_bits(value.start.x()));
                append(key, double_bits(value.start.y()));
                append(key, double_bits(value.end.x()));
                append(key, double_bits(value.end.y()));
            } else if constexpr (std::is_same_v<T, Rectangle>) {
                append(key, double_bits(value.position.x()));
                append(key, double_bits(value.position.y()));
                append(key, double_bits(value.size.x()));
                append(key, double_bits(value.size.y()));
            } else if constexpr (std::is_same_v<T, Point>) {
                append(key, double_bits(value.position.x()));
                append(key, double_bits(value.position.y()));
            } else if constexpr (std::is_same_v<T, Circle>) {
                append(key, double_bits(value.center.x()));
                append(key, double_bits(value.center.y()));
                append(key, double_bits(value.radius));
            } else if constexpr (std::is_same_v<T, Arc>) {
                append(key, double_bits(value.center.x()));
                append(key, double_bits(value.center.y()));
                append(key, double_bits(value.radius));
                append(key, double_bits(value.start_angle));
                append(key, double_bits(value.end_angle));
            } else if constexpr (std::is_same_v<T, Polyline> || std::is_same_v<T, Spline>) {
                append(key, static_cast<std::uint64_t>(value.points.size()));
                for (const Point2& point : value.points) {
                    append(key, double_bits(point.x()));
                    append(key, double_bits(point.y()));
                }
                if constexpr (std::is_same_v<T, Polyline>) {
                    append(key, value.closed ? 1 : 0);
                }
            }
        },
        shape);
}

void append_pin(std::string& key, const SymbolPin& pin)
{
    append(key, double_bits(pin.position.x()));
    append(key, double_bits(pin.position.y()));
    append(key, static_cast<std::uint64_t>(pin.number.size()));
    key += pin.number;
    append(key, static_cast<std::uint64_t>(pin.name.size()));
    key += pin.name;
    append(key, static_cast<std::uint64_t>(pin.electrical_type));
    append(key, static_cast<std::uint64_t>(pin.orientation));
    append(key, double_bits(pin.length));
}

} // namespace

std::string symbol_content_key(const SymbolSection& section)
{
    std::string key;
    append(key, static_cast<std::uint64_t>(section.body.size()));
    for (const StyledShape& item : section.body) {
        append_shape(key, item.shape);
        append_style(key, item.style);
    }
    // 引脚也参与内容键：同一外形接不同引脚不能共用。
    append(key, static_cast<std::uint64_t>(section.pins.size()));
    for (const SymbolPin& pin : section.pins) {
        append_pin(key, pin);
    }
    return key;
}

SymbolRegistry::Ptr SymbolRegistry::intern(const SymbolSection& section)
{
    std::string key = symbol_content_key(section);
    if (const auto found = m_by_content.find(key); found != m_by_content.end()) {
        return found->second;
    }
    auto pointer = std::make_shared<const SymbolSection>(section);
    m_by_content.emplace(std::move(key), pointer);
    return pointer;
}

SymbolRegistry::Ptr SymbolRegistry::intern(std::string_view cache_key,
                                           const SymbolSection& section)
{
    const std::string key(cache_key);
    if (!key.empty()) {
        if (const auto found = m_by_key.find(key); found != m_by_key.end()) {
            return found->second;
        }
    }
    auto pointer = intern(section);
    if (!key.empty()) {
        m_by_key.emplace(key, pointer);
    }
    return pointer;
}

SymbolRegistry::Ptr SymbolRegistry::find(std::string_view cache_key) const
{
    const auto found = m_by_key.find(std::string(cache_key));
    return found == m_by_key.end() ? nullptr : found->second;
}

void SymbolRegistry::clear()
{
    m_by_content.clear();
    m_by_key.clear();
}

} // namespace eda::core
