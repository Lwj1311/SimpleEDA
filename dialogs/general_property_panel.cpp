#include "general_property_panel.h"

#include "editor_controller.h"
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleValidator>
#include <QFocusEvent>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {

QString points_to_text(const std::vector<eda::core::Point2>& points)
{
    QStringList parts;
    parts.reserve(static_cast<int>(points.size()));
    for (const auto& point : points) {
        parts << QStringLiteral("%1,%2").arg(point.x(), 0, 'f', 3).arg(point.y(), 0, 'f', 3);
    }
    return parts.join(QStringLiteral("; "));
}

bool text_to_points(const QString& text, std::vector<eda::core::Point2>& points)
{
    points.clear();
    const QStringList parts = text.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString& part : parts) {
        const QStringList axes = part.split(QLatin1Char(','), Qt::SkipEmptyParts);
        if (axes.size() != 2) {
            points.clear();
            return false;
        }
        bool ok_x = false;
        bool ok_y = false;
        const double x = axes[0].trimmed().toDouble(&ok_x);
        const double y = axes[1].trimmed().toDouble(&ok_y);
        if (!ok_x || !ok_y) {
            points.clear();
            return false;
        }
        points.emplace_back(x, y);
    }
    return !points.empty();
}

QStringList pin_type_names()
{
    return {QObject::tr("未指定"), QObject::tr("输入"), QObject::tr("输出"),
            QObject::tr("双向"), QObject::tr("电源"), QObject::tr("无源")};
}

QStringList pin_orientation_names()
{
    return {QObject::tr("右"), QObject::tr("左"), QObject::tr("上"), QObject::tr("下")};
}

class MultilineTextEdit final : public QPlainTextEdit
{
public:
    using QPlainTextEdit::QPlainTextEdit;
    std::function<void()> on_editing_finished;

protected:
    void focusOutEvent(QFocusEvent* event) override
    {
        QPlainTextEdit::focusOutEvent(event);
        if (on_editing_finished) {
            on_editing_finished();
        }
    }
};

} // namespace

GENERAL_PROPERTY_PANEL::GENERAL_PROPERTY_PANEL(EditorController& editor, QWidget* parent)
    : GENERAL_PROPERTY_PANEL(&editor, parent)
{
}

GENERAL_PROPERTY_PANEL::GENERAL_PROPERTY_PANEL(EditorController* editor, QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels({tr("名称"), tr("值")});
    m_tree->header()->setStretchLastSection(true);
    m_tree->setColumnWidth(0, 110);
    m_tree->setAlternatingRowColors(true);
    layout->addWidget(m_tree);
    bind_editor(editor);
}

void GENERAL_PROPERTY_PANEL::bind_editor(EditorController* editor)
{
    if (m_editor == editor) {
        refresh();
        return;
    }
    for (auto& connection : m_connections) {
        disconnect(connection);
    }
    m_connections.clear();
    m_editor = editor;
    if (m_editor != nullptr) {
        m_connections.push_back(connect(m_editor, &EditorController::document_changed, this,
                                        &GENERAL_PROPERTY_PANEL::refresh,
                                        Qt::QueuedConnection));
        m_connections.push_back(connect(m_editor, &EditorController::selection_changed, this,
                                        &GENERAL_PROPERTY_PANEL::refresh,
                                        Qt::QueuedConnection));
    }
    refresh();
}

