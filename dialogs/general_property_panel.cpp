#include "general_property_panel.h"
#include <QVBoxLayout>
#include <QHeaderView>

GENERAL_PROPERTY_PANEL::GENERAL_PROPERTY_PANEL(QWidget *parent) : QWidget(parent)
{
    setupUi();
}

void GENERAL_PROPERTY_PANEL::setupUi()
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_treeWidget = new QTreeWidget(this);
    m_treeWidget->setColumnCount(2);
    m_treeWidget->setHeaderLabels({"名称", "值"});
    m_treeWidget->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);

    // 1. 添加顶级节点：基础属性
    QTreeWidgetItem *baseGroup = new QTreeWidgetItem(m_treeWidget);
    baseGroup->setText(0, "基础属性");
    baseGroup->setBackground(0, QBrush(Qt::lightGray));
    baseGroup->setBackground(1, QBrush(Qt::lightGray));
    m_treeWidget->expandItem(baseGroup);

    // 2. 添加 线型 (下拉框)
    QComboBox *lineTypeCombo = new QComboBox();
    lineTypeCombo->addItems({"默认", "实线", "虚线"});
    addProperty(baseGroup, "线型", lineTypeCombo);

    // 3. 添加 线宽 (数值框)
    QSpinBox *lineWidthSpin = new QSpinBox();
    lineWidthSpin->setSuffix(" mils");
    lineWidthSpin->setRange(0, 1000);
    addProperty(baseGroup, "线宽", lineWidthSpin);

    // 4. 添加 颜色 (自定义 Label 模拟)
    QLabel *colorLabel = new QLabel();
    colorLabel->setStyleSheet("background-color: #d32323; border: 1px solid gray;");
    colorLabel->setMinimumHeight(20);
    addProperty(baseGroup, "颜色", colorLabel);

    layout->addWidget(m_treeWidget);
}

void GENERAL_PROPERTY_PANEL::addProperty(QTreeWidgetItem *parent, QString name, QWidget *editor)
{
    QTreeWidgetItem *item = new QTreeWidgetItem(parent);
    item->setText(0, name);
    m_treeWidget->setItemWidget(item, 1, editor);
}