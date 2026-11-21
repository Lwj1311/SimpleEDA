#include "general_property_panel.h"
#include <QVBoxLayout>
#include <QHeaderView>
#include "../schematic/items/view_item.h"
#include <QPushButton>
#include <QColorDialog>
#include <QCheckBox>
#include <QLineEdit>
#include "../view/units.h"
GENERAL_PROPERTY_PANEL::GENERAL_PROPERTY_PANEL(QWidget *parent) : QWidget(parent)
{
    setupUi();
}

void GENERAL_PROPERTY_PANEL::setupUi()
{
    // 1. 设置主布局
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // 2. 初始化 TreeWidget
    m_treeWidget = new QTreeWidget(this);
    m_treeWidget->setColumnCount(2);
    m_treeWidget->setHeaderLabels({"名称", "值"});

    // 3. 优化视觉与交互配置
    m_treeWidget->header()->setStretchLastSection(true);
    m_treeWidget->setColumnWidth(0, 100);
    m_treeWidget->header()->setSectionResizeMode(0, QHeaderView::Interactive);

    // 允许属性面板显示虚线连接符，增强层级感
    m_treeWidget->setRootIsDecorated(true);

    // 设置交替行颜色，方便阅读
    m_treeWidget->setAlternatingRowColors(true);

    // 4. 将 TreeWidget 填满布局
    layout->addWidget(m_treeWidget);
}

void GENERAL_PROPERTY_PANEL::addProperty(QTreeWidgetItem *parent, QString name, QWidget *editor)
{
    QTreeWidgetItem *item = new QTreeWidgetItem(parent);
    item->setText(0, name);
    m_treeWidget->setItemWidget(item, 1, editor);
    // 设置编辑器的一些通用属性，防止撑开行高
    editor->setMaximumHeight(24);
}

void GENERAL_PROPERTY_PANEL::setItems(const std::vector<std::weak_ptr<eda::graphics::VIEW_ITEM>> &item_list)
{
    if (item_list.empty() || item_list.size() > 1)
    {
        m_treeWidget->clear();
        return;
    }
    setItem(item_list.front());
    return;
}

void GENERAL_PROPERTY_PANEL::setItem(std::weak_ptr<eda::graphics::VIEW_ITEM> weak_item)
{
    // 1. 清理旧内容
    m_treeWidget->setUpdatesEnabled(false); // 禁止界面闪烁
    m_treeWidget->clear();

    auto item = weak_item.lock();
    if (!item)
    {
        m_treeWidget->setUpdatesEnabled(true);
        return;
    }

    // 2. 获取该 Item 所有的属性列表
    std::vector<PROPERTY_ENTRY> props = item->getProperties();

    // 3. 按组名分类管理节点
    QMap<QString, QTreeWidgetItem *> groupNodes;

    for (const auto &entry : props)
    {
        // --- 确保分组节点存在 ---
        QTreeWidgetItem *groupItem = groupNodes.value(entry.group);
        if (!groupItem)
        {
            groupItem = new QTreeWidgetItem(m_treeWidget);
            groupItem->setText(0, entry.group);
            // 样式设置：让分组背景略深，区分属性行
            groupItem->setBackground(0, QBrush(QColor(240, 240, 240)));
            groupItem->setBackground(1, QBrush(QColor(240, 240, 240)));
            groupItem->setFirstColumnSpanned(true); // 让分组名跨列显示
            m_treeWidget->expandItem(groupItem);
            groupNodes[entry.group] = groupItem;
        }

        // --- 创建具体的属性行 ---
        QTreeWidgetItem *propertyRow = new QTreeWidgetItem(groupItem);
        propertyRow->setText(0, entry.name);

        // --- 根据类型创建编辑器 ---
        QWidget *editor = createEditor(entry);

        if (editor)
        {
            m_treeWidget->setItemWidget(propertyRow, 1, editor);
        }
    }

    m_treeWidget->setUpdatesEnabled(true);
}