void GENERAL_PROPERTY_PANEL::refresh()
{
    m_tree->clear();
    if (m_editor == nullptr) {
        return;
    }
    const auto selected = m_editor->selected_ids();
    if (selected.size() != 1) {
        if (!selected.empty()) {
            auto* item = new QTreeWidgetItem(m_tree);
            item->setText(0, tr("已选择 %1 个对象").arg(selected.size()));
            item->setFirstColumnSpanned(true);
        }
        return;
    }

    const auto id = selected.front();
    const auto* object = m_editor->document().find(id);
    if (!object) {
        return;
    }
    auto* basic = group(tr("对象"));
    add_read_only(basic, tr("ID"), QString::number(id.value));
    add_read_only(basic, tr("类型"),
                  QString::fromLatin1(eda::core::type_name(eda::core::type_of(*object)).data()));

    const bool is_pin = std::holds_alternative<eda::core::Pin>(object->entity);
    add_bool(basic, tr("可见"), object->visible, [this, id](bool checked) {
        m_editor->set_object_visible(id, checked);
    });
    if (is_pin) {
        // 引脚的锁定状态跟随所属器件，只读展示。
        add_read_only(basic, tr("锁定"), object->locked ? tr("跟随器件（已锁定）") : tr("跟随器件"));
    } else {
        add_bool(basic, tr("锁定"), object->locked, [this, id](bool checked) {
            m_editor->set_object_locked(id, checked);
        });
    }
    if (object->locked) {
        // 锁定对象仍可选中，但其余属性只读，解锁后恢复编辑。
        add_read_only(basic, tr("状态"),
                      is_pin ? tr("所属器件已锁定，仅可切换可见性")
                             : tr("已锁定，解锁后可编辑其他属性"));
        return;
    }

    if (const auto* component = std::get_if<eda::core::Component>(&object->entity)) {
        add_component_group(*component, id);
    } else if (const auto* pin = std::get_if<eda::core::Pin>(&object->entity)) {
        add_pin_group(*pin, id);
    } else if (const auto* label = std::get_if<eda::core::NetLabel>(&object->entity)) {
        add_net_label_group(*label, id);
    } else if (const auto* port = std::get_if<eda::core::Port>(&object->entity)) {
        add_port_group(*port, id);
    } else if (const auto* text = std::get_if<eda::core::Text>(&object->entity)) {
        add_text_entity_group(*text, id);
    } else if (const auto* bus = std::get_if<eda::core::Bus>(&object->entity)) {
        add_bus_group(*bus, id);
    } else if (const auto* symbol = std::get_if<eda::core::SheetSymbol>(&object->entity)) {
        add_sheet_symbol_group(*symbol, id);
    } else if (const auto* entry = std::get_if<eda::core::SheetEntry>(&object->entity)) {
        add_sheet_entry_group(*entry, id);
    }

    auto* geometry = group(tr("几何"));
    if (const auto* line = std::get_if<eda::core::Line>(&object->entity)) {
        add_number(geometry, tr("起点 X"), line->start.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Line>(value.entity).start.x() = x;
                   });
        add_number(geometry, tr("起点 Y"), line->start.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Line>(value.entity).start.y() = y;
                   });
        add_number(geometry, tr("终点 X"), line->end.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Line>(value.entity).end.x() = x;
                   });
        add_number(geometry, tr("终点 Y"), line->end.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Line>(value.entity).end.y() = y;
                   });
    } else if (const auto* rectangle = std::get_if<eda::core::Rectangle>(&object->entity)) {
        add_number(geometry, tr("位置 X"), rectangle->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Rectangle>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), rectangle->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Rectangle>(value.entity).position.y() = y;
                   });
        add_number(geometry, tr("宽度"), rectangle->size.x(), id,
                   [](eda::core::Object& value, double width) {
                       std::get<eda::core::Rectangle>(value.entity).size.x() = width;
                   });
        add_number(geometry, tr("高度"), rectangle->size.y(), id,
                   [](eda::core::Object& value, double height) {
                       std::get<eda::core::Rectangle>(value.entity).size.y() = height;
                   });
    } else if (const auto* point = std::get_if<eda::core::Point>(&object->entity)) {
        add_number(geometry, tr("位置 X"), point->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Point>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), point->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Point>(value.entity).position.y() = y;
                   });
    } else if (const auto* wire = std::get_if<eda::core::Wire>(&object->entity)) {
        // 导线端点数值编辑走端点移动命令，保持连接点关系一致。
        const auto add_wire_number = [this, geometry, id](const QString& name, double value,
                                                          bool move_start, bool x_axis) {
            auto* item = new QTreeWidgetItem(geometry);
            item->setText(0, name);
            auto* edit = new QLineEdit(QString::number(value, 'f', 3), m_tree);
            auto* validator = new QDoubleValidator(edit);
            validator->setNotation(QDoubleValidator::StandardNotation);
            edit->setValidator(validator);
            m_tree->setItemWidget(item, 1, edit);
            connect(edit, &QLineEdit::editingFinished, this, [this, edit, id, move_start, x_axis] {
                bool ok = false;
                const double number = edit->text().toDouble(&ok);
                const auto* current = m_editor->document().find(id);
                const auto* current_wire =
                    current ? std::get_if<eda::core::Wire>(&current->entity) : nullptr;
                if (!ok || !current_wire) {
                    return;
                }
                eda::core::Point2 target = move_start ? current_wire->start : current_wire->end;
                if (x_axis) {
                    target.x() = number;
                } else {
                    target.y() = number;
                }
                m_editor->move_wire_endpoint(id, move_start, target);
            });
        };
        add_wire_number(tr("起点 X"), wire->start.x(), true, true);
        add_wire_number(tr("起点 Y"), wire->start.y(), true, false);
        add_wire_number(tr("终点 X"), wire->end.x(), false, true);
        add_wire_number(tr("终点 Y"), wire->end.y(), false, false);
    } else if (const auto* junction = std::get_if<eda::core::Junction>(&object->entity)) {
        add_number(geometry, tr("位置 X"), junction->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Junction>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), junction->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Junction>(value.entity).position.y() = y;
                   });
    } else if (const auto* circle = std::get_if<eda::core::Circle>(&object->entity)) {
        add_number(geometry, tr("圆心 X"), circle->center.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Circle>(value.entity).center.x() = x;
                   });
        add_number(geometry, tr("圆心 Y"), circle->center.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Circle>(value.entity).center.y() = y;
                   });
        add_number(geometry, tr("半径"), circle->radius, id,
                   [](eda::core::Object& value, double radius) {
                       std::get<eda::core::Circle>(value.entity).radius = std::max(0.0, radius);
                   });
    } else if (const auto* arc = std::get_if<eda::core::Arc>(&object->entity)) {
        add_number(geometry, tr("圆心 X"), arc->center.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Arc>(value.entity).center.x() = x;
                   });
        add_number(geometry, tr("圆心 Y"), arc->center.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Arc>(value.entity).center.y() = y;
                   });
        add_number(geometry, tr("半径"), arc->radius, id,
                   [](eda::core::Object& value, double radius) {
                       std::get<eda::core::Arc>(value.entity).radius = std::max(0.0, radius);
                   });
        add_number(geometry, tr("起始角 (°)"), arc->start_angle, id,
                   [](eda::core::Object& value, double angle) {
                       std::get<eda::core::Arc>(value.entity).start_angle = angle;
                   });
        add_number(geometry, tr("终止角 (°)"), arc->end_angle, id,
                   [](eda::core::Object& value, double angle) {
                       std::get<eda::core::Arc>(value.entity).end_angle = angle;
                   });
    } else if (const auto* polyline = std::get_if<eda::core::Polyline>(&object->entity)) {
        add_text(geometry, tr("顶点 (x,y; ...)"), points_to_text(polyline->points), id,
                 [](eda::core::Object& value, const QString& text) {
                     std::vector<eda::core::Point2> points;
                     if (text_to_points(text, points)) {
                         std::get<eda::core::Polyline>(value.entity).points = std::move(points);
                     }
                 });
        add_bool(geometry, tr("闭合"), polyline->closed, [this, id](bool checked) {
            const auto* current = m_editor->document().find(id);
            if (!current) {
                return;
            }
            auto updated = *current;
            std::get<eda::core::Polyline>(updated.entity).closed = checked;
            m_editor->update_object(updated);
        });
    } else if (const auto* spline = std::get_if<eda::core::Spline>(&object->entity)) {
        add_text(geometry, tr("控制点 (x,y; ...)"), points_to_text(spline->points), id,
                 [](eda::core::Object& value, const QString& text) {
                     std::vector<eda::core::Point2> points;
                     if (text_to_points(text, points)) {
                         std::get<eda::core::Spline>(value.entity).points = std::move(points);
                     }
                 });
    } else if (const auto* label = std::get_if<eda::core::NetLabel>(&object->entity)) {
        add_number(geometry, tr("位置 X"), label->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::NetLabel>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), label->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::NetLabel>(value.entity).position.y() = y;
                   });
    } else if (const auto* port = std::get_if<eda::core::Port>(&object->entity)) {
        add_number(geometry, tr("位置 X"), port->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Port>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), port->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Port>(value.entity).position.y() = y;
                   });
    } else if (const auto* text = std::get_if<eda::core::Text>(&object->entity)) {
        add_number(geometry, tr("位置 X"), text->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Text>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), text->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Text>(value.entity).position.y() = y;
                   });
    } else if (const auto* bus = std::get_if<eda::core::Bus>(&object->entity)) {
        add_number(geometry, tr("起点 X"), bus->start.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Bus>(value.entity).start.x() = x;
                   });
        add_number(geometry, tr("起点 Y"), bus->start.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Bus>(value.entity).start.y() = y;
                   });
        add_number(geometry, tr("终点 X"), bus->end.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::Bus>(value.entity).end.x() = x;
                   });
        add_number(geometry, tr("终点 Y"), bus->end.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::Bus>(value.entity).end.y() = y;
                   });
    } else if (const auto* entry = std::get_if<eda::core::BusEntry>(&object->entity)) {
        add_number(geometry, tr("总线侧 X"), entry->start.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::BusEntry>(value.entity).start.x() = x;
                   });
        add_number(geometry, tr("总线侧 Y"), entry->start.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::BusEntry>(value.entity).start.y() = y;
                   });
        add_number(geometry, tr("导线侧 X"), entry->end.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::BusEntry>(value.entity).end.x() = x;
                   });
        add_number(geometry, tr("导线侧 Y"), entry->end.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::BusEntry>(value.entity).end.y() = y;
                   });
    } else if (const auto* no_connect = std::get_if<eda::core::NoConnect>(&object->entity)) {
        add_number(geometry, tr("位置 X"), no_connect->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::NoConnect>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), no_connect->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::NoConnect>(value.entity).position.y() = y;
                   });
    } else if (const auto* symbol = std::get_if<eda::core::SheetSymbol>(&object->entity)) {
        add_number(geometry, tr("位置 X"), symbol->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::SheetSymbol>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), symbol->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::SheetSymbol>(value.entity).position.y() = y;
                   });
        add_number(geometry, tr("宽度 (mm)"), symbol->size.x(), id,
                   [](eda::core::Object& value, double width) {
                       std::get<eda::core::SheetSymbol>(value.entity).size.x() =
                           std::max(4.0, width);
                   });
        add_number(geometry, tr("高度 (mm)"), symbol->size.y(), id,
                   [](eda::core::Object& value, double height) {
                       std::get<eda::core::SheetSymbol>(value.entity).size.y() =
                           std::max(4.0, height);
                   });
    } else if (const auto* entry = std::get_if<eda::core::SheetEntry>(&object->entity)) {
        add_number(geometry, tr("位置 X"), entry->position.x(), id,
                   [](eda::core::Object& value, double x) {
                       std::get<eda::core::SheetEntry>(value.entity).position.x() = x;
                   });
        add_number(geometry, tr("位置 Y"), entry->position.y(), id,
                   [](eda::core::Object& value, double y) {
                       std::get<eda::core::SheetEntry>(value.entity).position.y() = y;
                   });
    }

    auto* style = group(tr("样式"));
    add_number(style, tr("线宽 (mm)"), object->style.line_width, id,
               [](eda::core::Object& value, double width) { value.style.line_width = std::max(0.0, width); });
    add_color(style, tr("线条颜色"), object->style.stroke_color, id,
              [](eda::core::Object& value, std::uint32_t color) { value.style.stroke_color = color; });
    if (std::holds_alternative<eda::core::Rectangle>(object->entity) ||
        std::holds_alternative<eda::core::Circle>(object->entity)) {
        add_color(style, tr("填充颜色"), object->style.fill_color, id,
                  [](eda::core::Object& value, std::uint32_t color) { value.style.fill_color = color; });
    }
    m_tree->expandAll();
}

