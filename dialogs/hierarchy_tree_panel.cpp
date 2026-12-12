#include "hierarchy_tree_panel.h"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <vector>

HIERARCHY_TREE_PANEL::HIERARCHY_TREE_PANEL(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    m_summary = new QLabel(this);
    m_summary->setWordWrap(true);
    layout->addWidget(m_summary);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(1);
    m_tree->setHeaderLabels({tr("图纸实例")});
    m_tree->header()->setStretchLastSection(true);
    m_tree->setAlternatingRowColors(true);
    layout->addWidget(m_tree, 1);

    auto* buttons = new QHBoxLayout;
    auto* refresh_button = new QPushButton(tr("刷新"), this);
    buttons->addWidget(refresh_button);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    connect(refresh_button, &QPushButton::clicked, this, &HIERARCHY_TREE_PANEL::refresh);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem* item, int) {
                if (item == nullptr) {
                    return;
                }
                const QVariant data = item->data(0, Qt::UserRole);
                if (data.isValid() && data.toULongLong() != 0) {
                    emit sheet_activated(data.toULongLong());
                }
            });

    refresh();
}

void HIERARCHY_TREE_PANEL::set_source(SOURCE source)
{
    m_source = std::move(source);
    refresh();
}

void HIERARCHY_TREE_PANEL::refresh()
{
    m_tree->clear();
    if (!m_source) {
        m_summary->setText(tr("层次结构不可用：请先打开一个项目。"));
        return;
    }

    const std::vector<HIERARCHY_TREE_ENTRY> entries = m_source();
    if (entries.empty()) {
        m_summary->setText(tr("项目中没有图纸。"));
        return;
    }

    // 实例清单按深度优先前序排列，用深度栈还原父子关系。
    std::vector<QTreeWidgetItem*> stack;
    QTreeWidgetItem* active_item = nullptr;
    int missing_count = 0;
    int root_count = 0;
    for (const HIERARCHY_TREE_ENTRY& entry : entries) {
        if (entry.depth == 0) {
            ++root_count;
        }
        if (entry.missing) {
            ++missing_count;
        }
        QTreeWidgetItem* item = nullptr;
        if (entry.depth == 0 || stack.empty()) {
            item = new QTreeWidgetItem(m_tree);
            stack.clear();
        } else {
            // 父项为栈中 depth-1 层；先回退到该层，再追加当前实例。
            while (stack.size() > static_cast<std::size_t>(entry.depth)) {
                stack.pop_back();
            }
            item = new QTreeWidgetItem(stack.back());
        }
        while (stack.size() > static_cast<std::size_t>(entry.depth)) {
            stack.pop_back();
        }
        if (stack.size() == static_cast<std::size_t>(entry.depth)) {
            stack.push_back(item);
        }

        QString label = entry.name;
        if (entry.missing) {
            label += tr("（缺失）");
        }
        item->setText(0, label);
        item->setToolTip(0, tr("图纸：%1\n实例路径：%2\n节点 ID：%3")
                                .arg(entry.sheet_path.isEmpty() ? tr("（未保存）")
                                                                : entry.sheet_path,
                                     entry.instance.isEmpty() ? tr("（顶层）") : entry.instance)
                                .arg(entry.sheet_id));
        item->setData(0, Qt::UserRole, QVariant::fromValue<qulonglong>(entry.sheet_id));
        if (entry.missing) {
            item->setForeground(0, QBrush(QColor(0xB0, 0x30, 0x30)));
        }
        if (entry.active) {
            QFont font = item->font(0);
            font.setBold(true);
            item->setFont(0, font);
            active_item = item;
        }
    }
    m_tree->expandAll();
    if (active_item != nullptr) {
        m_tree->setCurrentItem(active_item);
        m_tree->scrollToItem(active_item);
    }

    m_summary->setText(tr("共 %1 个图纸实例、%2 个顶层图纸%3")
                           .arg(static_cast<int>(entries.size()))
                           .arg(root_count)
                           .arg(missing_count == 0
                                    ? QString()
                                    : tr("；%1 个实例的图纸缺失").arg(missing_count)));
}
