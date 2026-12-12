#include "canvas.h"

#include "component_library.h"
#include "editor_controller.h"
#include "interactions/base_action.h"
#include "interactions/snap.h"
#include "tool_manager.h"
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <type_traits>

CANVAS_SHOW::CANVAS_SHOW(EditorController& editor, ToolController& tools, QWidget* parent)
    : QOpenGLWidget(parent)
    , m_editor(editor)
    , m_tools(tools)
{
    setObjectName("canvas");
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);
    connect(&m_editor, &EditorController::document_changed, this, [this] { update(); });
    connect(&m_editor, &EditorController::selection_changed, this, [this] { update(); });
    connect(&m_tools, &ToolController::update_requested, this, [this] { update(); });
}

void CANVAS_SHOW::initializeGL()
{
    initializeOpenGLFunctions();
    m_renderer.initialize();
    glClearColor(0.94f, 0.95f, 0.97f, 1.0f);
}

void CANVAS_SHOW::paintGL()
{
    // 每帧重设清屏色：QPainter 叠加绘制（draw_annotations / draw_snap_highlight）
    // 会改写 glClearColor 等全局 GL 状态；若只在 initializeGL 设一次，下一帧
    // glClear 会用残留颜色，曾导致画布 resize 后整面变黑。
    glClearColor(0.94f, 0.95f, 0.97f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    const auto matrix = m_view.view_matrix();
    m_renderer.begin_frame(matrix);
    const SNAP_SETTINGS& snap = m_tools.snap_settings();
    m_grid.draw(viewport_rect(), m_view.scale(), snap.grid_size_mm, snap.grid_visible);
    BASE_ACTION* action = m_tools.current_action();
    const std::vector<eda::core::ObjectId> hidden =
        action ? action->hidden_ids() : std::vector<eda::core::ObjectId>{};
    m_renderer.render_scene(m_editor.document(), m_editor.scene(), m_editor.selection(),
                            viewport_rect(), hidden);
    if (action) {
        for (const auto& preview : action->preview()) {
            m_renderer.draw_shape(preview.data, preview.style);
        }
    }
    m_renderer.end_frame();
    draw_annotations(hidden);
    draw_snap_highlight();
}

void CANVAS_SHOW::draw_annotations(const std::vector<eda::core::ObjectId>& hidden)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QColor selected_color(0x00, 0xA6, 0xA6);

    const auto anchor_of = [this](const eda::core::Point2& world) {
        const eda::core::Point2 screen = m_view.world_to_screen(world);
        // OpenGL 视口 y 向上，QPainter 的 y 向下，这里做一次翻转。
        return QPointF(screen.x(), static_cast<double>(height()) - screen.y());
    };
    // 注解文字的默认世界字高（mm），随视图缩放换算为像素字号。
    constexpr double kComponentTextHeightMm = 1.8;
    constexpr double kPinTextHeightMm = 1.2;
    constexpr double kLabelTextHeightMm = 1.5;

    const auto world_font = [this, &painter](double height_mm) {
        QFont font = painter.font();
        font.setPixelSize(
            std::max(1, static_cast<int>(std::lround(height_mm * m_view.scale()))));
        return font;
    };
    // 旧版固定像素偏移按默认缩放 5 px/mm 定义，这里统一换算到当前缩放。
    const double pixel_scale = m_view.scale() / 5.0;
    const auto px = [pixel_scale](double value) { return value * pixel_scale; };
    // 以给定点为水平中心绘制文本（基线对齐），用于器件位号/值。
    const auto draw_centered = [&painter](const QPointF& anchor, const QString& text) {
        const QFontMetricsF metrics(painter.font());
        painter.drawText(QPointF(anchor.x() - metrics.horizontalAdvance(text) * 0.5, anchor.y()),
                         text);
    };

    // 统一绘制一个实体的文字部分；selected 仅文档对象可能为真。
    const auto draw_entity = [this, &painter, &anchor_of, &world_font, &px, &draw_centered,
                              &selected_color](const eda::core::Entity& entity,
                                               const eda::core::Style& style, bool selected) {
        std::visit(
            [&](const auto& value) {
                using T = std::decay_t<decltype(value)>;
                if constexpr (std::is_same_v<T, eda::core::Component>) {
                    // 位号画在本体上方、值画在下方；文字保持水平，不随器件旋转。
                    eda::core::Rect2 bounds;
                    bool has_bounds = false;
                    for (const eda::core::Shape& shape : value.body) {
                        const eda::core::Rect2 shape_bounds = eda::core::transformed_bounds(
                            shape, value.position, value.rotation, value.mirrored);
                        if (shape_bounds.isEmpty()) {
                            continue;
                        }
                        if (!has_bounds) {
                            bounds = shape_bounds;
                            has_bounds = true;
                        } else {
                            bounds.extend(shape_bounds);
                        }
                    }
                    if (!has_bounds) {
                        bounds = eda::core::Rect2(value.position - eda::core::Vector2(2.0, 1.0),
                                                  value.position + eda::core::Vector2(2.0, 1.0));
                    }
                    painter.setFont(world_font(kComponentTextHeightMm));
                    if (!value.reference.empty()) {
                        painter.setPen(selected ? selected_color : QColor(0x24, 0x36, 0x4B));
                        QPointF anchor = anchor_of(
                            eda::core::Point2(bounds.center().x(), bounds.max().y()));
                        anchor.ry() -= 1.2 * m_view.scale();
                        draw_centered(anchor, QString::fromStdString(value.reference));
                    }
                    if (!value.value.empty()) {
                        painter.setPen(selected ? selected_color : QColor(0x4A, 0x4A, 0x4A));
                        QPointF anchor = anchor_of(
                            eda::core::Point2(bounds.center().x(), bounds.min().y()));
                        // 值画在本体下方：基线预留字高，避免与本体相贴。
                        const QFontMetricsF metrics(painter.font());
                        anchor.ry() += 1.2 * m_view.scale() + metrics.ascent();
                        draw_centered(anchor, QString::fromStdString(value.value));
                    }
                } else if constexpr (std::is_same_v<T, eda::core::Pin>) {
                    // 引脚编号靠近连接端点，引脚名贴近本体一侧。
                    painter.setFont(world_font(kPinTextHeightMm));
                    painter.setPen(selected ? selected_color : QColor(0x5A, 0x5A, 0x5A));
                    const eda::core::Vector2 direction =
                        eda::core::orientation_direction(value.orientation);
                    const eda::core::Point2 body_end =
                        value.position + direction * value.length;
                    if (!value.number.empty()) {
                        const eda::core::Point2 middle = (value.position + body_end) * 0.5;
                        painter.drawText(anchor_of(middle) + QPointF(px(4.0), -px(4.0)),
                                         QString::fromStdString(value.number));
                    }
                    if (!value.name.empty()) {
                        const QString name = QString::fromStdString(value.name);
                        const QFontMetricsF metrics(painter.font());
                        const double text_width = metrics.horizontalAdvance(name);
                        const QPointF inside = anchor_of(body_end + direction * 0.8);
                        if (direction.x() > 0.5) {
                            painter.drawText(inside + QPointF(px(4.0), px(3.0)), name);
                        } else if (direction.x() < -0.5) {
                            painter.drawText(inside + QPointF(-px(4.0) - text_width, px(3.0)),
                                             name);
                        } else if (direction.y() > 0.0) {
                            painter.drawText(inside + QPointF(-text_width * 0.5, -px(4.0)),
                                             name);
                        } else {
                            painter.drawText(inside + QPointF(-text_width * 0.5, px(12.0)),
                                             name);
                        }
                    }
                } else if constexpr (std::is_same_v<T, eda::core::NetLabel>) {
                    painter.setFont(world_font(kLabelTextHeightMm));
                    painter.setPen(selected ? selected_color : QColor(0x1E, 0x6F, 0x5C));
                    painter.save();
                    painter.translate(anchor_of(value.position));
                    painter.rotate(-value.rotation);
                    painter.drawText(QPointF(px(8.0), -px(4.0)),
                                     QString::fromStdString(value.text));
                    painter.restore();
                } else if constexpr (std::is_same_v<T, eda::core::Port>) {
                    painter.setFont(world_font(kLabelTextHeightMm));
                    painter.setPen(selected ? selected_color : QColor(0xB3, 0x5C, 0x00));
                    painter.save();
                    painter.translate(anchor_of(value.position));
                    painter.rotate(-value.rotation);
                    painter.drawText(QPointF(px(12.0), -px(6.0)),
                                     QString::fromStdString(value.name));
                    painter.restore();
                } else if constexpr (std::is_same_v<T, eda::core::SheetSymbol>) {
                    // 实例名画在符号内部左上角，子图纸路径作为副标题。
                    painter.setFont(world_font(kComponentTextHeightMm));
                    painter.setPen(selected ? selected_color : QColor(0x1F, 0x4E, 0x79));
                    const QString title = QString::fromStdString(
                        value.name.empty() ? value.sheet_path : value.name);
                    painter.drawText(anchor_of(value.position) + QPointF(px(6.0), px(18.0)),
                                     title);
                } else if constexpr (std::is_same_v<T, eda::core::SheetEntry>) {
                    // 入口名画在符号内侧、连接点旁边。
                    painter.setFont(world_font(kPinTextHeightMm));
                    painter.setPen(selected ? selected_color : QColor(0x1F, 0x4E, 0x79));
                    const eda::core::Vector2 inward =
                        eda::core::orientation_direction(value.orientation);
                    const eda::core::Point2 label_point = value.position + inward * 1.6;
                    const QString name = QString::fromStdString(value.name);
                    const QFontMetricsF metrics(painter.font());
                    double offset_x = 2.0;
                    if (inward.x() < -0.5) {
                        offset_x = -metrics.horizontalAdvance(name) - 2.0;
                    }
                    painter.drawText(anchor_of(label_point) + QPointF(px(offset_x), -px(2.0)),
                                     name);
                } else if constexpr (std::is_same_v<T, eda::core::Bus>) {
                    if (value.name.empty()) {
                        return;
                    }
                    painter.setFont(world_font(kLabelTextHeightMm));
                    painter.setPen(selected ? selected_color : QColor(0x8E, 0x44, 0xAD));
                    const eda::core::Point2 middle = (value.start + value.end) * 0.5;
                    painter.drawText(anchor_of(middle) + QPointF(px(6.0), -px(6.0)),
                                     QString::fromStdString(value.name));
                } else if constexpr (std::is_same_v<T, eda::core::Text>) {
                    // 字号按字高（mm）与视图缩放换算为像素；position 是首行基线锚点。
                    QFont font = world_font(value.height);
                    font.setBold(value.bold);
                    font.setItalic(value.italic);
                    painter.setFont(font);
                    painter.setPen(selected ? selected_color : QColor::fromRgba(style.stroke_color));
                    painter.save();
                    painter.translate(anchor_of(value.position));
                    painter.rotate(-value.rotation);
                    const QStringList lines =
                        QString::fromStdString(value.text).split(QLatin1Char('\n'));
                    const QFontMetricsF metrics(font);
                    const double line_spacing = 1.2 * value.height * m_view.scale();
                    for (int index = 0; index < lines.size(); ++index) {
                        const double line_width = metrics.horizontalAdvance(lines[index]);
                        double x = 0.0;
                        if (value.alignment == eda::core::TextAlignment::Center) {
                            x = -line_width * 0.5;
                        } else if (value.alignment == eda::core::TextAlignment::Right) {
                            x = -line_width;
                        }
                        painter.drawText(QPointF(x, index * line_spacing), lines[index]);
                    }
                    painter.restore();
                }
            },
            entity);
    };

    std::vector<const eda::core::Object*> ordered;
    ordered.reserve(m_editor.document().size());
    for (const auto& [id, object] : m_editor.document().objects()) {
        (void)id;
        ordered.push_back(&object);
    }
    std::sort(ordered.begin(), ordered.end(), [](const auto* first, const auto* second) {
        return eda::core::z_order_less(*first, *second);
    });
    for (const auto* object : ordered) {
        if (!object->visible ||
            std::find(hidden.begin(), hidden.end(), object->id) != hidden.end()) {
            continue;
        }
        // 器件隐藏时其引脚文字也不再绘制。
        if (const auto* pin = std::get_if<eda::core::Pin>(&object->entity)) {
            const auto* parent = m_editor.document().find(pin->parent_id);
            if (parent != nullptr && !parent->visible) {
                continue;
            }
        }
        draw_entity(object->entity, object->style, m_editor.selection().contains(object->id));
    }
    // 工具预览中的文字同样叠加显示（放置/拖动时可见）。
    if (BASE_ACTION* action = m_tools.current_action()) {
        for (const auto& preview : action->preview()) {
            draw_entity(preview.data, preview.style, false);
        }
    }
}