QTreeWidgetItem* GENERAL_PROPERTY_PANEL::group(const QString& name)
{
    auto* item = new QTreeWidgetItem(m_tree);
    item->setText(0, name);
    item->setFirstColumnSpanned(true);
    item->setBackground(0, QColor(240, 240, 240));
    return item;
}

void GENERAL_PROPERTY_PANEL::add_read_only(QTreeWidgetItem* group, const QString& name,
                                           const QString& value)
{
    auto* item = new QTreeWidgetItem(group);
    item->setText(0, name);
    m_tree->setItemWidget(item, 1, new QLabel(value, m_tree));
}

void GENERAL_PROPERTY_PANEL::add_number(QTreeWidgetItem* group, const QString& name, double value,
                                        eda::core::ObjectId id, const NumberSetter& setter)
{
    auto* item = new QTreeWidgetItem(group);
    item->setText(0, name);
    auto* edit = new QLineEdit(QString::number(value, 'f', 3), m_tree);
    auto* validator = new QDoubleValidator(edit);
    validator->setNotation(QDoubleValidator::StandardNotation);
    edit->setValidator(validator);
    m_tree->setItemWidget(item, 1, edit);
    connect(edit, &QLineEdit::editingFinished, this, [this, edit, id, setter] {
        bool ok = false;
        const double value = edit->text().toDouble(&ok);
        const auto* current = m_editor->document().find(id);
        if (!ok || !current) {
            return;
        }
        auto updated = *current;
        setter(updated, value);
        m_editor->update_object(updated);
    });
}

