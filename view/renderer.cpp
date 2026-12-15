#include "renderer.h"
#include "stroke_mesh.h"

#include <QColor>
#include <algorithm>
#include <cmath>
#include <type_traits>

void RENDERER::initialize()
{
    if (m_initialized) {
        return;
    }
    initializeOpenGLFunctions();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_POINT_SMOOTH);
    m_initialized = true;
}

void RENDERER::set_window_size(int width, int height)
{
    m_screen_size = eda::core::Point2(width, height);
}

void RENDERER::begin_frame(const Eigen::Matrix3d& view_matrix)
{
    if (!m_initialized) {
        return;
    }
    m_scale = std::abs(view_matrix(0, 0));
    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, m_screen_size.x(), 0.0, m_screen_size.y(), -1.0, 1.0);

    const GLdouble matrix[16] = {
        view_matrix(0, 0), view_matrix(1, 0), 0.0, view_matrix(2, 0),
        view_matrix(0, 1), view_matrix(1, 1), 0.0, view_matrix(2, 1),
        0.0,               0.0,               1.0, 0.0,
        view_matrix(0, 2), view_matrix(1, 2), 0.0, view_matrix(2, 2)
    };
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadMatrixd(matrix);
}

void RENDERER::end_frame()
{
    if (!m_initialized) {
        return;
    }
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glPopAttrib();
}

void RENDERER::fill_rect(const eda::core::Rect2& rect, std::uint32_t rgba)
{
    if (rect.isEmpty()) {
        return;
    }
    set_color(rgba);
    const auto& min = rect.min();
    const auto& max = rect.max();
    glBegin(GL_QUADS);
    glVertex2d(min.x(), min.y());
    glVertex2d(max.x(), min.y());
    glVertex2d(max.x(), max.y());
    glVertex2d(min.x(), max.y());
    glEnd();
}

void RENDERER::draw_page_background(const eda::core::Rect2& page, double margin_mm,
                                    const eda::core::Rect2& title_block)
{
    if (!m_initialized || page.isEmpty()) {
        return;
    }
    // 纸张投影：向右下方偏移，给页面一个轻微浮起的层次感。
    const eda::core::Vector2 shadow_offset(1.5, -1.5);
    fill_rect(eda::core::Rect2(page.min() + shadow_offset, page.max() + shadow_offset),
              0xFFD6DFE9);
    // 纸张本体。
    fill_rect(page, 0xFFFFFFFF);
    if (margin_mm > 0.0) {
        const double m = margin_mm;
        const double left = page.min().x();
        const double right = page.max().x();
        const double bottom = page.min().y();
        const double top = page.max().y();
        // 装订带（图框外侧）用浅蓝灰色，与图纸正文区分。
        fill_rect(eda::core::Rect2(eda::core::Point2(left, top - m),
                                   eda::core::Point2(right, top)),
                  0xFFEFF4F9);
        fill_rect(eda::core::Rect2(eda::core::Point2(left, bottom),
                                   eda::core::Point2(right, bottom + m)),
                  0xFFEFF4F9);
        fill_rect(eda::core::Rect2(eda::core::Point2(left, bottom + m),
                                   eda::core::Point2(left + m, top - m)),
                  0xFFEFF4F9);
        fill_rect(eda::core::Rect2(eda::core::Point2(right - m, bottom + m),
                                   eda::core::Point2(right, top - m)),
                  0xFFEFF4F9);
    }
    // 标题栏底色：极浅的蓝白，和正文纸张区分。
    fill_rect(title_block, 0xFFF6FAFD);
}

