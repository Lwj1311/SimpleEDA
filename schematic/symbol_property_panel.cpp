#include "symbol_property_panel.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <utility>

using eda::core::FrameEdge;
using eda::core::FrameEntry;
using eda::core::PortDirection;
using eda::core::SectionSuffixStyle;
using eda::core::SymbolClass;
using eda::core::SymbolDefinition;
using eda::core::UnitKind;

namespace {

QString class_text(SymbolClass symbol_class)
{
    switch (symbol_class) {
    case SymbolClass::Part:
        return QObject::tr("普通符号");
    case SymbolClass::Power:
        return QObject::tr("电源符号");
    case SymbolClass::Port:
        return QObject::tr("端口符号");
    case SymbolClass::SheetFrame:
        return QObject::tr("图框符号");
    }
    return QObject::tr("普通符号");
}

} // namespace

SYMBOL_PROPERTY_PANEL::SYMBOL_PROPERTY_PANEL(QWidget* parent)
    : QWidget(parent)
{
    build_ui();
}

void SYMBOL_PROPERTY_PANEL::build_ui()
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 6, 6, 6);

    m_class_label = new QLabel(tr("未选择符号"), this);
    m_class_label->setStyleSheet(QStringLiteral("font-weight: 600;"));
    outer->addWidget(m_class_label);

    m_form = new QFormLayout();
    m_form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_name = new QLineEdit(this);
    m_id = new QLineEdit(this);
    m_category = new QLineEdit(this);
    m_prefix = new QLineEdit(this);
    m_value = new QLineEdit(this);

    m_unit_kind = new QComboBox(this);
    m_unit_kind->addItem(tr("同质（各单元图形相同）"), static_cast<int>(UnitKind::Homogeneous));
    m_unit_kind->addItem(tr("异质（各单元图形不同）"), static_cast<int>(UnitKind::Heterogeneous));

    m_suffix_style = new QComboBox(this);
    m_suffix_style->addItem(tr("字母 A/B/C"),
                            static_cast<int>(SectionSuffixStyle::Letter));
    m_suffix_style->addItem(tr("数字 1/2/3"),
                            static_cast<int>(SectionSuffixStyle::Number));

    m_port_direction = new QComboBox(this);
    for (const auto& [direction, label] : {
             std::pair{PortDirection::Input, tr("输入")},
             std::pair{PortDirection::Output, tr("输出")},
             std::pair{PortDirection::Bidirectional, tr("双向")},
             std::pair{PortDirection::Passive, tr("无源")},
         }) {
        m_port_direction->addItem(label, static_cast<int>(direction));
    }

    m_frame_entries = new QTableWidget(0, 4, this);
    m_frame_entries->setHorizontalHeaderLabels(
        {tr("名称"), tr("方向"), tr("边"), tr("偏移 mm")});
    m_frame_entries->horizontalHeader()->setStretchLastSection(true);
    m_frame_entries->verticalHeader()->setVisible(false);
    m_frame_entries->setMinimumHeight(120);

    m_form->addRow(tr("名称"), m_name);
    m_form->addRow(tr("符号 ID"), m_id);
    m_form->addRow(tr("分类"), m_category);
    m_form->addRow(tr("位号前缀"), m_prefix);
    m_form->addRow(tr("单元类型"), m_unit_kind);
    m_form->addRow(tr("后缀样式"), m_suffix_style);
    m_form->addRow(tr("网络名"), m_value);
    m_form->addRow(tr("端口方向"), m_port_direction);
    m_form->addRow(tr("图框入口"), m_frame_entries);

    outer->addLayout(m_form);

    auto* buttons = new QHBoxLayout();
    auto* add_entry = new QPushButton(tr("添加入口"), this);
    auto* remove_entry = new QPushButton(tr("删除入口"), this);
    buttons->addWidget(add_entry);
    buttons->addWidget(remove_entry);
    buttons->addStretch(1);
    outer->addLayout(buttons);
    outer->addStretch(1);

    connect(add_entry, &QPushButton::clicked, this, [this] {
        FrameEntry entry;
        entry.name = "IO" + std::to_string(m_frame_entries->rowCount() + 1);
        add_frame_entry_row(entry);
        if (!m_updating) {
            collect_from_widgets();
            emit edited();
        }
    });
    connect(remove_entry, &QPushButton::clicked, this, [this] {
        const int row = m_frame_entries->currentRow();
        if (row < 0) {
            return;
        }
        m_frame_entries->removeRow(row);
        if (!m_updating) {
            collect_from_widgets();
            emit edited();
        }
    });

    const auto on_edit = [this] {
        if (m_updating) {
            return;
        }
        collect_from_widgets();
        emit edited();
    };
    connect(m_name, &QLineEdit::textEdited, this, on_edit);
    connect(m_id, &QLineEdit::textEdited, this, on_edit);
    connect(m_category, &QLineEdit::textEdited, this, on_edit);
    connect(m_prefix, &QLineEdit::textEdited, this, on_edit);
    connect(m_value, &QLineEdit::textEdited, this, on_edit);
    connect(m_unit_kind, &QComboBox::currentIndexChanged, this, on_edit);
    connect(m_suffix_style, &QComboBox::currentIndexChanged, this, on_edit);
    connect(m_port_direction, &QComboBox::currentIndexChanged, this, on_edit);
    connect(m_frame_entries, &QTableWidget::cellChanged, this, on_edit);
}

