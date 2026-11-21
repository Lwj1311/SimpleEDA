#include "select_filter_panel.h"

#include <QCheckBox>
#include <QVBoxLayout>
#include <QGridLayout>

SELECTION_FILTER_PANEL::SELECTION_FILTER_PANEL(QWidget *parent) : QWidget(parent) {
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 2, 4, 2);
    mainLayout->setSpacing(2);

    m_cbAll = new QCheckBox(tr("所有项目"), this);
    m_cbAll->setChecked(true);
    mainLayout->addWidget(m_cbAll);

    // 连接“全选”逻辑
    connect(m_cbAll, &QCheckBox::stateChanged, this, [this](int state){
        for(auto cb : m_checkBoxes) {
            QSignalBlocker blocker(cb); 
            cb->setChecked(state == Qt::Checked);
        }
        update_mask();
    });

    QGridLayout *gridLayout = new QGridLayout();
    gridLayout->setVerticalSpacing(2); 
    gridLayout->setHorizontalSpacing(10);

    QStringList filters = { tr("符号"), tr("引脚"), tr("连线"), tr("标签"), 
                            tr("图形"), tr("图片"), tr("文本"), tr("其他项目") };

    for (int i = 0; i < filters.size(); ++i) {
        QCheckBox *cb = new QCheckBox(filters[i], this);
        cb->setChecked(true);
        cb->setFixedHeight(20);
        gridLayout->addWidget(cb, i / 2, i % 2);
        
        m_checkBoxes.append(cb); // 保存指针

        // 核心：当单个复选框状态改变时，更新数据
        connect(cb, &QCheckBox::stateChanged, this, &SELECTION_FILTER_PANEL::update_mask);
    }

    mainLayout->addLayout(gridLayout);
    mainLayout->addStretch(1);
}

void SELECTION_FILTER_PANEL::update_mask() {
    SELECTION_MASK mask;
    
    // 假设 m_checkBoxes 按照 filters 列表顺序填充
    mask.all         = m_cbAll->isChecked();
    mask.symbol      = m_checkBoxes[0]->isChecked();
    mask.pin         = m_checkBoxes[1]->isChecked();
    mask.wire        = m_checkBoxes[2]->isChecked();
    mask.label       = m_checkBoxes[3]->isChecked();
    mask.graphic     = m_checkBoxes[4]->isChecked();
    mask.image       = m_checkBoxes[5]->isChecked();
    mask.text        = m_checkBoxes[6]->isChecked();
    mask.other_items = m_checkBoxes[7]->isChecked();

    // 发送信号给 MainWindow 或 ActionsManager
    emit filter_changed(mask);
}