#include "schematic_grid.h"

#include <algorithm>
#include <cmath>
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>

void SCHEMATIC_GRID::draw(const eda::core::Rect2& viewport, double scale, double grid_size_mm,
                          bool visible) const
{
    if (!visible || grid_size_mm <= 0.0 || scale <= 0.0) {
        return;
    }

    // 网格点与吸附网格对齐：间距按网格的整数倍放大，直到屏幕间距足够大。
    constexpr double kMinPixelSpacing = 10.0;
    double step = grid_size_mm;
    while (step * scale < kMinPixelSpacing) {
        step *= 2.0;
    }

    const double left = std::floor(viewport.min().x() / step) * step;
    const double right = viewport.max().x();
    const double bottom = std::floor(viewport.min().y() / step) * step;
    const double top = viewport.max().y();
    if ((right - left) / step > 2000.0 || (top - bottom) / step > 2000.0) {
        return;
    }

    glPushAttrib(GL_ENABLE_BIT | GL_POINT_BIT | GL_CURRENT_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glPointSize(2.0f);
    // 中性偏冷的蓝灰且不透明：与纸张底色协调，避免与浅色背景混合后发白。
    glColor4f(0.60f, 0.66f, 0.72f, 1.0f);
    glBegin(GL_POINTS);
    for (double x = left; x <= right; x += step) {
        for (double y = bottom; y <= top; y += step) {
            glVertex2d(x, y);
        }
    }
    glEnd();
    glPopAttrib();
}