void SYMBOL_PROPERTY_PANEL::show_definition(const SymbolDefinition& definition)
{
    m_definition = definition;
    apply_to_widgets();
}

void SYMBOL_PROPERTY_PANEL::apply_to_widgets()
{
    m_updating = true;

    m_class_label->setText(class_text(m_definition.symbol_class));
    m_name->setText(QString::fromStdString(m_definition.name));
    m_id->setText(QString::fromStdString(m_definition.symbol_id));
    m_category->setText(QString::fromStdString(m_definition.category));
    m_prefix->setText(QString::fromStdString(m_definition.reference_prefix));
    m_value->setText(QString::fromStdString(m_definition.value));
    m_unit_kind->setCurrentIndex(
        m_unit_kind->findData(static_cast<int>(m_definition.unit_kind)));
    m_suffix_style->setCurrentIndex(
        m_suffix_style->findData(static_cast<int>(m_definition.suffix_style)));
    m_port_direction->setCurrentIndex(
        m_port_direction->findData(static_cast<int>(m_definition.port_direction)));

    m_frame_entries->setRowCount(0);
    for (const FrameEntry& entry : m_definition.frame_entries) {
        add_frame_entry_row(entry);
    }

    m_updating = false;
    refresh_row_visibility();
}

void SYMBOL_PROPERTY_PANEL::refresh_row_visibility()
{
    const SymbolClass symbol_class = m_definition.symbol_class;
    const bool is_part = symbol_class == SymbolClass::Part;
    const bool is_power = symbol_class == SymbolClass::Power;
    const bool is_port = symbol_class == SymbolClass::Port;
    const bool is_frame = symbol_class == SymbolClass::SheetFrame;

    m_form->setRowVisible(m_prefix, is_part);
    m_form->setRowVisible(m_unit_kind, is_part);
    m_form->setRowVisible(m_suffix_style, is_part);
    m_form->setRowVisible(m_value, is_power);
    m_form->setRowVisible(m_port_direction, is_port);
    m_form->setRowVisible(m_frame_entries, is_frame);

    // 图框没有引脚，位号前缀对非普通类也无意义；符号 ID 始终只读。
    m_id->setReadOnly(true);
}

void SYMBOL_PROPERTY_PANEL::collect_from_widgets()
{
    m_definition.name = m_name->text().trimmed().toStdString();
    m_definition.symbol_id = m_id->text().trimmed().toStdString();
    m_definition.category = m_category->text().trimmed().toStdString();
    m_definition.reference_prefix = m_prefix->text().trimmed().toStdString();
    if (m_definition.reference_prefix.empty()) {
        m_definition.reference_prefix = "U";
    }
    m_definition.value = m_value->text().trimmed().toStdString();
    m_definition.unit_kind =
        static_cast<UnitKind>(m_unit_kind->currentData().toInt());
    m_definition.suffix_style =
        static_cast<SectionSuffixStyle>(m_suffix_style->currentData().toInt());
    m_definition.port_direction =
        static_cast<PortDirection>(m_port_direction->currentData().toInt());
    m_definition.frame_entries = read_frame_entries();
}

