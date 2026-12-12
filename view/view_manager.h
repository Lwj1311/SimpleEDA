#ifndef VIEW_MANAGER_H
#define VIEW_MANAGER_H

#include "core/geometry.h"

namespace eda::graphics {

class VIEW_MANAGER {
public:
    VIEW_MANAGER();

    Eigen::Matrix3d view_matrix() const;
    Eigen::Matrix3d inverse_view_matrix() const;
    core::Point2 screen_to_world(const core::Point2& screen) const;
    core::Point2 world_to_screen(const core::Point2& world) const;

    void pan(const core::Vector2& screen_delta);
    void zoom_at(const core::Point2& screen, double factor);
    void zoom_in(const core::Point2& screen) { zoom_at(screen, 1.2); }
    void zoom_out(const core::Point2& screen) { zoom_at(screen, 1.0 / 1.2); }
    void reset_view(int width, int height);
    // 让指定世界矩形（留出 padding 边距）完整适配到视口。
    void fit_rect(const core::Rect2& rect, int width, int height, double padding = 1.08);
    // 保持当前缩放，把指定世界坐标移动到视口中心。
    void center_world(const core::Point2& world, int width, int height);

    double scale() const { return m_scale; }
    const core::Point2& offset() const { return m_offset; }

private:
    double m_scale = 5.0;
    core::Point2 m_offset = core::Point2::Zero();
    double m_min_scale = 0.1;
    double m_max_scale = 100.0;
};

} // namespace eda::graphics

#endif
