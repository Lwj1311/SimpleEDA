#include "component_library_panel.h"

#include "component_library.h"
#include "tool_manager.h"
#include <QApplication>
#include <QDrag>
#include <QEvent>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPolygonF>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>
#include <type_traits>
#include <variant>

namespace {

// 与画布同源的符号绘制：先算本地包围盒，再等比映射到位图。
QPixmap draw_thumbnail(const COMPONENT_TEMPLATE& item, const QSize& size, const QPalette& palette)
{
    using namespace eda::core;

    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    Rect2 bounds;
    bool has_geometry = false;
    const auto include = [&bounds, &has_geometry](const Rect2& rect) {
        if (rect.isEmpty()) {
            return;
        }
        if (!has_geometry) {
            bounds = rect;
            has_geometry = true;
        } else {
            bounds.extend(rect);
        }
    };

    for (const StyledShape& styled : item.prototype.body_shapes()) {
        include(transformed_bounds(styled.shape, Point2::Zero(), 0.0, false));
    }
    for (const Pin& pin : item.pins) {
        const Vector2 direction = orientation_direction(pin.orientation) * pin.length;
        include(make_rect(pin.position, pin.position + direction));
    }
    if (!has_geometry) {
        return pixmap;
    }

    constexpr double margin = 5.0;
    const double span_x = std::max(bounds.sizes().x(), 1e-6);
    const double span_y = std::max(bounds.sizes().y(), 1e-6);
    const double scale = std::min((size.width() - 2.0 * margin) / span_x,
                                  (size.height() - 2.0 * margin) / span_y);
    const auto map = [&bounds, scale, &size](const Point2& point) {
        return QPointF(margin + (point.x() - bounds.min().x()) * scale,
                       size.height() - margin - (point.y() - bounds.min().y()) * scale);
    };

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor body_color = palette.color(QPalette::WindowText);
    const QColor pin_color = palette.color(QPalette::Highlight);

    QPen body_pen(body_color);
    body_pen.setWidthF(1.4);
    painter.setPen(body_pen);
    painter.setBrush(Qt::NoBrush);
    for (const StyledShape& styled : item.prototype.body_shapes()) {
        std::visit([&](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, Line>) {
                painter.drawLine(map(value.start), map(value.end));
            } else if constexpr (std::is_same_v<T, Rectangle>) {
                const std::array<Point2, 4> corners = {
                    value.position,
                    value.position + Vector2(value.size.x(), 0.0),
                    value.position + value.size,
                    value.position + Vector2(0.0, value.size.y()),
                };
                QPolygonF polygon;
                for (const Point2& corner : corners) {
                    polygon.append(map(corner));
                }
                painter.drawPolygon(polygon);
            } else if constexpr (std::is_same_v<T, Circle>) {
                painter.drawEllipse(map(value.center), value.radius * scale, value.radius * scale);
            } else if constexpr (std::is_same_v<T, Arc>) {
                QPolygonF polygon;
                const auto points = sample_arc(value.center, value.radius, value.start_angle,
                                               value.end_angle, 48);
                for (const Point2& point : points) {
                    polygon.append(map(point));
                }
                painter.drawPolyline(polygon);
            } else if constexpr (std::is_same_v<T, Polyline>) {
                QPolygonF polygon;
                for (const Point2& point : value.points) {
                    polygon.append(map(point));
                }
                if (value.closed) {
                    painter.drawPolygon(polygon);
                } else {
                    painter.drawPolyline(polygon);
                }
            } else if constexpr (std::is_same_v<T, Spline>) {
                QPolygonF polygon;
                const auto points = sample_spline(value.points);
                for (const Point2& point : points) {
                    polygon.append(map(point));
                }
                painter.drawPolyline(polygon);
            } else {
                painter.setBrush(body_color);
                painter.drawEllipse(map(value.position), 1.6, 1.6);
                painter.setBrush(Qt::NoBrush);
            }
        }, styled.shape);
    }

    QPen pin_pen(pin_color);
    pin_pen.setWidthF(1.2);
    painter.setPen(pin_pen);
    painter.setBrush(pin_color);
    for (const Pin& pin : item.pins) {
        const Point2 end = pin.position + orientation_direction(pin.orientation) * pin.length;
        painter.drawLine(map(pin.position), map(end));
        painter.drawEllipse(map(pin.position), 1.6, 1.6);
    }
    return pixmap;
}

} // namespace

COMPONENT_LIBRARY_PANEL::COMPONENT_LIBRARY_PANEL(ToolController& tools, QWidget* parent)
    : QWidget(parent)
    , m_tools(tools)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("搜索元器件"));
    m_search->setClearButtonEnabled(true);
    layout->addWidget(m_search);

    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setIconSize(QSize(84, 48));
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setDragEnabled(false);
    m_tree->viewport()->installEventFilter(this);
    layout->addWidget(m_tree, 1);

    m_info = new QLabel(tr("单击装载，或拖拽到画布放置"), this);
    m_info->setWordWrap(true);
    layout->addWidget(m_info);

    auto* library_buttons = new QHBoxLayout;
    auto* import_button = new QPushButton(tr("导入库…"), this);
    auto* export_button = new QPushButton(tr("导出库…"), this);
    library_buttons->addWidget(import_button);
    library_buttons->addWidget(export_button);
    layout->addLayout(library_buttons);
    connect(import_button, &QPushButton::clicked, this, &COMPONENT_LIBRARY_PANEL::import_library);
    connect(export_button, &QPushButton::clicked, this, &COMPONENT_LIBRARY_PANEL::export_library);

    populate();

    connect(m_search, &QLineEdit::textChanged, this, &COMPONENT_LIBRARY_PANEL::apply_filter);
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int) {
        const int index = index_of(item);
        if (index >= 0) {
            m_tools.activate_place(index);
        }
    });
    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem*, QTreeWidgetItem*) { update_info(); });
}

