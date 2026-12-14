#include "renderer.h"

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
    glEnable(GL_LINE_SMOOTH);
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
            glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
            glBegin(GL_LINES);
            glVertex2d(value.start.x(), value.start.y());
            glVertex2d(value.end.x(), value.end.y());
            glEnd();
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
                glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
                glBegin(GL_LINE_LOOP);
                glVertex2d(min.x(), min.y());
                glVertex2d(max.x(), min.y());
                glVertex2d(max.x(), max.y());
                glVertex2d(min.x(), max.y());
                glEnd();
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
            glLineWidth(std::max(1.5f, static_cast<float>(style.line_width * m_scale)));
            glBegin(GL_LINES);
            glVertex2d(value.start.x(), value.start.y());
            glVertex2d(value.end.x(), value.end.y());
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::NetLabel>) {
            // 网络标签基准点：小菱形 + 引线；文字由画布用 QPainter 叠加绘制。
            constexpr double kSize = 0.45;
            set_color(stroke);
            glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
            glBegin(GL_LINE_LOOP);
            glVertex2d(value.position.x(), value.position.y() - kSize);
            glVertex2d(value.position.x() + kSize, value.position.y());
            glVertex2d(value.position.x(), value.position.y() + kSize);
            glVertex2d(value.position.x() - kSize, value.position.y());
            glEnd();
            glBegin(GL_LINES);
            glVertex2d(value.position.x() + kSize, value.position.y());
            glVertex2d(value.position.x() + 1.6, value.position.y());
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::Port>) {
            // 端口：五边形符号（矩形 + 箭头），position 为连接锚点，随 rotation 旋转；
            // 端口名由画布用 QPainter 叠加绘制。
            constexpr double kPi = 3.14159265358979323846;
            const double radians = value.rotation * kPi / 180.0;
            const eda::core::Vector2 along(std::cos(radians), std::sin(radians));
            const eda::core::Vector2 up(-std::sin(radians), std::cos(radians));
            const auto corner = [&value, &along, &up](double x, double y) {
                const eda::core::Point2 point = value.position + x * along + y * up;
                glVertex2d(point.x(), point.y());
            };
            set_color(stroke);
            glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
            glBegin(GL_LINE_LOOP);
            corner(0.0, -1.0);
            corner(2.4, -1.0);
            corner(3.2, 0.0);
            corner(2.4, 1.0);
            corner(0.0, 1.0);
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::SheetSymbol>) {
            // 图纸符号：粗边框矩形 + 右上角折角，名称由画布用 QPainter 叠加绘制。
            const auto rect = eda::core::make_rect(value.position,
                                                   value.position + value.size);
            const auto& min = rect.min();
            const auto& max = rect.max();
            constexpr double kFold = 4.0;
            set_color(stroke);
            glLineWidth(std::max(2.0f, static_cast<float>(style.line_width * m_scale * 1.5)));
            glBegin(GL_LINE_LOOP);
            glVertex2d(min.x(), min.y());
            glVertex2d(max.x(), min.y());
            glVertex2d(max.x(), max.y());
            glVertex2d(min.x(), max.y());
            glEnd();
            glBegin(GL_LINES);
            glVertex2d(max.x() - kFold, max.y());
            glVertex2d(max.x(), max.y() - kFold);
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::SheetEntry>) {
            // 图纸入口：边框上的小方口 + 指向符号内部的短线；名称由画布叠加绘制。
            constexpr double kSize = 1.0;
            const eda::core::Vector2 inward =
                eda::core::orientation_direction(value.orientation);
            const eda::core::Vector2 tangent(-inward.y(), inward.x());
            const auto corner = [&value, &inward, &tangent](double along, double normal) {
                const eda::core::Point2 point =
                    value.position + along * inward + normal * tangent;
                glVertex2d(point.x(), point.y());
            };
            set_color(stroke);
            glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
            glBegin(GL_LINE_LOOP);
            corner(0.0, -0.8);
            corner(kSize, -0.8);
            corner(kSize, 0.8);
            corner(0.0, 0.8);
            glEnd();
            glBegin(GL_LINES);
            glVertex2d(value.position.x(), value.position.y());
            glVertex2d(value.position.x() - inward.x() * 2.0,
                       value.position.y() - inward.y() * 2.0);
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::Bus>) {
            // 总线：加粗线段；名称由画布用 QPainter 叠加绘制。
            set_color(stroke);
            glLineWidth(std::max(2.5f, static_cast<float>(style.line_width * m_scale * 1.5)));
            glBegin(GL_LINES);
            glVertex2d(value.start.x(), value.start.y());
            glVertex2d(value.end.x(), value.end.y());
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::BusEntry>) {
            // 总线入口：总线侧到导线侧的细斜线，不在两端短接网络。
            set_color(stroke);
            glLineWidth(std::max(1.5f, static_cast<float>(style.line_width * m_scale)));
            glBegin(GL_LINES);
            glVertex2d(value.start.x(), value.start.y());
            glVertex2d(value.end.x(), value.end.y());
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::NoConnect>) {
            // 空脚标记：以引脚为中心的 X 形叉号。
            constexpr double kSize = 0.6;
            set_color(stroke);
            glLineWidth(std::max(1.8f, static_cast<float>(style.line_width * m_scale)));
            glBegin(GL_LINES);
            glVertex2d(value.position.x() - kSize, value.position.y() - kSize);
            glVertex2d(value.position.x() + kSize, value.position.y() + kSize);
            glVertex2d(value.position.x() - kSize, value.position.y() + kSize);
            glVertex2d(value.position.x() + kSize, value.position.y() - kSize);
            glEnd();
        } else if constexpr (std::is_same_v<T, eda::core::Text>) {
            // 文字：仅绘制基线左端的小十字基准标记，文本由画布用 QPainter 叠加绘制。
            constexpr double kSize = 0.3;
            set_color(stroke);
            glLineWidth(1.0f);
            glBegin(GL_LINES);
            glVertex2d(value.position.x() - kSize, value.position.y());
            glVertex2d(value.position.x() + kSize, value.position.y());
            glVertex2d(value.position.x(), value.position.y() - kSize);
            glVertex2d(value.position.x(), value.position.y() + kSize);
            glEnd();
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
    glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
    glBegin(closed ? GL_LINE_LOOP : GL_LINE_STRIP);
    for (const auto& point : points) {
        glVertex2d(point.x(), point.y());
    }
    glEnd();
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
                const auto start = world(value.start);
                const auto end = world(value.end);
                set_color(stroke);
                glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
                glBegin(GL_LINES);
                glVertex2d(start.x(), start.y());
                glVertex2d(end.x(), end.y());
                glEnd();
            } else if constexpr (std::is_same_v<T, eda::core::Rectangle>) {
                const eda::core::Point2 corners[4] = {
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
                    glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
                    glBegin(GL_LINE_LOOP);
                    for (const auto& corner : corners) {
                        glVertex2d(corner.x(), corner.y());
                    }
                    glEnd();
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
    glLineWidth(std::max(1.0f, static_cast<float>(style.line_width * m_scale)));
    glBegin(GL_LINES);
    glVertex2d(pin.position.x(), pin.position.y());
    glVertex2d(pin.position.x() + direction.x(), pin.position.y() + direction.y());
    glEnd();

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