void RENDERER::render_scene(const eda::core::Document& document, const eda::core::Scene& scene,
                            const eda::core::Selection& selection,
                            const eda::core::Rect2& viewport,
                            const std::vector<eda::core::ObjectId>& hidden)
{
    if (!m_initialized) {
        return;
    }
    std::vector<eda::core::ObjectId> ordered = scene.query(viewport);
    std::sort(ordered.begin(), ordered.end(), [&document](eda::core::ObjectId first,
                                                          eda::core::ObjectId second) {
        const auto* lhs = document.find(first);
        const auto* rhs = document.find(second);
        if (lhs == nullptr || rhs == nullptr) {
            return first < second;
        }
        return eda::core::z_order_less(*lhs, *rhs);
    });
    for (const auto id : ordered) {
        if (!hidden.empty() &&
            std::find(hidden.begin(), hidden.end(), id) != hidden.end()) {
            continue;
        }
        const auto* object = document.find(id);
        if (!object || !object->visible) {
            continue;
        }
        // 器件隐藏时其引脚一并隐藏，即使引脚自身的可见标志仍为真。
        if (const auto* pin = std::get_if<eda::core::Pin>(&object->entity)) {
            const auto* parent = document.find(pin->parent_id);
            if (parent != nullptr && !parent->visible) {
                continue;
            }
        }
        draw_shape(object->entity, object->style, selection.contains(id));
    }
}

