#include "viewport_property_panel.h"
#include "../view/units.h"
#include <QVBoxLayout>
#include <QTreeWidget>
#include <QPushButton>
#include <QColorDialog>
#include <QCheckBox>
#include <QLineEdit>
#include <QHeaderView>
#include <QLabel>
#include <viewport_state_data.h>
VIEWPORT_PROPERTY_PANEL::VIEWPORT_PROPERTY_PANEL(QWidget *parent) : QWidget(parent)
{
    setupUi();
}

void VIEWPORT_PROPERTY_PANEL::setupUi()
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
    m_treeWidget->setColumnWidth(0, 120);
    m_treeWidget->header()->setSectionResizeMode(0, QHeaderView::Interactive);

    // 允许属性面板显示虚线连接符，增强层级感
    m_treeWidget->setRootIsDecorated(true);

    // 设置交替行颜色，方便阅读
    m_treeWidget->setAlternatingRowColors(true);

    m_treeWidget->setIndentation(15);      // 减小缩进，更现代
    
    // 强制第一列稍微宽一点，并使用更柔和的交替颜色
    m_treeWidget->setStyleSheet(
        "QTreeWidget::item { height: 28px; border-bottom: 1px solid #f0f0f0; }"
        "QTreeWidget::item:selected { background: #e1f5fe; color: black; }"
    );

    // 自动调整行高（关键：解决多行文字被遮挡）
    m_treeWidget->header()->setSectionResizeMode(QHeaderView::ResizeToContents);

    // 4. 将 TreeWidget 填满布局
    layout->addWidget(m_treeWidget);
}

void VIEWPORT_PROPERTY_PANEL::setData(const VIEWPORT_STATE_DATA &data)
{
    if (m_treeWidget == nullptr)
        return;
    m_treeWidget->setUpdatesEnabled(false); // 禁止界面闪烁
    m_treeWidget->clear();

    // 1. 构建属性条目列表 (将 Eigen 数据映射到属性条目)
    std::vector<PROPERTY_ENTRY> entries;

    // --- 画布尺寸 (SIZE2D -> Eigen::Vector2) ---
    entries.push_back({"画布属性", "宽度 (mm)", data.canvasSize.x(), PROP_TYPE::NUMBER});
    entries.push_back({"画布属性", "高度 (mm)", data.canvasSize.y(), PROP_TYPE::NUMBER});

    // --- 视图变换 (REAL, VECTOR2D) ---
    entries.push_back({"视图变换", "缩放比例", QString::fromStdString(data.getZoomString()), PROP_TYPE::READ_ONLY});

    // QString posStr = QString("X:%1, Y:%2").arg(Units::internal_to_mm(data.centerPoint.x()), 0, 'f', 2).arg(Units::internal_to_mm(data.centerPoint.y()), 0, 'f', 2);
    entries.push_back({"视图变换", "中心坐标", QString::fromStdString(data.getCenterPointDescription()), PROP_TYPE::READ_ONLY});

    entries.push_back({"视图变换", "视口大小", QString::fromStdString(data.getViewportDescription()), PROP_TYPE::READ_ONLY});

    // --- 矩阵信息 (TRANSFORM2D) ---
    entries.push_back({"视图变换", "变换矩阵", QString::fromStdString(data.getMatrixDescription()), PROP_TYPE::READ_ONLY});

    // 2. 渲染到 TreeWidget
    QMap<QString, QTreeWidgetItem *> categories;

    QMap<QString, QTreeWidgetItem *> groupNodes;

    for (const auto &entry : entries)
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

QWidget *VIEWPORT_PROPERTY_PANEL::createEditor(const PROPERTY_ENTRY &entry)
{
    if (entry.type == PROP_TYPE::READ_ONLY || !entry.setter)
    {
        QLabel *label = new QLabel(entry.value.toString());
        // label->setStyleSheet("color: gray;"); // 只读属性用灰色区分
        // label->setContentsMargins(5, 0, 0, 0);
        // label->setWordWrap(true);
        label->setWordWrap(true);
    // 使用 CSS 优化：增加内边距，设置字体大小，行高
    label->setStyleSheet(
        "QLabel {"
        "  color: #333333;"      // 深灰色文字
        "  font-size: 11px;"
        "  padding: 4px;"        // 增加内边距
        "  line-height: 1.2;"    // 增加行高
        "}"
    );
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        return label;
    }

    switch (entry.type)
    {
    case PROP_TYPE::NUMBER:
    {
        QLineEdit *edit = new QLineEdit();
        edit->setText(QString::number(entry.value.toDouble(), 'f', 2));
        edit->setFrame(false); // 去掉边框看起来更像属性栏

        connect(edit, &QLineEdit::editingFinished, [edit, entry]()
                {
                bool ok;
                double val = edit->text().toDouble(&ok);
                if (ok) entry.setter(val); });
        return edit;
    }
    default:
        return new QLabel(entry.value.toString());
    }
}