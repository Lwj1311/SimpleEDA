#ifndef SELECT_FILTER_PANEL_H
#define SELECT_FILTER_PANEL_H

#include <QWidget>
#include <QList>
#include "selection_mask.h"

class QCheckBox;

class SELECTION_FILTER_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit SELECTION_FILTER_PANEL(QWidget* parent = nullptr);

signals:
    void filter_changed(const SELECTION_MASK& mask);

private:
    void update_mask();

    QList<QCheckBox*> m_checkBoxes;
    QCheckBox* m_cbAll = nullptr;
};

#endif
