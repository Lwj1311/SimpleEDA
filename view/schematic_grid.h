#ifndef SCHEMATIC_GRID_H
#define SCHEMATIC_GRID_H

#include "core/geometry.h"

class SCHEMATIC_GRID {
public:
    // 按吸附网格绘制网格点：间距为 grid_size_mm 的整数倍，保证与吸附点对齐。
    void draw(const eda::core::Rect2& viewport, double scale, double grid_size_mm,
              bool visible) const;
};

#endif
