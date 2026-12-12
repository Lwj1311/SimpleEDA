#include "view_manager.h"

#include <Eigen/Geometry>
#include <algorithm>

namespace eda::graphics {

VIEW_MANAGER::VIEW_MANAGER() = default;

Eigen::Matrix3d VIEW_MANAGER::view_matrix() const
{
    Eigen::Transform<double, 2, Eigen::Affine> transform =
        Eigen::Translation2d(m_offset) * Eigen::Scaling(m_scale);
    return transform.matrix();
}

Eigen::Matrix3d VIEW_MANAGER::inverse_view_matrix() const
{
    return view_matrix().inverse();
}

core::Point2 VIEW_MANAGER::screen_to_world(const core::Point2& screen) const
{
    const Eigen::Vector3d result = inverse_view_matrix() * screen.homogeneous();
    return result.hnormalized();
}

core::Point2 VIEW_MANAGER::world_to_screen(const core::Point2& world) const
{
    const Eigen::Vector3d result = view_matrix() * world.homogeneous();
    return result.hnormalized();
}

void VIEW_MANAGER::pan(const core::Vector2& screen_delta)
{
    m_offset += screen_delta;
}

void VIEW_MANAGER::zoom_at(const core::Point2& screen, double factor)
{
    const double new_scale = std::clamp(m_scale * factor, m_min_scale, m_max_scale);
    const core::Point2 world = screen_to_world(screen);
    m_scale = new_scale;
    m_offset = screen - world * m_scale;
}

void VIEW_MANAGER::reset_view(int width, int height)
{
    m_scale = 5.0;
    m_offset = core::Point2(width * 0.5, height * 0.5);
}

void VIEW_MANAGER::fit_rect(const core::Rect2& rect, int width, int height, double padding)
{
    if (rect.isEmpty() || width <= 0 || height <= 0) {
        reset_view(width, height);
        return;
    }
    const double safe_padding = std::max(padding, 1.0);
    const double target_width = rect.sizes().x() * safe_padding;
    const double target_height = rect.sizes().y() * safe_padding;
    m_scale = std::clamp(std::min(width / target_width, height / target_height),
                         m_min_scale, m_max_scale);
    m_offset = core::Point2(width * 0.5, height * 0.5) - rect.center() * m_scale;
}

void VIEW_MANAGER::center_world(const core::Point2& world, int width, int height)
{
    m_offset = core::Point2(width * 0.5, height * 0.5) - world * m_scale;
}

} // namespace eda::graphics