void GENERAL_PROPERTY_PANEL::add_color(QTreeWidgetItem* group, const QString& name,
                                       std::uint32_t value, eda::core::ObjectId id,
                                       const ColorSetter& setter)
{
    auto* item = new QTreeWidgetItem(group);
    item->setText(0, name);
    auto* button = new QPushButton(m_tree);
    const QColor initial = QColor::fromRgba(value);
    button->setText(initial.name(QColor::HexArgb).toUpper());
    m_tree->setItemWidget(item, 1, button);
    connect(button, &QPushButton::clicked, this, [this, id, setter, initial] {
        const QColor color = QColorDialog::getColor(initial, this, tr("选择颜色"),
                                                    QColorDialog::ShowAlphaChannel);
        if (!color.isValid()) {
            return;
        }
        const auto* current = m_editor->document().find(id);
        if (!current) {
            return;
        }
        auto updated = *current;
        setter(updated, color.rgba());
        m_editor->update_object(updated);
    });
}

void GENERAL_PROPERTY_PANEL::add_text(QTreeWidgetItem* group, const QString& name,
                                      const QString& value, eda::core::ObjectId id,
                                      const TextSetter& setter)
{
    auto* item = new QTreeWidgetItem(group);
    item->setText(0, name);
    auto* edit = new QLineEdit(value, m_tree);
    m_tree->setItemWidget(item, 1, edit);
    connect(edit, &QLineEdit::editingFinished, this, [this, edit, id, setter] {
        const auto* current = m_editor->document().find(id);
        if (!current) {
            return;
        }
        auto updated = *current;
        setter(updated, edit->text());
        m_editor->update_object(updated);
    });
}