void CANVAS_SHOW::update_snap_highlight(const QPoint& pos, Qt::KeyboardModifiers modifiers)
{
    m_snap_pin_point.reset();
    BASE_ACTION* action = m_tools.current_action();
    const SNAP_SETTINGS& settings = m_tools.snap_settings();
    if (action != nullptr && action->pin_snap_highlight() && settings.snap_enabled &&
        settings.snap_to_pins && !modifiers.testFlag(Qt::AltModifier)) {
        const double radius = settings.pin_radius_ratio * settings.grid_size_mm;
        m_snap_pin_point = wire_snap::pin_point(m_editor.document(), world_point(pos), radius);
    }
    update();
}

void CANVAS_SHOW::draw_snap_highlight()
{
    if (!m_snap_pin_point) {
        return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const eda::core::Point2 screen = m_view.world_to_screen(*m_snap_pin_point);
    // 与网络标签一致：QPainter 的 y 轴向下，需要翻转。
    const QPointF center(screen.x(), static_cast<double>(height()) - screen.y());
    painter.setPen(QPen(QColor(0xF2, 0x9D, 0x00), 2.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(center, 7.0, 7.0);
}

void CANVAS_SHOW::resizeGL(int width, int height)
{
    glViewport(0, 0, width, height);
    m_renderer.set_window_size(width, height);
    if (!m_view_initialized && width > 0 && height > 0) {
        m_view.reset_view(width, height);
        m_view_initialized = true;
    }
    emit view_changed();
}

void CANVAS_SHOW::mousePressEvent(QMouseEvent* event)
{
    setFocus();
    if (event->button() == Qt::MiddleButton) {
        m_is_panning = true;
        m_last_mouse_pos = event->pos();
        m_snap_pin_point.reset();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (auto* action = m_tools.current_action()) {
        action->on_mouse_press(event->pos(), world_point(event->pos()), event->button(),
                               event->modifiers());
    }
}

void CANVAS_SHOW::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QOpenGLWidget::mouseDoubleClickEvent(event);
        return;
    }
    // 双击图纸符号下钻到子图纸：按命中点从上层到下层查找符号。
    const eda::core::Point2 point = world_point(event->pos());
    const eda::core::Object* best = nullptr;
    for (const auto& [id, object] : m_editor.document().objects()) {
        (void)id;
        if (!object.visible) {
            continue;
        }
        if (std::get_if<eda::core::SheetSymbol>(&object.entity) == nullptr) {
            continue;
        }
        if (!eda::core::hit_test(object, point, 0.0)) {
            continue;
        }
        if (best == nullptr || eda::core::z_order_less(*best, object)) {
            best = &object;
        }
    }
    if (best != nullptr) {
        const auto* symbol = std::get_if<eda::core::SheetSymbol>(&best->entity);
        if (symbol != nullptr && symbol->sheet_id != 0) {
            emit sheet_symbol_activated(static_cast<qulonglong>(symbol->sheet_id));
            event->accept();
            return;
        }
    }
    QOpenGLWidget::mouseDoubleClickEvent(event);
}

void CANVAS_SHOW::mouseMoveEvent(QMouseEvent* event)
{
    if (m_is_panning) {
        const QPoint delta = event->pos() - m_last_mouse_pos;
        m_view.pan({static_cast<double>(delta.x()), static_cast<double>(-delta.y())});
        m_last_mouse_pos = event->pos();
        m_snap_pin_point.reset();
        emit view_changed();
        update();
    } else if (auto* action = m_tools.current_action()) {
        action->on_mouse_move(event->pos(), world_point(event->pos()), event->modifiers());
        update_snap_highlight(event->pos(), event->modifiers());
    }
    const auto world = world_point(event->pos());
    emit coordinates_changed(world.x(), world.y());
}

void CANVAS_SHOW::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton && m_is_panning) {
        m_is_panning = false;
        unsetCursor();
        event->accept();
        return;
    }
    if (auto* action = m_tools.current_action()) {
        action->on_mouse_release(event->pos(), world_point(event->pos()), event->button(),
                                 event->modifiers());
    }
}

