#ifndef SCHEMATIC_GRID_H
#define SCHEMATIC_GRID_H

#include "core/geometry.h"

class SCHEMATIC_GRID {
public:
    void draw(const eda::core::Rect2& viewport, double scale) const;
};

#endif
