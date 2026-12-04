#include "general_property_panel.h"

#include "editor_controller.h"
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleValidator>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

GENERAL_PROPERTY_PANEL::GENERAL_PROPERTY_PANEL(EditorController& editor, QWidget* parent)
    : QWidget(parent)
    , m_editor(editor)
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
}

void GENERAL_PROPERTY_PANEL::refresh()
{
    m_tree->clear();
    const auto selected = m_editor.selected_ids();
    if (selected.size() != 1) {
        if (!selected.empty()) {
            auto* item = new QTreeWidgetItem(m_tree);
            item->setText(0, tr("已选择 %1 个对象").arg(selected.size()));
            item->setFirstColumnSpanned(true);
        }
        return;
    }

    const auto id = selected.front();
    const auto* object = m_editor.document().find(id);
    if (!object) {
        return;
    }
    auto* basic = group(tr("对象"));
    add_read_only(basic, tr("ID"), QString::number(id.value));
    add_read_only(basic, tr("类型"),
                  QString::fromLatin1(eda::core::type_name(eda::core::type_of(*object)).data()));

    if (const auto* component = std::get_if<eda::core::Component>(&object->entity)) {
        add_component_group(*component, id);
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
    }

    auto* style = group(tr("样式"));
    add_number(style, tr("线宽 (mm)"), object->style.line_width, id,
               [](eda::core::Object& value, double width) { value.style.line_width = std::max(0.0, width); });
    add_color(style, tr("线条颜色"), object->style.stroke_color, id,
              [](eda::core::Object& value, std::uint32_t color) { value.style.stroke_color = color; });
    if (std::holds_alternative<eda::core::Rectangle>(object->entity)) {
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
        const auto* current = m_editor.document().find(id);
        if (!ok || !current) {
            return;
        }
        auto updated = *current;
        setter(updated, value);
        m_editor.update_object(updated);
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
        const auto* current = m_editor.document().find(id);
        if (!current) {
            return;
        }
        auto updated = *current;
        setter(updated, color.rgba());
        m_editor.update_object(updated);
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
        const auto* current = m_editor.document().find(id);
        if (!current) {
            return;
        }
        auto updated = *current;
        setter(updated, edit->text());
        m_editor.update_object(updated);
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
                 for (const auto& [other_id, other] : m_editor.document().objects()) {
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
                   const auto* current = m_editor.document().find(id);
                   if (!current) {
                       return;
                   }
                   const auto* value = std::get_if<eda::core::Component>(&current->entity);
                   if (!value) {
                       return;
                   }
                   m_editor.transform_component(id, index * 90.0, value->mirrored);
               });
    add_bool(component_group, tr("镜像"), component.mirrored, [this, id](bool checked) {
        const auto* current = m_editor.document().find(id);
        if (!current) {
            return;
        }
        const auto* value = std::get_if<eda::core::Component>(&current->entity);
        if (!value) {
            return;
        }
        m_editor.transform_component(id, value->rotation, checked);
    });
    add_read_only(component_group, tr("引脚数"),
                  QString::number(m_editor.document().children_of(id).size()));
}
