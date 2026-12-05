#include "canvas.h"

#include "component_library.h"
#include "editor_controller.h"
#include "interactions/base_action.h"
#include "interactions/snap.h"
#include "tool_manager.h"
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>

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
    draw_net_labels();
    draw_snap_highlight();
}

void CANVAS_SHOW::draw_net_labels()
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QFont font = painter.font();
    font.setPointSizeF(9.0);
    painter.setFont(font);

    for (const auto& [id, object] : m_editor.document().objects()) {
        const auto* label = std::get_if<eda::core::NetLabel>(&object.entity);
        if (label == nullptr || !object.visible) {
            continue;
        }
        const eda::core::Point2 world = label->position;
        const eda::core::Point2 screen = m_view.world_to_screen(world);
        // OpenGL 视口 y 向上，QPainter 的 y 向下，这里做一次翻转。
        const QPointF anchor(screen.x(), static_cast<double>(height()) - screen.y());
        const bool selected = m_editor.selection().contains(id);
        painter.setPen(selected ? QColor(0x00, 0xA6, 0xA6) : QColor(0x1E, 0x6F, 0x5C));

        painter.save();
        painter.translate(anchor);
        painter.rotate(-label->rotation);
        painter.drawText(QPointF(8.0, -4.0), QString::fromStdString(label->text));
        painter.restore();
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