void RENDERER::draw_shape(const eda::core::Entity& entity, const eda::core::Style& style,
                          bool selected)
{
    if (!m_initialized) {
        return;
    }
    const auto stroke = selected ? 0xFF00A6A6 : style.stroke_color;
    std::visit([this, &style, stroke, selected](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, eda::core::Line>) {
            set_color(stroke);
            stroke_segment(value.start, value.end, style.line_width, 1.0);
        } else if constexpr (std::is_same_v<T, eda::core::Rectangle>) {
            const auto rect = eda::core::make_rect(value.position, value.position + value.size);
            const auto& min = rect.min();
            const auto& max = rect.max();
            if (style.fill_color >> 24) {
                set_color(style.fill_color);
                glBegin(GL_QUADS);
                glVertex2d(min.x(), min.y());
                glVertex2d(max.x(), min.y());
                glVertex2d(max.x(), max.y());
                glVertex2d(min.x(), max.y());
                glEnd();
            }
            if (stroke >> 24) {
                set_color(stroke);
                const std::vector<eda::core::Point2> corners = {
                    min,
                    eda::core::Point2(max.x(), min.y()),
                    max,
                    eda::core::Point2(min.x(), max.y()),
                };
                stroke_polyline(corners, true, style.line_width, 1.0);
            }
        } else if constexpr (std::is_same_v<T, eda::core::Point>) {
            set_color(stroke);
            glPointSize(std::max(5.0f, static_cast<float>(style.line_width * m_scale + 4.0)));
            glBegin(GL_POINTS);
            glVertex2d(value.position.x(), value.position.y());
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::Circle>) {
            draw_polyline(eda::core::sample_arc(value.center, value.radius, 0.0, 360.0, 64), true,
                          style, stroke);
        } else if constexpr (std::is_same_v<T, eda::core::Arc>) {
            draw_polyline(eda::core::sample_arc(value.center, value.radius, value.start_angle,
                                                value.end_angle, 48),
                          false, style, stroke);
        } else if constexpr (std::is_same_v<T, eda::core::Polyline>) {
            draw_polyline(value.points, value.closed, style, stroke);
        } else if constexpr (std::is_same_v<T, eda::core::Spline>) {
            draw_polyline(eda::core::sample_spline(value.points), false, style, stroke);
        } else if constexpr (std::is_same_v<T, eda::core::Component>) {
            draw_component(value, style, stroke, selected);
        } else if constexpr (std::is_same_v<T, eda::core::Pin>) {
            draw_pin(value, style, stroke);
        } else if constexpr (std::is_same_v<T, eda::core::Wire>) {
            set_color(stroke);
            stroke_segment(value.start, value.end, style.line_width, 1.5);
        } else if constexpr (std::is_same_v<T, eda::core::NetLabel>) {
            // 网络标签基准点：小菱形 + 引线；文字由画布用 QPainter 叠加绘制。
            constexpr double kSize = 0.45;
            set_color(stroke);
            const std::vector<eda::core::Point2> diamond = {
                eda::core::Point2(value.position.x(), value.position.y() - kSize),
                eda::core::Point2(value.position.x() + kSize, value.position.y()),
                eda::core::Point2(value.position.x(), value.position.y() + kSize),
                eda::core::Point2(value.position.x() - kSize, value.position.y()),
            };
            stroke_polyline(diamond, true, style.line_width, 1.0);
            stroke_segment(eda::core::Point2(value.position.x() + kSize, value.position.y()),
                           eda::core::Point2(value.position.x() + 1.6, value.position.y()),
                           style.line_width, 1.0);
        } else if constexpr (std::is_same_v<T, eda::core::Port>) {
            // 端口：五边形符号（矩形 + 箭头），position 为连接锚点，随 rotation 旋转；
            // 端口名由画布用 QPainter 叠加绘制。
            constexpr double kPi = 3.14159265358979323846;
            const double radians = value.rotation * kPi / 180.0;
            const eda::core::Vector2 along(std::cos(radians), std::sin(radians));
            const eda::core::Vector2 up(-std::sin(radians), std::cos(radians));
            const auto corner = [&value, &along, &up](double x, double y) {
                return eda::core::Point2(value.position + x * along + y * up);
            };
            set_color(stroke);
            const std::vector<eda::core::Point2> outline = {
                corner(0.0, -1.0), corner(2.4, -1.0), corner(3.2, 0.0),
                corner(2.4, 1.0),  corner(0.0, 1.0),
            };
            stroke_polyline(outline, true, style.line_width, 1.0);
        } else if constexpr (std::is_same_v<T, eda::core::SheetSymbol>) {
            // 图纸符号：粗边框矩形 + 右上角折角，名称由画布用 QPainter 叠加绘制。
            const auto rect = eda::core::make_rect(value.position,
                                                   value.position + value.size);
            const auto& min = rect.min();
            const auto& max = rect.max();
            constexpr double kFold = 4.0;
            const double width = style.line_width * 1.5;
            set_color(stroke);
            const std::vector<eda::core::Point2> outline = {
                min,
                eda::core::Point2(max.x(), min.y()),
                max,
                eda::core::Point2(min.x(), max.y()),
            };
            stroke_polyline(outline, true, width, 2.0);
            stroke_segment(eda::core::Point2(max.x() - kFold, max.y()),
                           eda::core::Point2(max.x(), max.y() - kFold), width, 2.0);
        } else if constexpr (std::is_same_v<T, eda::core::SheetEntry>) {
            // 图纸入口：边框上的小方口 + 指向符号内部的短线；名称由画布叠加绘制。
            constexpr double kSize = 1.0;
            const eda::core::Vector2 inward =
                eda::core::orientation_direction(value.orientation);
            const eda::core::Vector2 tangent(-inward.y(), inward.x());
            const auto corner = [&value, &inward, &tangent](double along, double normal) {
                return eda::core::Point2(value.position + along * inward + normal * tangent);
            };
            set_color(stroke);
            const std::vector<eda::core::Point2> outline = {
                corner(0.0, -0.8),
                corner(kSize, -0.8),
                corner(kSize, 0.8),
                corner(0.0, 0.8),
            };
            stroke_polyline(outline, true, style.line_width, 1.0);
            stroke_segment(value.position, value.position - inward * 2.0, style.line_width, 1.0);
        } else if constexpr (std::is_same_v<T, eda::core::Bus>) {
            // 总线：加粗线段；名称由画布用 QPainter 叠加绘制。
            set_color(stroke);
            stroke_segment(value.start, value.end, style.line_width * 1.5, 2.5);
        } else if constexpr (std::is_same_v<T, eda::core::BusEntry>) {
            // 总线入口：总线侧到导线侧的细斜线，不在两端短接网络。
            set_color(stroke);
            stroke_segment(value.start, value.end, style.line_width, 1.5);
        } else if constexpr (std::is_same_v<T, eda::core::NoConnect>) {
            // 空脚标记：以引脚为中心的 X 形叉号。
            constexpr double kSize = 0.6;
            set_color(stroke);
            stroke_segment(
                eda::core::Point2(value.position.x() - kSize, value.position.y() - kSize),
                eda::core::Point2(value.position.x() + kSize, value.position.y() + kSize),
                style.line_width, 1.8);
            stroke_segment(
                eda::core::Point2(value.position.x() - kSize, value.position.y() + kSize),
                eda::core::Point2(value.position.x() + kSize, value.position.y() - kSize),
                style.line_width, 1.8);
        } else if constexpr (std::is_same_v<T, eda::core::Text>) {
            // 文字：仅绘制基线左端的小十字基准标记，文本由画布用 QPainter 叠加绘制。
            constexpr double kSize = 0.3;
            set_color(stroke);
            stroke_segment(eda::core::Point2(value.position.x() - kSize, value.position.y()),
                           eda::core::Point2(value.position.x() + kSize, value.position.y()),
                           style.line_width, 1.0);
            stroke_segment(eda::core::Point2(value.position.x(), value.position.y() - kSize),
                           eda::core::Point2(value.position.x(), value.position.y() + kSize),
                           style.line_width, 1.0);
        } else if constexpr (std::is_same_v<T, eda::core::Junction>) {
            // 实心圆点：按世界半径绘制，随缩放变化。
            constexpr int kSegments = 16;
            constexpr double kRadius = 0.5;
            constexpr double kPi = 3.14159265358979323846;
            set_color(stroke);
            glBegin(GL_TRIANGLE_FAN);
            glVertex2d(value.position.x(), value.position.y());
            for (int index = 0; index <= kSegments; ++index) {
                const double angle = 2.0 * kPi * index / kSegments;
                glVertex2d(value.position.x() + kRadius * std::cos(angle),
                           value.position.y() + kRadius * std::sin(angle));
            }
            glEnd();
        }
    }, entity);
}

