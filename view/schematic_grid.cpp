#include "schematic_grid.h"

#include <algorithm>
#include <cmath>
#ifdef _WIN32
#include <windows.h>
#endif
#include <GL/gl.h>

void SCHEMATIC_GRID::draw(const eda::core::Rect2& viewport, double scale) const
{
    const double target_step = 40.0 / std::max(scale, 0.001);
    const double magnitude = std::pow(10.0, std::floor(std::log10(target_step)));
    const double normalized = target_step / magnitude;
    const double step = magnitude * (normalized < 2.0 ? 1.0 : (normalized < 5.0 ? 5.0 : 10.0));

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
    glColor4f(0.55f, 0.58f, 0.62f, 0.65f);
    glBegin(GL_POINTS);
    for (double x = left; x <= right; x += step) {
        for (double y = bottom; y <= top; y += step) {
            glVertex2d(x, y);
        }
    }
    glEnd();
    glPopAttrib();
}