void CANVAS_SHOW::wheelEvent(QWheelEvent* event)
{
    const auto screen = screen_point(event->position().toPoint());
    if (event->angleDelta().y() > 0) {
        m_view.zoom_in(screen);
    } else if (event->angleDelta().y() < 0) {
        m_view.zoom_out(screen);
    }
    emit view_changed();
    update();
    event->accept();
}

void CANVAS_SHOW::keyPressEvent(QKeyEvent* event)
{
    if (auto* action = m_tools.current_action()) {
        action->on_key_press(*event);
    }
    if (!event->isAccepted()) {
        QOpenGLWidget::keyPressEvent(event);
    }
}

void CANVAS_SHOW::leaveEvent(QEvent* event)
{
    if (m_snap_pin_point) {
        m_snap_pin_point.reset();
        update();
    }
    QOpenGLWidget::leaveEvent(event);
}

namespace {

bool accepts_component_drag(const QMimeData* mime)
{
    const int index = component_index_from_mime(mime);
    return index >= 0 && index < static_cast<int>(component_templates().size());
}

} // namespace

void CANVAS_SHOW::dragEnterEvent(QDragEnterEvent* event)
{
    if (accepts_component_drag(event->mimeData())) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void CANVAS_SHOW::dragMoveEvent(QDragMoveEvent* event)
{
    if (accepts_component_drag(event->mimeData())) {
        event->acceptProposedAction();
    } else {
        event->ignore();
    }
}

void CANVAS_SHOW::dropEvent(QDropEvent* event)
{
    const int index = component_index_from_mime(event->mimeData());
    if (index < 0 || index >= static_cast<int>(component_templates().size())) {
        event->ignore();
        return;
    }
    setFocus();
    m_tools.place_component_at(index, world_point(event->position().toPoint()));
    event->acceptProposedAction();
}

void CANVAS_SHOW::zoom_in()
{
    m_view.zoom_in(screen_point(QPoint(width() / 2, height() / 2)));
    emit view_changed();
    update();
}

void CANVAS_SHOW::zoom_out()
{
    m_view.zoom_out(screen_point(QPoint(width() / 2, height() / 2)));
    emit view_changed();
    update();
}

void CANVAS_SHOW::reset_view()
{
    m_view.reset_view(width(), height());
    m_view_initialized = true;
    emit view_changed();
    update();
}

void CANVAS_SHOW::center_on(const eda::core::Rect2& rect)
{
    if (rect.isEmpty()) {
        return;
    }
    m_view.center_world(rect.center(), width(), height());
    emit view_changed();
    update();
}

eda::core::Point2 CANVAS_SHOW::screen_point(const QPoint& point) const
{
    return {static_cast<double>(point.x()), static_cast<double>(height() - point.y())};
}

eda::core::Point2 CANVAS_SHOW::world_point(const QPoint& point) const
{
    return m_view.screen_to_world(screen_point(point));
}

eda::core::Rect2 CANVAS_SHOW::viewport_rect() const
{
    return eda::core::make_rect(world_point({0, 0}), world_point({width(), height()}));
}

VIEWPORT_STATE_DATA CANVAS_SHOW::viewport_state() const
{
    VIEWPORT_STATE_DATA state;
    state.canvasSize = {width() / m_view.scale(), height() / m_view.scale()};
    state.scaleFactor = m_view.scale();
    state.translateVec = m_view.offset();
    state.centerPoint = world_point({width() / 2, height() / 2});
    state.viewMatrix = m_view.view_matrix();
    state.viewPort = viewport_rect();
    return state;
}