void GENERAL_PROPERTY_PANEL::add_bool(QTreeWidgetItem* group, const QString& name, bool value,
                                      const std::function<void(bool)>& callback)
{
    auto* item = new QTreeWidgetItem(group);
    item->setText(0, name);
    auto* box = new QCheckBox(m_tree);
    box->setChecked(value);
    m_tree->setItemWidget(item, 1, box);
    connect(box, &QCheckBox::toggled, this, callback);
}

void GENERAL_PROPERTY_PANEL::add_choice(QTreeWidgetItem* group, const QString& name,
                                        const QStringList& options, int current,
                                        const std::function<void(int)>& callback)
{
    auto* item = new QTreeWidgetItem(group);
    item->setText(0, name);
    auto* combo = new QComboBox(m_tree);
    combo->addItems(options);
    combo->setCurrentIndex(std::clamp(current, 0, std::max(0, static_cast<int>(options.size()) - 1)));
    m_tree->setItemWidget(item, 1, combo);
    connect(combo, &QComboBox::activated, this, callback);
}

void GENERAL_PROPERTY_PANEL::add_component_group(const eda::core::Component& component,
                                                 eda::core::ObjectId id)
{
    auto* component_group = group(tr("元器件"));
    add_text(component_group, tr("位号"), QString::fromStdString(component.reference), id,
             [this, id](eda::core::Object& value, const QString& text) {
                 const QString trimmed = text.trimmed();
                 if (trimmed.isEmpty()) {
                     return;
                 }
                 for (const auto& [other_id, other] : m_editor->document().objects()) {
                     if (other_id == id) {
                         continue;
                     }
                     const auto* other_component =
                         std::get_if<eda::core::Component>(&other.entity);
                     if (other_component && other_component->reference == trimmed.toStdString()) {
                         return;
                     }
                 }
                 std::get<eda::core::Component>(value.entity).reference = trimmed.toStdString();
             });
    if (component.section_count > 1) {
        // 多单元器件：位号只编辑基位号，后缀只读展示。
        add_read_only(component_group, tr("单元"),
                      tr("%1（第 %2 / %3 单元）")
                          .arg(QString::fromStdString(eda::core::reference_label(component)))
                          .arg(component.section + 1)
                          .arg(component.section_count));
    }
    add_text(component_group, tr("值"), QString::fromStdString(component.value), id,
             [](eda::core::Object& value, const QString& text) {
                 std::get<eda::core::Component>(value.entity).value = text.trimmed().toStdString();
             });
    add_text(component_group, tr("封装"), QString::fromStdString(component.footprint), id,
             [](eda::core::Object& value, const QString& text) {
                 std::get<eda::core::Component>(value.entity).footprint =
                     text.trimmed().toStdString();
             });

    int quarter = static_cast<int>(std::lround(component.rotation / 90.0));
    quarter = ((quarter % 4) + 4) % 4;
    add_choice(component_group, tr("旋转"), {tr("0°"), tr("90°"), tr("180°"), tr("270°")},
               quarter, [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   const auto* value = std::get_if<eda::core::Component>(&current->entity);
                   if (!value) {
                       return;
                   }
                   m_editor->transform_component(id, index * 90.0, value->mirrored);
               });
    add_bool(component_group, tr("镜像"), component.mirrored, [this, id](bool checked) {
        const auto* current = m_editor->document().find(id);
        if (!current) {
            return;
        }
        const auto* value = std::get_if<eda::core::Component>(&current->entity);
        if (!value) {
            return;
        }
        m_editor->transform_component(id, value->rotation, checked);
    });
    add_read_only(component_group, tr("引脚数"),
                  QString::number(m_editor->document().children_of(id).size()));
    add_read_only(component_group, tr("符号"),
                  component.symbol.empty() ? QStringLiteral("-")
                                           : QString::fromStdString(component.symbol));
    add_text(component_group, tr("厂商型号"),
             QString::fromStdString(component.manufacturer_part_number), id,
             [](eda::core::Object& value, const QString& text) {
                 std::get<eda::core::Component>(value.entity).manufacturer_part_number =
                     text.trimmed().toStdString();
             });
}

