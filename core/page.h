#pragma once

#include "core/geometry.h"

#include <string_view>

namespace eda::core {

// 原理图图纸幅面（ISO A 系列）。画布按横向（宽 > 高）呈现，符合原理图习惯。
enum class PageSize {
    A0,
    A1,
    A2,
    A3,
    A4,
};

struct PageSettings {
    PageSize size = PageSize::A4;

    bool operator==(const PageSettings&) const = default;
};

struct PageExtent {
    double width_mm = 0.0;
    double height_mm = 0.0;
};

[[nodiscard]] inline PageExtent page_extent(PageSize size) noexcept
{
    switch (size) {
    case PageSize::A0:
        return {1189.0, 841.0};
    case PageSize::A1:
        return {841.0, 594.0};
    case PageSize::A2:
        return {594.0, 420.0};
    case PageSize::A3:
        return {420.0, 297.0};
    case PageSize::A4:
        return {297.0, 210.0};
    }
    return {297.0, 210.0};
}

[[nodiscard]] inline std::string_view page_size_name(PageSize size) noexcept
{
    switch (size) {
    case PageSize::A0:
        return "A0";
    case PageSize::A1:
        return "A1";
    case PageSize::A2:
        return "A2";
    case PageSize::A3:
        return "A3";
    case PageSize::A4:
        return "A4";
    }
    return "A4";
}

[[nodiscard]] inline bool page_size_from_name(std::string_view name, PageSize& out) noexcept
{
    for (const PageSize size : {PageSize::A0, PageSize::A1, PageSize::A2, PageSize::A3, PageSize::A4}) {
        if (page_size_name(size) == name) {
            out = size;
            return true;
        }
    }
    return false;
}

// 以世界原点为中心的图纸矩形（mm）：图框对称展开，旧图纸内容仍落在页面中部。
[[nodiscard]] inline Rect2 page_rect(const PageSettings& settings) noexcept
{
    const PageExtent extent = page_extent(settings.size);
    const Point2 half(extent.width_mm * 0.5, extent.height_mm * 0.5);
    return Rect2(-half, half);
}

// 图框尺寸约定（mm）。
inline constexpr double kPageFrameMarginMm = 10.0;      // 页边到内框的装订带宽度
inline constexpr double kPageTitleBlockWidthMm = 190.0;  // 标题栏最大宽度
inline constexpr double kPageTitleBlockHeightMm = 52.0;  // 标题栏最大高度
inline constexpr int kPageZoneColumns = 8;               // 横向分区数（1..8）
inline constexpr int kPageZoneRows = 4;                  // 纵向分区数（A..D）

} // namespace eda::core
