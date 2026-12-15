#include "canvas.h"

#include "component_library.h"
#include "editor_controller.h"
#include "interactions/base_action.h"
#include "interactions/snap.h"
#include "tool_manager.h"
#include <QDate>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QSurfaceFormat>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <type_traits>

namespace {

// 图框配色：参考商业 EDA 软件的冷调蓝灰方案，避免纯黑白的生硬感。
const QColor kFrameOuter(0x6F, 0x8D, 0xA9);    // 页边线
const QColor kFrameInner(0x27, 0x5A, 0x88);    // 内框主线
const QColor kFrameLine(0xA6, 0xB9, 0xCA);     // 分区刻度与标题栏分隔线
const QColor kFrameZone(0x4F, 0x71, 0x8F);     // 分区编号
const QColor kFrameText(0x1E, 0x3A, 0x55);     // 标题栏文字
const QColor kFrameMuted(0x5C, 0x76, 0x8E);    // 标题栏标签
const QColor kTitleAccent(0x2C, 0x65, 0x9A);   // 标题栏品牌色

// 图框几何：页边矩形、内框与右下角标题栏，绘制与底色填充共用。
struct PageFrameGeometry {
    eda::core::Rect2 outer;
    eda::core::Rect2 inner;
    eda::core::Rect2 title_block;
    bool valid = false;
};

PageFrameGeometry page_frame_geometry(eda::core::PageSize size)
{
    PageFrameGeometry geometry;
    const eda::core::PageExtent extent = eda::core::page_extent(size);
    if (extent.width_mm <= 0.0 || extent.height_mm <= 0.0) {
        return geometry;
    }
    const double half_width = extent.width_mm * 0.5;
    const double half_height = extent.height_mm * 0.5;
    const double margin = eda::core::kPageFrameMarginMm;
    geometry.outer = eda::core::Rect2(eda::core::Point2(-half_width, -half_height),
                                      eda::core::Point2(half_width, half_height));
    geometry.inner =
        eda::core::Rect2(eda::core::Point2(-half_width + margin, -half_height + margin),
                         eda::core::Point2(half_width - margin, half_height - margin));
    if (geometry.inner.isEmpty()) {
        return geometry;
    }
    const double inner_width = geometry.inner.sizes().x();
    // 标题栏宽度约占内框 44%，并限制在固定物理尺寸区间内，
    // 使不同幅面上的标题栏比例一致、不显得过宽或过窄。
    const double title_width =
        std::clamp(inner_width * 0.44, 120.0, eda::core::kPageTitleBlockWidthMm);
    const double title_height =
        std::clamp(title_width * 0.30, 30.0, eda::core::kPageTitleBlockHeightMm);
    geometry.title_block =
        eda::core::Rect2(eda::core::Point2(geometry.inner.max().x() - title_width,
                                           geometry.inner.min().y()),
                         eda::core::Point2(geometry.inner.max().x(),
                                           geometry.inner.min().y() + title_height));
    geometry.valid = true;
    return geometry;
}

} // namespace

