#include "select_filter_panel.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <algorithm>

SELECTION_FILTER_PANEL::SELECTION_FILTER_PANEL(QWidget* parent)
    : QWidget(parent)
{
    auto* mainLayout = new QVBoxLayout(this);
    m_cbAll = new QCheckBox(tr("所有项目"), this);
    m_cbAll->setChecked(true);
    mainLayout->addWidget(m_cbAll);

    auto* gridLayout = new QGridLayout;
    const QStringList filters = {tr("直线"), tr("矩形"), tr("点"), tr("器件"), tr("引脚")};
    for (int i = 0; i < filters.size(); ++i) {
        auto* checkBox = new QCheckBox(filters[i], this);
        checkBox->setChecked(true);
        gridLayout->addWidget(checkBox, i / 2, i % 2);
        m_checkBoxes.append(checkBox);
        connect(checkBox, &QCheckBox::toggled, this, [this](bool) {
            const bool all = std::all_of(m_checkBoxes.cbegin(), m_checkBoxes.cend(),
                                         [](const QCheckBox* box) { return box->isChecked(); });
            QSignalBlocker blocker(m_cbAll);
            m_cbAll->setChecked(all);
            update_mask();
        });
    }

    connect(m_cbAll, &QCheckBox::toggled, this, [this](bool checked) {
        for (auto* checkBox : m_checkBoxes) {
            QSignalBlocker blocker(checkBox);
            checkBox->setChecked(checked);
        }
        update_mask();
    });

    mainLayout->addLayout(gridLayout);
    mainLayout->addStretch(1);
}

void SELECTION_FILTER_PANEL::update_mask()
{
    SELECTION_MASK mask;
    mask.line = m_checkBoxes[0]->isChecked();
    mask.rectangle = m_checkBoxes[1]->isChecked();
    mask.point = m_checkBoxes[2]->isChecked();
    mask.component = m_checkBoxes[3]->isChecked();
    mask.pin = m_checkBoxes[4]->isChecked();
    emit filter_changed(mask);
}