void GENERAL_PROPERTY_PANEL::add_pin_group(const eda::core::Pin& pin, eda::core::ObjectId id)
{
    auto* pin_group = group(tr("引脚"));

    QString parent_reference = QStringLiteral("-");
    if (const auto* parent = m_editor->document().find(pin.parent_id)) {
        if (const auto* component = std::get_if<eda::core::Component>(&parent->entity)) {
            parent_reference = QString::fromStdString(component->reference);
        }
    }
    add_read_only(pin_group, tr("所属器件"), parent_reference);
    add_text(pin_group, tr("编号"), QString::fromStdString(pin.number), id,
             [](eda::core::Object& value, const QString& text) {
                 std::get<eda::core::Pin>(value.entity).number = text.trimmed().toStdString();
             });
    add_text(pin_group, tr("名称"), QString::fromStdString(pin.name), id,
             [](eda::core::Object& value, const QString& text) {
                 std::get<eda::core::Pin>(value.entity).name = text.trimmed().toStdString();
             });
    add_choice(pin_group, tr("电气类型"), pin_type_names(),
               static_cast<int>(pin.electrical_type), [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::Pin>(updated.entity).electrical_type =
                       static_cast<eda::core::PinElectricalType>(index);
                   m_editor->update_object(updated);
               });
    add_choice(pin_group, tr("方向"), pin_orientation_names(),
               static_cast<int>(pin.orientation), [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::Pin>(updated.entity).orientation =
                       static_cast<eda::core::PinOrientation>(index);
                   m_editor->update_object(updated);
               });
    add_number(pin_group, tr("长度 (mm)"), pin.length, id,
               [](eda::core::Object& value, double length) {
                   std::get<eda::core::Pin>(value.entity).length = std::max(0.0, length);
               });
}