CANVAS_SHOW::CANVAS_SHOW(EditorController& editor, ToolController& tools, QWidget* parent)
    : QOpenGLWidget(parent)
    , m_editor(editor)
    , m_tools(tools)
{
    setObjectName("canvas");
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAcceptDrops(true);
    // 图元描边已改为三角网格展开（GL_TRIANGLES），线宽不再依赖 glLineWidth；
    // 三角面的抗锯齿要靠多重采样，否则粗线边缘会出现阶梯。
    QSurfaceFormat surface = QSurfaceFormat::defaultFormat();
    if (surface.samples() < 4) {
        surface.setSamples(4);
        setFormat(surface);
    }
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
    const PageFrameGeometry frame = page_frame_geometry(m_editor.document().page().size);
    const bool sheet_mode = m_mode == CanvasMode::Sheet;
    const eda::core::Rect2 viewport = viewport_rect();
    m_renderer.begin_frame(matrix);
    if (sheet_mode && frame.valid) {
        m_renderer.draw_page_background(frame.outer, eda::core::kPageFrameMarginMm,
                                        frame.title_block);
    }
    const SNAP_SETTINGS& snap = m_tools.snap_settings();
    // 网格只铺在图纸正文范围内，与纸张底色配合，突出页面边界；符号模式铺满视口。
    const eda::core::Rect2 grid_area =
        sheet_mode && frame.valid ? viewport.intersection(frame.inner) : viewport;
    if (!grid_area.isEmpty()) {
        m_grid.draw(grid_area, m_view.scale(), snap.grid_size_mm, snap.grid_visible);
    }
    BASE_ACTION* action = m_tools.current_action();
    const std::vector<eda::core::ObjectId> hidden =
        action ? action->hidden_ids() : std::vector<eda::core::ObjectId>{};
    m_renderer.render_scene(m_editor.document(), m_editor.scene(), m_editor.selection(),
                            viewport, hidden);
    if (action) {
        for (const auto& preview : action->preview()) {
            m_renderer.draw_shape(preview.data, preview.style);
        }
    }
    m_renderer.end_frame();
    if (sheet_mode) {
        draw_page_frame();
    } else {
        draw_origin_marker();
    }
    draw_annotations(hidden);
    if (!sheet_mode) {
        draw_frame_entries();
    }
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
                    for (const eda::core::StyledShape& styled : value.body_shapes()) {
                        const eda::core::Rect2 shape_bounds = eda::core::transformed_bounds(
                            styled.shape, value.position, value.rotation, value.mirrored);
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
                        draw_centered(anchor, QString::fromStdString(eda::core::reference_label(value)));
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

void CANVAS_SHOW::draw_page_frame()
{
    const PageFrameGeometry frame = page_frame_geometry(m_editor.document().page().size);
    if (!frame.valid || width() <= 0 || height() <= 0) {
        return;
    }
    const eda::core::Rect2& outer = frame.outer;
    const eda::core::Rect2& inner = frame.inner;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);

    const auto to_point = [this](const eda::core::Point2& world) {
        const eda::core::Point2 screen = m_view.world_to_screen(world);
        return QPointF(screen.x(), static_cast<double>(height()) - screen.y());
    };
    const auto to_rect = [&to_point](const eda::core::Rect2& rect) {
        const QPointF first = to_point(rect.min());
        const QPointF second = to_point(rect.max());
        return QRectF(QPointF(first.x(), second.y()), QPointF(second.x(), first.y()));
    };
    const auto draw_rect = [&painter, &to_rect](const eda::core::Rect2& rect, const QPen& pen) {
        painter.setPen(pen);
        painter.drawRect(to_rect(rect));
    };
    const auto draw_line = [&painter, &to_point](const eda::core::Point2& first,
                                                 const eda::core::Point2& second,
                                                 const QPen& pen) {
        painter.setPen(pen);
        painter.drawLine(to_point(first), to_point(second));
    };
    const auto world_font = [this, &painter](double height_mm, bool bold) {
        QFont font = painter.font();
        font.setPixelSize(
            std::max(1, static_cast<int>(std::lround(height_mm * m_view.scale()))));
        font.setBold(bold);
        return font;
    };
    const auto world_text = [&painter, &to_rect, &world_font](
                                const eda::core::Rect2& cell, const QString& text,
                                double height_mm, Qt::Alignment alignment, const QColor& color,
                                bool bold = false) {
        const QRectF rect = to_rect(cell);
        const QFont font = world_font(height_mm, bold);
        painter.setFont(font);
        painter.setPen(color);
        const QFontMetricsF metrics(font);
        const QString elided =
            metrics.elidedText(text, Qt::ElideRight, std::max(rect.width() - 4.0, 1.0));
        painter.drawText(rect, static_cast<int>(alignment), elided);
    };

    const QPen outer_pen(kFrameOuter, 1.2);
    const QPen inner_pen(kFrameInner, 1.8);
    const QPen thin_pen(kFrameLine, 0.9);
    const QPen zone_pen(kFrameLine, 1.0);

    // 页边线、内框线与分区刻度。
    draw_rect(outer, outer_pen);
    draw_rect(inner, inner_pen);

    const double inner_width = inner.sizes().x();
    const double inner_height = inner.sizes().y();
    const double column_width = inner_width / eda::core::kPageZoneColumns;
    const double row_height = inner_height / eda::core::kPageZoneRows;
    for (int column = 0; column <= eda::core::kPageZoneColumns; ++column) {
        const double x = inner.min().x() + column * column_width;
        draw_line({x, inner.min().y()}, {x, outer.min().y()}, zone_pen);
        draw_line({x, inner.max().y()}, {x, outer.max().y()}, zone_pen);
    }
    for (int row = 0; row <= eda::core::kPageZoneRows; ++row) {
        const double y = inner.min().y() + row * row_height;
        draw_line({outer.min().x(), y}, {inner.min().x(), y}, zone_pen);
        draw_line({inner.max().x(), y}, {outer.max().x(), y}, zone_pen);
    }
    for (int column = 0; column < eda::core::kPageZoneColumns; ++column) {
        const double center_x = inner.min().x() + (column + 0.5) * column_width;
        const QString label = QString::number(column + 1);
        const eda::core::Rect2 bottom_cell(
            eda::core::Point2(center_x - column_width * 0.5, outer.min().y()),
            eda::core::Point2(center_x + column_width * 0.5, inner.min().y()));
        const eda::core::Rect2 top_cell(
            eda::core::Point2(center_x - column_width * 0.5, inner.max().y()),
            eda::core::Point2(center_x + column_width * 0.5, outer.max().y()));
        world_text(bottom_cell, label, 3.0, Qt::AlignCenter, kFrameZone);
        world_text(top_cell, label, 3.0, Qt::AlignCenter, kFrameZone);
    }
    for (int row = 0; row < eda::core::kPageZoneRows; ++row) {
        const double center_y = inner.min().y() + (row + 0.5) * row_height;
        const QString label = QString(QChar(static_cast<char16_t>(u'A' + row)));
        const eda::core::Rect2 left_cell(
            eda::core::Point2(outer.min().x(), center_y - row_height * 0.5),
            eda::core::Point2(inner.min().x(), center_y + row_height * 0.5));
        const eda::core::Rect2 right_cell(
            eda::core::Point2(inner.max().x(), center_y - row_height * 0.5),
            eda::core::Point2(outer.max().x(), center_y + row_height * 0.5));
        world_text(left_cell, label, 3.0, Qt::AlignCenter, kFrameZone);
        world_text(right_cell, label, 3.0, Qt::AlignCenter, kFrameZone);
    }

    // 右下角标题栏：两行信息 + 底部品牌条，按行高比例分配空间。
    const eda::core::Rect2& block = frame.title_block;
    const double left = block.min().x();
    const double right = block.max().x();
    const double bottom = block.min().y();
    const double top = block.max().y();
    const double title_width = block.sizes().x();
    const double title_height = block.sizes().y();
    // 品牌条约占 20%，剩余两行信息均分，避免三行等高显得呆板。
    const double brand_height = title_height * 0.20;
    const double info_height = title_height - brand_height;
    const double info_row = info_height * 0.5;
    const double info_bottom = bottom + brand_height;
    const double info_middle = info_bottom + info_row;
    const double split_x = left + title_width * 0.62;
    const double left_label_width = std::clamp(title_width * 0.16, 15.0, 22.0);
    const double right_section = right - split_x;
    const double right_label_width = std::clamp(right_section * 0.40, 14.0, 20.0);
    const double left_label_right = left + left_label_width;
    const double right_label_right = split_x + right_label_width;

    draw_rect(block, inner_pen);
    draw_line({left, info_bottom}, {right, info_bottom}, thin_pen);
    draw_line({left, info_middle}, {right, info_middle}, thin_pen);
    draw_line({split_x, info_bottom}, {split_x, top}, thin_pen);
    draw_line({left_label_right, info_bottom}, {left_label_right, top}, thin_pen);
    draw_line({right_label_right, info_bottom}, {right_label_right, top}, thin_pen);

    const auto cell_rect = [](double x0, double y0, double cell_width, double cell_height) {
        return eda::core::Rect2(eda::core::Point2(x0, y0),
                                eda::core::Point2(x0 + cell_width, y0 + cell_height));
    };
    const double middle_row_y = info_bottom;
    const double top_row_y = info_middle;
    // 文字随行高缩放，保证不同幅面上标题栏的视觉密度一致。
    const double label_text = std::clamp(info_row * 0.27, 2.2, 3.2);
    const double value_text = std::clamp(info_row * 0.36, 2.8, 4.2);
    const double brand_text = std::clamp(brand_height * 0.55, 2.8, 4.2);
    const QString title = m_page_title.isEmpty() ? tr("未命名图纸") : m_page_title;
    const QString size_name = QString::fromLatin1(
        eda::core::page_size_name(m_editor.document().page().size).data());

    // 品牌条：深蓝底色 + 白色字，作为标题栏的视觉重心。
    painter.fillRect(to_rect(cell_rect(left, bottom, title_width, brand_height)), kTitleAccent);

    world_text(cell_rect(left, top_row_y, left_label_width, info_row), tr("图名"), label_text,
               Qt::AlignCenter, kFrameMuted);
    world_text(cell_rect(left_label_right, top_row_y, split_x - left_label_right, info_row),
               title, value_text, Qt::AlignLeft | Qt::AlignVCenter, kFrameText);
    world_text(cell_rect(split_x, top_row_y, right_label_width, info_row), tr("图幅"), label_text,
               Qt::AlignCenter, kFrameMuted);
    world_text(cell_rect(right_label_right, top_row_y, right - right_label_right, info_row),
               size_name, value_text, Qt::AlignCenter, kFrameInner, true);

    world_text(cell_rect(left, middle_row_y, left_label_width, info_row), tr("比例"), label_text,
               Qt::AlignCenter, kFrameMuted);
    world_text(cell_rect(left_label_right, middle_row_y, split_x - left_label_right, info_row),
               QStringLiteral("1:1"), value_text, Qt::AlignLeft | Qt::AlignVCenter, kFrameText);
    world_text(cell_rect(split_x, middle_row_y, right_label_width, info_row), tr("日期"), label_text,
               Qt::AlignCenter, kFrameMuted);
    world_text(cell_rect(right_label_right, middle_row_y, right - right_label_right, info_row),
               QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")), value_text,
               Qt::AlignCenter, kFrameText);

    world_text(cell_rect(left, bottom, title_width, brand_height),
               QStringLiteral("SimpleEDA 原理图"), brand_text, Qt::AlignCenter, Qt::white, true);
}

void CANVAS_SHOW::resizeGL(int width, int height)
{
    glViewport(0, 0, width, height);
    m_renderer.set_window_size(width, height);
    if (m_auto_fit && width > 0 && height > 0) {
        // 标签页首次布局会经历多次尺寸变化：整页适配状态下每次都重新适配，
        // 避免图框停留在早期小尺寸视口的左下角。
        if (m_mode == CanvasMode::Symbol) {
            fit_content();
        } else {
            const PageFrameGeometry frame = page_frame_geometry(m_editor.document().page().size);
            if (frame.valid) {
                m_view.fit_rect(frame.outer, width, height);
            }
        }
    }
    emit view_changed();
}

void CANVAS_SHOW::mousePressEvent(QMouseEvent* event)
{
    setFocus();
    if (event->button() == Qt::MiddleButton) {
        m_is_panning = true;
        m_auto_fit = false;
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
    m_auto_fit = false;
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
    // 单元 0 与「自动挑单元」等价，交给放置动作按同质规则分配。
    const std::uint32_t section = component_section_from_mime(event->mimeData());
    m_tools.place_component_at(
        index, world_point(event->position().toPoint()),
        section == 0 ? std::nullopt : std::optional<std::uint32_t>{section});
    event->acceptProposedAction();
}

void CANVAS_SHOW::zoom_in()
{
    m_auto_fit = false;
    m_view.zoom_in(screen_point(QPoint(width() / 2, height() / 2)));
    emit view_changed();
    update();
}

void CANVAS_SHOW::zoom_out()
{
    m_auto_fit = false;
    m_view.zoom_out(screen_point(QPoint(width() / 2, height() / 2)));
    emit view_changed();
    update();
}

void CANVAS_SHOW::reset_view()
{
    m_view.reset_view(width(), height());
    m_auto_fit = false;
    emit view_changed();
    update();
}

void CANVAS_SHOW::fit_page()
{
    const PageFrameGeometry frame = page_frame_geometry(m_editor.document().page().size);
    m_view.fit_rect(frame.valid ? frame.outer : eda::core::page_rect(m_editor.document().page()),
                    width(), height());
    m_auto_fit = false;
    emit view_changed();
    update();
}

void CANVAS_SHOW::set_canvas_mode(CanvasMode mode)
{
    if (m_mode == mode) {
        return;
    }
    m_mode = mode;
    m_auto_fit = true;
    if (width() > 0 && height() > 0) {
        if (m_mode == CanvasMode::Symbol) {
            fit_content();
        } else {
            fit_page();
        }
    }
    update();
}

void CANVAS_SHOW::fit_content()
{
    eda::core::Rect2 bounds;
    bool has_bounds = false;
    for (const auto& [id, object] : m_editor.document().objects()) {
        (void)id;
        if (!object.visible) {
            continue;
        }
        const eda::core::Rect2 box = eda::core::bounds(object);
        if (box.isEmpty()) {
            continue;
        }
        if (!has_bounds) {
            bounds = box;
            has_bounds = true;
        } else {
            bounds.extend(box);
        }
    }

    if (!has_bounds) {
        // 空文档以原点为中心取 ±20 mm 视图，保证原点十字可见。
        bounds = eda::core::Rect2(eda::core::Point2(-20.0, -20.0),
                                  eda::core::Point2(20.0, 20.0));
    } else {
        bounds = eda::core::expanded(bounds, 5.0);
    }

    m_view.fit_rect(bounds, width(), height());
    m_auto_fit = false;
    emit view_changed();
    update();
}

void CANVAS_SHOW::draw_origin_marker()
{
    if (width() <= 0 || height() <= 0) {
        return;
    }
    const eda::core::Point2 origin = m_view.world_to_screen(eda::core::Point2::Zero());
    const QPointF center(origin.x(), static_cast<double>(height()) - origin.y());

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);

    QPen pen(QColor(0x7A, 0x86, 0x96));
    pen.setWidthF(1.0);
    painter.setPen(pen);
    constexpr double kArm = 12.0;
    painter.drawLine(QPointF(center.x() - kArm, center.y()),
                     QPointF(center.x() + kArm, center.y()));
    painter.drawLine(QPointF(center.x(), center.y() - kArm),
                     QPointF(center.x(), center.y() + kArm));
    painter.drawEllipse(center, 3.0, 3.0);
}

void CANVAS_SHOW::set_frame_entries(std::vector<eda::core::FrameEntry> entries)
{
    m_frame_entries = std::move(entries);
    update();
}

void CANVAS_SHOW::draw_frame_entries()
{
    if (m_frame_entries.empty()) {
        return;
    }
    // 图框本体就是文档里唯一的矩形；取全部可见对象的并集作为边框。
    eda::core::Rect2 frame;
    bool has_frame = false;
    for (const auto& [id, object] : m_editor.document().objects()) {
        (void)id;
        if (!object.visible) {
            continue;
        }
        const eda::core::Rect2 box = eda::core::bounds(object);
        if (box.isEmpty()) {
            continue;
        }
        if (!has_frame) {
            frame = box;
            has_frame = true;
        } else {
            frame.extend(box);
        }
    }
    if (!has_frame) {
        return;
    }

    const auto anchor_of = [this](const eda::core::Point2& world) {
        const eda::core::Point2 screen = m_view.world_to_screen(world);
        return QPointF(screen.x(), static_cast<double>(height()) - screen.y());
    };

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QColor color(0xB0, 0x5A, 0x00);
    QPen pen(color);
    pen.setWidthF(1.5);
    painter.setPen(pen);
    painter.setBrush(color);

    QFont font = painter.font();
    font.setPixelSize(std::max(9, static_cast<int>(m_view.scale() * 1.2)));
    painter.setFont(font);

    // 刻度长 1.6 mm，指向边框内侧。
    const double tick = 1.6;
    for (const eda::core::FrameEntry& entry : m_frame_entries) {
        const eda::core::Point2 point = eda::core::frame_entry_point(entry, frame);
        eda::core::Vector2 direction = eda::core::Vector2(0.0, 0.0);
        switch (entry.edge) {
        case eda::core::FrameEdge::Left:
            direction = eda::core::Vector2(tick, 0.0);
            break;
        case eda::core::FrameEdge::Right:
            direction = eda::core::Vector2(-tick, 0.0);
            break;
        case eda::core::FrameEdge::Top:
            direction = eda::core::Vector2(0.0, -tick);
            break;
        case eda::core::FrameEdge::Bottom:
            direction = eda::core::Vector2(0.0, tick);
            break;
        }
        painter.drawLine(anchor_of(point), anchor_of(point + direction));
        if (!entry.name.empty()) {
            painter.drawText(anchor_of(point + direction * 1.6 + direction * 0.4),
                             QString::fromStdString(entry.name));
        }
    }
}

void CANVAS_SHOW::set_page_title(const QString& title)
{
    if (m_page_title == title) {
        return;
    }
    m_page_title = title;
    update();
}

void CANVAS_SHOW::center_on(const eda::core::Rect2& rect)
{
    if (rect.isEmpty()) {
        return;
    }
    m_auto_fit = false;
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