SymbolDefinition SYMBOL_PROPERTY_PANEL::current_definition() const
{
    // 面板只在 edited() 前更新基副本，这里直接返回已收集的结果。
    return m_definition;
}

void SYMBOL_PROPERTY_PANEL::add_frame_entry_row(const FrameEntry& entry)
{
    const bool was_updating = m_updating;
    m_updating = true;
    const int row = m_frame_entries->rowCount();
    m_frame_entries->insertRow(row);

    auto* name = new QLineEdit(QString::fromStdString(entry.name), m_frame_entries);
    auto* direction = new QComboBox(m_frame_entries);
    for (const auto& [value, label] : {
             std::pair{PortDirection::Input, tr("输入")},
             std::pair{PortDirection::Output, tr("输出")},
             std::pair{PortDirection::Bidirectional, tr("双向")},
             std::pair{PortDirection::Passive, tr("无源")},
         }) {
        direction->addItem(label, static_cast<int>(value));
    }
    direction->setCurrentIndex(direction->findData(static_cast<int>(entry.direction)));

    auto* edge = new QComboBox(m_frame_entries);
    for (const auto& [value, label] : {
             std::pair{FrameEdge::Left, tr("左")},
             std::pair{FrameEdge::Right, tr("右")},
             std::pair{FrameEdge::Top, tr("上")},
             std::pair{FrameEdge::Bottom, tr("下")},
         }) {
        edge->addItem(label, static_cast<int>(value));
    }
    edge->setCurrentIndex(edge->findData(static_cast<int>(entry.edge)));

    auto* offset = new QLineEdit(QString::number(entry.offset, 'f', 2), m_frame_entries);

    m_frame_entries->setCellWidget(row, 0, name);
    m_frame_entries->setCellWidget(row, 1, direction);
    m_frame_entries->setCellWidget(row, 2, edge);
    m_frame_entries->setCellWidget(row, 3, offset);

    const auto on_row_edit = [this] {
        if (m_updating) {
            return;
        }
        collect_from_widgets();
        emit edited();
    };
    connect(name, &QLineEdit::textEdited, this, on_row_edit);
    connect(direction, &QComboBox::currentIndexChanged, this, on_row_edit);
    connect(edge, &QComboBox::currentIndexChanged, this, on_row_edit);
    connect(offset, &QLineEdit::textEdited, this, on_row_edit);

    m_updating = was_updating;
}

std::vector<FrameEntry> SYMBOL_PROPERTY_PANEL::read_frame_entries() const
{
    std::vector<FrameEntry> entries;
    entries.reserve(static_cast<std::size_t>(m_frame_entries->rowCount()));
    for (int row = 0; row < m_frame_entries->rowCount(); ++row) {
        auto* name = qobject_cast<QLineEdit*>(m_frame_entries->cellWidget(row, 0));
        auto* direction = qobject_cast<QComboBox*>(m_frame_entries->cellWidget(row, 1));
        auto* edge = qobject_cast<QComboBox*>(m_frame_entries->cellWidget(row, 2));
        auto* offset = qobject_cast<QLineEdit*>(m_frame_entries->cellWidget(row, 3));
        if (name == nullptr || direction == nullptr || edge == nullptr || offset == nullptr) {
            continue;
        }
        FrameEntry entry;
        entry.name = name->text().trimmed().toStdString();
        entry.direction = static_cast<PortDirection>(direction->currentData().toInt());
        entry.edge = static_cast<FrameEdge>(edge->currentData().toInt());
        entry.offset = offset->text().toDouble();
        entries.push_back(std::move(entry));
    }
    return entries;
}