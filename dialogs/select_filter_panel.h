#ifndef SELECT_FILTER_PANEL_H
#define SELECT_FILTER_PANEL_H

#include <QWidget>
#include <vector>
#include "selection_mask.h"

class QCheckBox;

class SELECTION_FILTER_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit SELECTION_FILTER_PANEL(QWidget* parent = nullptr);

    // 切换文档时同步该文档的选择筛选掩码（不触发 filter_changed）。
    void set_filter(const SELECTION_MASK& mask);

signals:
    void filter_changed(const SELECTION_MASK& mask);

private:
    // 复选框与掩码字段一一对应，避免按控件下标硬编码类型顺序。
    struct FILTER_ENTRY {
        QCheckBox* box = nullptr;
        bool SELECTION_MASK::*member = nullptr;
    };

    void update_mask();

    std::vector<FILTER_ENTRY> m_entries;
    QCheckBox* m_cbAll = nullptr;
};

#endif