QWidget *GENERAL_PROPERTY_PANEL::createEditor(const PROPERTY_ENTRY &entry)
{
    // 如果没有 setter，说明是只读属性
    if (entry.type == PROP_TYPE::READ_ONLY || !entry.setter)
    {
        QLabel *label = new QLabel(entry.value.toString());
        label->setContentsMargins(5, 0, 0, 0);
        return label;
    }

    switch (entry.type)
    {
    case PROP_TYPE::NUMBER:
    {
        QLineEdit *edit = new QLineEdit();

        // 设置初始值（保留 3 位小数）
        double initialValue = entry.value.toDouble();
        edit->setText(QString::number(initialValue, 'f', 2));

        // 添加校验器：确保只能输入数字、负号和小数点
        QDoubleValidator *validator = new QDoubleValidator(edit);
        validator->setNotation(QDoubleValidator::StandardNotation);
        edit->setValidator(validator);

        // 交互逻辑选择：
        // 对于 TextBox，建议使用 editingFinished（失去焦点或按回车触发）
        // 因为 valueChanged 会在用户输入 "1" 的瞬间触发，导致数据不完整
        QObject::connect(edit, &QLineEdit::editingFinished, [edit, entry]()
                         {
        bool ok;
        double val = edit->text().toDouble(&ok);
        if (ok && entry.setter) {
            entry.setter(QVariant(val));
        } });

        return edit;
    }

    case PROP_TYPE::COLOR:
    {
        // 这里可以做一个带颜色背景的 QPushButton
        QPushButton *btn = new QPushButton();
        uint colorRgba = entry.value.toUInt();
        QColor color = QColor::fromRgba(colorRgba);

        btn->setText(color.name().toUpper());
        btn->setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid gray;")
                               .arg(color.name())
                               .arg(color.lightness() < 128 ? "white" : "black"));

        // connect(btn, &QPushButton::clicked, [entry, btn]()
        //         {
        //         QColor c = QColorDialog::getColor(QColor::fromRgba(entry.value.toUInt()));
        //         if (c.isValid()) {
        //             entry.setter(QVariant(c.rgba()));
        //             // 更新按钮自身颜色
        //             btn->setStyleSheet(QString("background-color: %1;").arg(c.name()));
        //             btn->setText(c.name());
        //         } });

        connect(btn, &QPushButton::clicked, [entry, btn]()
        {
            // 1. 获取初始颜色
            QColor initialColor = QColor::fromRgba(entry.value.toUInt());

            // 2. 关键：添加 QColorDialog::ShowAlphaChannel 标志位
            // 如果你希望在 Windows 上也能看到一致的透明度滑块，建议同时添加 DontUseNativeDialog
            QColor c = QColorDialog::getColor(
                initialColor, 
                nullptr, 
                "选择颜色", 
                QColorDialog::ShowAlphaChannel | QColorDialog::DontUseNativeDialog
            );

            if (c.isValid()) {
    uint rgba = c.rgba();
    entry.setter(QVariant(rgba));

    // 将 0-255 转换为 0.0-1.0
    double alphaPercent = c.alpha() / 255.0;
    
    // 使用 rgba(r, g, b, a) 格式，a 为 0~1 之间的浮点数
    QString rgbaStr = QString("rgba(%1, %2, %3, %4)")
                          .arg(c.red())
                          .arg(c.green())
                          .arg(c.blue())
                          .arg(alphaPercent);
    
    // 关键点：设置 background-color 的同时，建议加上 outline 或明确 border 
    // 确保 alpha 能够穿透到背景
    btn->setStyleSheet(QString("QPushButton { background-color: %1; color: %2; border: 1px solid gray; }")
                           .arg(rgbaStr)
                           .arg(c.lightness() < 128 ? "white" : "black"));
    
    // 显示 8 位 Hex: #AARRGGBB
    btn->setText(QString("#%1").arg(rgba, 8, 16, QChar('0')).toUpper());
}
        });

        return btn;
    }

    case PROP_TYPE::BOOLEAN:
    {
        QCheckBox *cb = new QCheckBox();
        cb->setChecked(entry.value.toBool());
        connect(cb, &QCheckBox::toggled, [entry](bool checked)
                { entry.setter(QVariant(checked)); });
        return cb;
    }

    case PROP_TYPE::LIST:
    {
        QComboBox *combo = new QComboBox();

        // 假设 entry.userData 存储了 QStringList 类型的选项列表
        // 或者通过其他方式获取选项，这里演示从 QVariantList 获取
        if (entry.extraData.has_value())
        {
            QStringList options = entry.extraData->toStringList();
            combo->addItems(options);
        }

        // 设置当前选中项
        QString currentText = entry.value.toString();
        combo->setCurrentText(currentText);

        // 绑定信号
        QObject::connect(combo, &QComboBox::currentTextChanged, [entry](const QString &text)
                         {
        if (entry.setter) {
            entry.setter(QVariant(text));
        } });

        return combo;
    }
    default:
        return new QLabel(entry.value.toString());
    }
}