void RENDERER::draw_polyline(const std::vector<eda::core::Point2>& points, bool closed,
                             const eda::core::Style& style, std::uint32_t stroke)
{
    if (points.size() < 2 || (stroke >> 24) == 0) {
        return;
    }
    set_color(stroke);
    stroke_polyline(points, closed, style.line_width, 1.0);
}

void RENDERER::stroke_polyline(const std::vector<eda::core::Point2>& points, bool closed,
                               double width_mm, double min_pixels)
{
    if (!m_initialized || points.size() < 2) {
        return;
    }
    // 线宽用世界单位展开成四边形：缩放越小线越细，但至少保留 min_pixels 像素，
    // 避免远视图里线条消失；宽度换算成世界宽度后再取大值。
    const double scale = std::max(m_scale, 1.0e-9);
    const double width = std::max(width_mm, min_pixels / scale);
    // 端帽只有在屏幕上足够宽时才可见，细线省掉圆头三角形的开销。
    const int round_segments = width * scale >= 1.8 ? 12 : 0;
    eda::view::build_stroke_mesh(points, closed, width * 0.5, 4.0, round_segments,
                                 m_stroke_scratch);
    if (m_stroke_scratch.empty()) {
        return;
    }
    // 顶点数组一次提交，避免 glVertex2d 逐点走状态机。
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_DOUBLE, static_cast<GLsizei>(sizeof(eda::core::Point2)),
                    m_stroke_scratch.data()->data());
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_stroke_scratch.size()));
    glDisableClientState(GL_VERTEX_ARRAY);
}

void RENDERER::stroke_segment(const eda::core::Point2& start, const eda::core::Point2& end,
                              double width_mm, double min_pixels)
{
    stroke_polyline({start, end}, false, width_mm, min_pixels);
}

