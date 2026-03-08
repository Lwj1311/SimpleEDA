#ifndef GENERAL_PROPERTY_PANEL_H
#define GENERAL_PROPERTY_PANEL_H


#ifndef PROPERTY_PANEL_H
#define PROPERTY_PANEL_H

#include <QWidget>
#include <QTreeWidget>
#include <QComboBox>
#include <QSpinBox>
#include <QLabel>

class GENERAL_PROPERTY_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit GENERAL_PROPERTY_PANEL(QWidget *parent = nullptr);

private:
    void setupUi();
    QTreeWidget *m_treeWidget;

    // 自定义属性项辅助函数
    void addProperty(QTreeWidgetItem *parent, QString name, QWidget *editor);
};

#endif



#endif