void GENERAL_PROPERTY_PANEL::add_net_label_group(const eda::core::NetLabel& label,
                                                 eda::core::ObjectId id)
{
    auto* label_group = group(tr("网络标签"));
    add_text(label_group, tr("网络名"), QString::fromStdString(label.text), id,
             [](eda::core::Object& value, const QString& text) {
                 const QString trimmed = text.trimmed();
                 if (trimmed.isEmpty()) {
                     return;
                 }
                 std::get<eda::core::NetLabel>(value.entity).text = trimmed.toStdString();
             });

    int quarter = static_cast<int>(std::lround(label.rotation / 90.0));
    quarter = ((quarter % 4) + 4) % 4;
    add_choice(label_group, tr("旋转"), {tr("0°"), tr("90°"), tr("180°"), tr("270°")}, quarter,
               [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::NetLabel>(updated.entity).rotation = index * 90.0;
                   m_editor->update_object(updated);
               });
}

void GENERAL_PROPERTY_PANEL::add_port_group(const eda::core::Port& port, eda::core::ObjectId id)
{
    auto* port_group = group(tr("端口"));
    add_text(port_group, tr("端口名"), QString::fromStdString(port.name), id,
             [](eda::core::Object& value, const QString& text) {
                 const QString trimmed = text.trimmed();
                 if (trimmed.isEmpty()) {
                     return;
                 }
                 std::get<eda::core::Port>(value.entity).name = trimmed.toStdString();
             });

    add_choice(port_group, tr("电气方向"), {tr("输入"), tr("输出"), tr("双向"), tr("无源")},
               static_cast<int>(port.direction), [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::Port>(updated.entity).direction =
                       static_cast<eda::core::PortDirection>(index);
                   m_editor->update_object(updated);
               });

    int quarter = static_cast<int>(std::lround(port.rotation / 90.0));
    quarter = ((quarter % 4) + 4) % 4;
    add_choice(port_group, tr("旋转"), {tr("0°"), tr("90°"), tr("180°"), tr("270°")}, quarter,
               [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::Port>(updated.entity).rotation = index * 90.0;
                   m_editor->update_object(updated);
               });
}

void GENERAL_PROPERTY_PANEL::add_text_entity_group(const eda::core::Text& text,
                                                   eda::core::ObjectId id)
{
    auto* text_group = group(tr("文字"));
    auto* content_item = new QTreeWidgetItem(text_group);
    content_item->setText(0, tr("内容"));
    auto* content = new MultilineTextEdit(m_tree);
    content->setPlainText(QString::fromStdString(text.text));
    content->setTabChangesFocus(true);
    content->setMinimumHeight(64);
    content->setToolTip(tr("支持多行文字；离开编辑框后应用"));
    m_tree->setItemWidget(content_item, 1, content);
    content->on_editing_finished = [this, content, id] {
        const auto* current = m_editor->document().find(id);
        if (!current || !std::holds_alternative<eda::core::Text>(current->entity)) {
            return;
        }
        const QString value = content->toPlainText();
        if (value.trimmed().isEmpty()) {
            return;
        }
        auto updated = *current;
        std::get<eda::core::Text>(updated.entity).text = value.toStdString();
        m_editor->update_object(updated);
    };
    add_choice(text_group, tr("对齐"), {tr("左"), tr("居中"), tr("右")},
               static_cast<int>(text.alignment), [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::Text>(updated.entity).alignment =
                       static_cast<eda::core::TextAlignment>(index);
                   m_editor->update_object(updated);
               });
    add_bool(text_group, tr("粗体"), text.bold, [this, id](bool checked) {
        const auto* current = m_editor->document().find(id);
        if (!current) {
            return;
        }
        auto updated = *current;
        std::get<eda::core::Text>(updated.entity).bold = checked;
        m_editor->update_object(updated);
    });
    add_bool(text_group, tr("斜体"), text.italic, [this, id](bool checked) {
        const auto* current = m_editor->document().find(id);
        if (!current) {
            return;
        }
        auto updated = *current;
        std::get<eda::core::Text>(updated.entity).italic = checked;
        m_editor->update_object(updated);
    });
    add_number(text_group, tr("字高 (mm)"), text.height, id,
               [](eda::core::Object& value, double height) {
                   std::get<eda::core::Text>(value.entity).height = std::max(0.1, height);
               });

    int quarter = static_cast<int>(std::lround(text.rotation / 90.0));
    quarter = ((quarter % 4) + 4) % 4;
    add_choice(text_group, tr("旋转"), {tr("0°"), tr("90°"), tr("180°"), tr("270°")}, quarter,
               [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::Text>(updated.entity).rotation = index * 90.0;
                   m_editor->update_object(updated);
               });
}