void RENDERER::draw_component(const eda::core::Component& component,
                              const eda::core::Style& object_style,
                              std::uint32_t selected_stroke, bool selected)
{
    (void)object_style; // 逐图元样式已覆盖对象级样式。
    const auto world = [&component](const eda::core::Point2& local) -> eda::core::Point2 {
        return component.position +
               eda::core::transform_local(local, component.rotation, component.mirrored);
    };

    for (const eda::core::StyledShape& item : component.body_shapes()) {
        const eda::core::Style& style = item.style;
        const std::uint32_t stroke =
            selected ? selected_stroke : item.style.stroke_color;
        std::visit([this, &style, stroke, &world, &component](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, eda::core::Line>) {
                set_color(stroke);
                stroke_segment(world(value.start), world(value.end), style.line_width, 1.0);
            } else if constexpr (std::is_same_v<T, eda::core::Rectangle>) {
                const std::vector<eda::core::Point2> corners = {
                    world(value.position),
                    world(value.position + eda::core::Vector2(value.size.x(), 0.0)),
                    world(value.position + value.size),
                    world(value.position + eda::core::Vector2(0.0, value.size.y())),
                };
                if (style.fill_color >> 24) {
                    set_color(style.fill_color);
                    glBegin(GL_QUADS);
                    for (const auto& corner : corners) {
                        glVertex2d(corner.x(), corner.y());
                    }
                    glEnd();
                }
                if (stroke >> 24) {
                    set_color(stroke);
                    stroke_polyline(corners, true, style.line_width, 1.0);
                }
            } else if constexpr (std::is_same_v<T, eda::core::Circle>) {
                const auto center = world(value.center);
                draw_polyline(eda::core::sample_arc(center, value.radius, 0.0, 360.0, 64), true,
                              style, stroke);
            } else if constexpr (std::is_same_v<T, eda::core::Arc>) {
                const auto center = world(value.center);
                double start = value.start_angle;
                double end = value.end_angle;
                if (component.mirrored) {
                    start = 180.0 - value.end_angle;
                    end = 180.0 - value.start_angle;
                }
                start += component.rotation;
                end += component.rotation;
                draw_polyline(eda::core::sample_arc(center, value.radius, start, end, 48), false,
                              style, stroke);
            } else if constexpr (std::is_same_v<T, eda::core::Polyline>) {
                std::vector<eda::core::Point2> points;
                points.reserve(value.points.size());
                for (const auto& point : value.points) {
                    points.push_back(world(point));
                }
                draw_polyline(points, value.closed, style, stroke);
            } else if constexpr (std::is_same_v<T, eda::core::Spline>) {
                std::vector<eda::core::Point2> points;
                points.reserve(value.points.size());
                for (const auto& point : value.points) {
                    points.push_back(world(point));
                }
                draw_polyline(eda::core::sample_spline(points), false, style, stroke);
            } else {
                const auto position = world(value.position);
                set_color(stroke);
                glPointSize(std::max(5.0f, static_cast<float>(style.line_width * m_scale + 4.0)));
                glBegin(GL_POINTS);
                glVertex2d(position.x(), position.y());
                glEnd();
            }
        }, item.shape);
    }
}

void RENDERER::draw_pin(const eda::core::Pin& pin, const eda::core::Style& style,
                        std::uint32_t stroke)
{
    const eda::core::Vector2 direction =
        eda::core::orientation_direction(pin.orientation) * pin.length;

    set_color(stroke);
    stroke_segment(pin.position, pin.position + direction, style.line_width, 1.0);

    // 引脚端点是布线连接锚点，用实心圆点强调。
    glPointSize(std::max(5.0f, static_cast<float>(style.line_width * m_scale + 4.0)));
    glBegin(GL_POINTS);
    glVertex2d(pin.position.x(), pin.position.y());
    glEnd();
}

void RENDERER::set_color(std::uint32_t rgba)
{
    const QColor color = QColor::fromRgba(rgba);
    glColor4f(color.redF(), color.greenF(), color.blueF(), color.alphaF());
}
