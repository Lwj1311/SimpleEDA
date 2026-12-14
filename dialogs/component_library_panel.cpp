#include "component_library_panel.h"

#include "component_library.h"
#include "core/io/symbol_library_json.h"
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
#include <filesystem>
#include <functional>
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
    auto* import_symbol_button = new QPushButton(tr("导入符号库…"), this);
    auto* export_button = new QPushButton(tr("导出库…"), this);
    library_buttons->addWidget(import_button);
    library_buttons->addWidget(import_symbol_button);
    library_buttons->addWidget(export_button);
    layout->addLayout(library_buttons);
    connect(import_button, &QPushButton::clicked, this, &COMPONENT_LIBRARY_PANEL::import_library);
    connect(import_symbol_button, &QPushButton::clicked, this,
            &COMPONENT_LIBRARY_PANEL::import_symbol_library);
    connect(export_button, &QPushButton::clicked, this, &COMPONENT_LIBRARY_PANEL::export_library);

    populate();

    connect(m_search, &QLineEdit::textChanged, this, &COMPONENT_LIBRARY_PANEL::apply_filter);
    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int) {
        const int index = index_of(item);
        if (index < 0) {
            return;
        }
        const COMPONENT_TEMPLATE& entry = component_templates()[static_cast<std::size_t>(index)];
        if (entry.section_count > 1) {
            m_tools.activate_place_section(index, entry.section);
        } else {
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
    // 同一 symbol_id 的多个模板代表同一符号的不同单元：先分组，再决定是否
    // 需要「符号 → 单元」两级。
    QHash<QString, std::vector<int>> by_symbol;
    std::vector<QString> symbol_order;
    const auto& templates = component_templates();
    for (int index = 0; index < static_cast<int>(templates.size()); ++index) {
        const QString& id = templates[static_cast<std::size_t>(index)].symbol_id;
        auto iterator = by_symbol.find(id);
        if (iterator == by_symbol.end()) {
            symbol_order.push_back(id);
            iterator = by_symbol.insert(id, {});
        }
        iterator->push_back(index);
    }

    const auto category_item = [this, &categories](const QString& name) {
        if (QTreeWidgetItem* existing = categories.value(name)) {
            return existing;
        }
        auto* category = new QTreeWidgetItem(m_tree);
        category->setText(0, name);
        category->setFlags(category->flags() & ~Qt::ItemIsSelectable);
        QFont font = category->font(0);
        font.setBold(true);
        category->setFont(0, font);
        categories.insert(name, category);
        return category;
    };

    const auto make_leaf = [this](QTreeWidgetItem* parent, int index, const QString& text) {
        const COMPONENT_TEMPLATE& item = component_templates()[static_cast<std::size_t>(index)];
        auto* child = new QTreeWidgetItem(parent);
        child->setText(0, text);
        child->setIcon(0, QIcon(render_thumbnail(item, m_tree->iconSize())));
        child->setData(0, Qt::UserRole, index);
        child->setData(0, Qt::UserRole + 1, static_cast<uint>(item.section));
        child->setToolTip(0, tr("位号 %1 · 默认值 %2 · 封装 %3 · %4 引脚")
                                 .arg(item.reference_prefix + QStringLiteral("?"),
                                      QString::fromStdString(item.prototype.value),
                                      QString::fromStdString(item.prototype.footprint))
                                 .arg(static_cast<int>(item.pins.size())));
        return child;
    };

    for (const QString& id : symbol_order) {
        const std::vector<int>& indices = by_symbol[id];
        const COMPONENT_TEMPLATE& first = templates[static_cast<std::size_t>(indices.front())];
        QTreeWidgetItem* category = category_item(first.category);
        if (indices.size() == 1) {
            make_leaf(category, indices.front(), first.name);
            continue;
        }
        auto* symbol_item = new QTreeWidgetItem(category);
        symbol_item->setText(0, first.name);
        symbol_item->setIcon(0, QIcon(render_thumbnail(first, m_tree->iconSize())));
        QFont font = symbol_item->font(0);
        font.setBold(true);
        symbol_item->setFont(0, font);
        for (const int index : indices) {
            const COMPONENT_TEMPLATE& item = templates[static_cast<std::size_t>(index)];
            make_leaf(symbol_item, index,
                      tr("单元 %1")
                          .arg(QString::fromStdString(eda::core::section_suffix_text(
                              item.section, item.section_suffix))));
        }
    }
    m_tree->expandAll();
}

void COMPONENT_LIBRARY_PANEL::apply_filter(const QString& text)
{
    const QString keyword = text.trimmed();
    // 逐层过滤：任一子项命中就保留父项，叶子命中直接显示。
    const std::function<bool(QTreeWidgetItem*)> filter_item = [&](QTreeWidgetItem* item) {
        const bool leaf = item->childCount() == 0;
        const bool self_match = keyword.isEmpty() ||
                                item->text(0).contains(keyword, Qt::CaseInsensitive) ||
                                item->toolTip(0).contains(keyword, Qt::CaseInsensitive);
        bool any_child = false;
        for (int index = 0; index < item->childCount(); ++index) {
            any_child = filter_item(item->child(index)) || any_child;
        }
        const bool visible = leaf ? (keyword.isEmpty() || self_match) : any_child;
        item->setHidden(!visible);
        if (visible && !keyword.isEmpty() && !leaf) {
            item->setExpanded(true);
        }
        return visible;
    };
    for (int index = 0; index < m_tree->topLevelItemCount(); ++index) {
        filter_item(m_tree->topLevelItem(index));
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
    QString text = tr("位号 %1 · 默认值 %2 · 封装 %3 · %4 引脚")
                       .arg(item.reference_prefix + QStringLiteral("?"),
                            QString::fromStdString(item.prototype.value),
                            QString::fromStdString(item.prototype.footprint))
                       .arg(static_cast<int>(item.pins.size()));
    if (item.section_count > 1) {
        text += tr(" · 单元 %1 / 共 %2")
                    .arg(QString::fromStdString(eda::core::section_suffix_text(
                        item.section, item.section_suffix)))
                    .arg(static_cast<int>(item.section_count));
    }
    m_info->setText(text);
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
    const bool multi_unit = component_templates()[static_cast<std::size_t>(index)].section_count > 1;
    const std::uint32_t section =
        multi_unit ? item->data(0, Qt::UserRole + 1).toUInt() : 0u;
    drag.setMimeData(make_component_mime_data(index, section));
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

void COMPONENT_LIBRARY_PANEL::import_symbol_library()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("导入符号库"), QString(),
                                                     tr("符号库 (*.sedalib);;所有文件 (*.*)"));
    if (path.isEmpty()) {
        return;
    }
    eda::core::SymbolLibrary library;
    try {
        library = eda::core::load_symbol_library_json(std::filesystem::path(path.toStdWString()));
    } catch (const std::exception& exception) {
        QMessageBox::warning(this, tr("导入失败"), QString::fromUtf8(exception.what()));
        return;
    }
    FLATTEN_RESULT flat = flatten_symbol_library(library);
    const int template_count = static_cast<int>(flat.templates.size());
    const std::vector<QString> notes = std::move(flat.notes);
    merge_component_templates(std::move(flat.templates));
    populate();

    QString message = tr("已从 %1 展平 %2 个模板").arg(path).arg(template_count);
    for (const QString& note : notes) {
        message += QStringLiteral("\n• ") + note;
    }
    m_info->setText(message);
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