void GENERAL_PROPERTY_PANEL::add_sheet_symbol_group(const eda::core::SheetSymbol& symbol,
                                                    eda::core::ObjectId id)
{
    auto* symbol_group = group(tr("图纸符号"));
    // 实例名用于区分同一子图纸的多次实例化。
    add_text(symbol_group, tr("实例名"), QString::fromStdString(symbol.name), id,
             [](eda::core::Object& value, const QString& text) {
                 const QString trimmed = text.trimmed();
                 if (trimmed.isEmpty()) {
                     return;
                 }
                 std::get<eda::core::SheetSymbol>(value.entity).name = trimmed.toStdString();
             });
    add_read_only(symbol_group, tr("子图纸"), QString::fromStdString(symbol.sheet_path));
    add_read_only(symbol_group, tr("子图纸节点 ID"), QString::number(symbol.sheet_id));
    add_read_only(symbol_group, tr("入口数"),
                  QString::number(m_editor->document().children_of(id).size()));
}

void GENERAL_PROPERTY_PANEL::add_sheet_entry_group(const eda::core::SheetEntry& entry,
                                                   eda::core::ObjectId id)
{
    auto* entry_group = group(tr("图纸入口"));
    // 入口名需与子图纸中的端口同名，后续层次网表按名称合并网络。
    add_text(entry_group, tr("入口名"), QString::fromStdString(entry.name), id,
             [](eda::core::Object& value, const QString& text) {
                 const QString trimmed = text.trimmed();
                 if (trimmed.isEmpty()) {
                     return;
                 }
                 std::get<eda::core::SheetEntry>(value.entity).name = trimmed.toStdString();
             });
    add_choice(entry_group, tr("电气方向"), {tr("输入"), tr("输出"), tr("双向"), tr("无源")},
               static_cast<int>(entry.direction), [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::SheetEntry>(updated.entity).direction =
                       static_cast<eda::core::PortDirection>(index);
                   m_editor->update_object(updated);
               });
    add_choice(entry_group, tr("朝向"), pin_orientation_names(),
               static_cast<int>(entry.orientation), [this, id](int index) {
                   const auto* current = m_editor->document().find(id);
                   if (!current) {
                       return;
                   }
                   auto updated = *current;
                   std::get<eda::core::SheetEntry>(updated.entity).orientation =
                       static_cast<eda::core::PinOrientation>(index);
                   m_editor->update_object(updated);
               });
}

void GENERAL_PROPERTY_PANEL::add_bus_group(const eda::core::Bus& bus, eda::core::ObjectId id)
{
    auto* bus_group = group(tr("总线"));
    // 名称可清空；形如 A[7:0] 时网表面板展开 A7..A0 成员清单。
    add_text(bus_group, tr("名称"), QString::fromStdString(bus.name), id,
             [](eda::core::Object& value, const QString& text) {
                 std::get<eda::core::Bus>(value.entity).name = text.trimmed().toStdString();
             });
}
