#include "select_filter_panel.h"

#include <QCheckBox>
#include <QVBoxLayout>
#include <QGridLayout>

SelectionFilter::SelectionFilter(QWidget *parent ) : QWidget(parent)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 5, 5, 5);
    layout->setSpacing(2);

    QCheckBox *cbAll = new QCheckBox("所有项目");
    cbAll->setChecked(true);
    layout->addWidget(cbAll);

    QGridLayout *grid = new QGridLayout();
    grid->setSpacing(5);

    QStringList labels = {"符号", "引脚", "连线", "标签", "图形", "图片", "文本", "其他项目"};

    for (int i = 0; i < labels.size(); ++i)
    {
        QCheckBox *cb = new QCheckBox(labels[i]);
        cb->setChecked(true);
        cb->setStyleSheet("font-size: 12px;");
        grid->addWidget(cb, i / 2, i % 2); // 两列布局
    }

    layout->addLayout(grid);
}