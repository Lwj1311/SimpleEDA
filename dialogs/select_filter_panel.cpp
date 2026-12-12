#include "select_filter_panel.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <algorithm>
#include <array>

SELECTION_FILTER_PANEL::SELECTION_FILTER_PANEL(QWidget* parent)
    : QWidget(parent)
{
    auto* mainLayout = new QVBoxLayout(this);
    m_cbAll = new QCheckBox(tr("所有项目"), this);
    m_cbAll->setChecked(true);
    mainLayout->addWidget(m_cbAll);

    struct FILTER_DEFINITION {
        QString label;
        bool SELECTION_MASK::*member;
    };

    // 与 ObjectType 的 19 种实体一一对应，顺序按「几何图形 → 电气实体 → 层次实体 → 文字」排列。
    const std::array<FILTER_DEFINITION, 19> definitions = {{
        {tr("直线"), &SELECTION_MASK::line},
        {tr("矩形"), &SELECTION_MASK::rectangle},
        {tr("点"), &SELECTION_MASK::point},
        {tr("圆"), &SELECTION_MASK::circle},
        {tr("圆弧"), &SELECTION_MASK::arc},
        {tr("折线"), &SELECTION_MASK::polyline},
        {tr("样条"), &SELECTION_MASK::spline},
        {tr("器件"), &SELECTION_MASK::component},
        {tr("引脚"), &SELECTION_MASK::pin},
        {tr("导线"), &SELECTION_MASK::wire},
        {tr("连接点"), &SELECTION_MASK::junction},
        {tr("网络标签"), &SELECTION_MASK::net_label},
        {tr("端口"), &SELECTION_MASK::port},
        {tr("图纸符号"), &SELECTION_MASK::sheet_symbol},
        {tr("图纸入口"), &SELECTION_MASK::sheet_entry},
        {tr("总线"), &SELECTION_MASK::bus},
        {tr("总线入口"), &SELECTION_MASK::bus_entry},
        {tr("空脚标记"), &SELECTION_MASK::no_connect},
        {tr("文字"), &SELECTION_MASK::text},
    }};

    auto* gridLayout = new QGridLayout;
    for (std::size_t i = 0; i < definitions.size(); ++i) {
        auto* checkBox = new QCheckBox(definitions[i].label, this);
        checkBox->setChecked(true);
        gridLayout->addWidget(checkBox, static_cast<int>(i) / 2, static_cast<int>(i) % 2);
        m_entries.push_back(FILTER_ENTRY{checkBox, definitions[i].member});
        connect(checkBox, &QCheckBox::toggled, this, [this](bool) {
            const bool all = std::all_of(m_entries.cbegin(), m_entries.cend(),
                                         [](const FILTER_ENTRY& entry) {
                                             return entry.box->isChecked();
                                         });
            QSignalBlocker blocker(m_cbAll);
            m_cbAll->setChecked(all);
            update_mask();
        });
    }

    connect(m_cbAll, &QCheckBox::toggled, this, [this](bool checked) {
        for (const FILTER_ENTRY& entry : m_entries) {
            QSignalBlocker blocker(entry.box);
            entry.box->setChecked(checked);
        }
        update_mask();
    });

    mainLayout->addLayout(gridLayout);
    mainLayout->addStretch(1);
}

void SELECTION_FILTER_PANEL::set_filter(const SELECTION_MASK& mask)
{
    for (const FILTER_ENTRY& entry : m_entries) {
        const QSignalBlocker blocker(entry.box);
        entry.box->setChecked(mask.*entry.member);
    }
    const bool all = std::all_of(m_entries.cbegin(), m_entries.cend(),
                                 [](const FILTER_ENTRY& entry) { return entry.box->isChecked(); });
    const QSignalBlocker blocker(m_cbAll);
    m_cbAll->setChecked(all);
}

void SELECTION_FILTER_PANEL::update_mask()
{
    SELECTION_MASK mask;
    for (const FILTER_ENTRY& entry : m_entries) {
        mask.*entry.member = entry.box->isChecked();
    }
    emit filter_changed(mask);
}