void COMPONENT_LIBRARY_PANEL::populate()
{
    m_tree->clear();
    QHash<QString, QTreeWidgetItem*> categories;
    const auto& templates = component_templates();
    for (int index = 0; index < static_cast<int>(templates.size()); ++index) {
        const COMPONENT_TEMPLATE& item = templates[static_cast<std::size_t>(index)];
        auto* category = categories.value(item.category);
        if (category == nullptr) {
            category = new QTreeWidgetItem(m_tree);
            category->setText(0, item.category);
            category->setFlags(category->flags() & ~Qt::ItemIsSelectable);
            QFont font = category->font(0);
            font.setBold(true);
            category->setFont(0, font);
            categories.insert(item.category, category);
        }

        auto* child = new QTreeWidgetItem(category);
        child->setText(0, item.name);
        child->setIcon(0, QIcon(render_thumbnail(item, m_tree->iconSize())));
        child->setData(0, Qt::UserRole, index);
        child->setToolTip(0, tr("%1 · 默认值 %2 · 封装 %3 · %4 引脚")
                                 .arg(item.name, QString::fromStdString(item.prototype.value),
                                      QString::fromStdString(item.prototype.footprint))
                                 .arg(static_cast<int>(item.pins.size())));
    }
    m_tree->expandAll();
}

void COMPONENT_LIBRARY_PANEL::apply_filter(const QString& text)
{
    const QString keyword = text.trimmed();
    for (int category_index = 0; category_index < m_tree->topLevelItemCount();
         ++category_index) {
        QTreeWidgetItem* category = m_tree->topLevelItem(category_index);
        bool any_visible = false;
        for (int child_index = 0; child_index < category->childCount(); ++child_index) {
            QTreeWidgetItem* child = category->child(child_index);
            const bool match =
                keyword.isEmpty() ||
                child->text(0).contains(keyword, Qt::CaseInsensitive) ||
                child->toolTip(0).contains(keyword, Qt::CaseInsensitive);
            child->setHidden(!match);
            any_visible = any_visible || match;
        }
        category->setHidden(!any_visible);
        if (!keyword.isEmpty() && any_visible) {
            category->setExpanded(true);
        }
    }
}

void COMPONENT_LIBRARY_PANEL::update_info()
{
    const int index = index_of(m_tree->currentItem());
    const auto& templates = component_templates();
    if (index < 0 || index >= static_cast<int>(templates.size())) {
        m_info->setText(tr("单击装载，或拖拽到画布放置"));
        return;
    }
    const COMPONENT_TEMPLATE& item = templates[static_cast<std::size_t>(index)];
    m_info->setText(tr("位号 %1 · 默认值 %2 · 封装 %3 · %4 引脚")
                        .arg(item.reference_prefix + QStringLiteral("?"),
                             QString::fromStdString(item.prototype.value),
                             QString::fromStdString(item.prototype.footprint))
                        .arg(static_cast<int>(item.pins.size())));
}

bool COMPONENT_LIBRARY_PANEL::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_tree->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                m_drag_start = mouse->pos();
                m_drag_item = m_tree->itemAt(mouse->pos());
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if ((mouse->buttons() & Qt::LeftButton) != 0 && m_drag_item != nullptr &&
                (mouse->pos() - m_drag_start).manhattanLength() >=
                    QApplication::startDragDistance()) {
                QTreeWidgetItem* item = m_drag_item;
                m_drag_item = nullptr;
                start_drag(item);
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_drag_item = nullptr;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void COMPONENT_LIBRARY_PANEL::start_drag(QTreeWidgetItem* item)
{
    const int index = index_of(item);
    if (index < 0) {
        return;
    }

    QDrag drag(this);
    drag.setMimeData(make_component_mime_data(index));
    const QPixmap pixmap = item->icon(0).pixmap(m_tree->iconSize());
    if (!pixmap.isNull()) {
        drag.setPixmap(pixmap);
        drag.setHotSpot(QPoint(pixmap.width() / 2, pixmap.height() / 2));
    }
    drag.exec(Qt::CopyAction);
}

int COMPONENT_LIBRARY_PANEL::index_of(const QTreeWidgetItem* item)
{
    if (item == nullptr) {
        return -1;
    }
    bool ok = false;
    const int index = item->data(0, Qt::UserRole).toInt(&ok);
    return ok ? index : -1;
}

QPixmap COMPONENT_LIBRARY_PANEL::render_thumbnail(const COMPONENT_TEMPLATE& item,
                                                  const QSize& size) const
{
    return draw_thumbnail(item, size, palette());
}

void COMPONENT_LIBRARY_PANEL::import_library()
{
    const QString path =
        QFileDialog::getOpenFileName(this, tr("导入元器件库"), QString(),
                                     tr("元器件库 (*.json);;所有文件 (*.*)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!import_component_library(path, &error)) {
        QMessageBox::warning(this, tr("导入失败"), error);
        return;
    }
    populate();
    m_info->setText(tr("已导入：%1").arg(path));
}

void COMPONENT_LIBRARY_PANEL::export_library()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出元器件库"), QStringLiteral("simpleeda-library.json"),
        tr("元器件库 (*.json);;所有文件 (*.*)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!export_component_library(path, &error)) {
        QMessageBox::warning(this, tr("导出失败"), error);
        return;
    }
    m_info->setText(tr("已导出 %1 个符号到 %2")
                        .arg(static_cast<int>(component_templates().size()))
                        .arg(path));
}
