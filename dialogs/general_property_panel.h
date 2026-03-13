#ifndef GENERAL_PROPERTY_PANEL_H
#define GENERAL_PROPERTY_PANEL_H


#ifndef PROPERTY_PANEL_H
#define PROPERTY_PANEL_H

#include <QWidget>
#include <QTreeWidget>
#include <QComboBox>
#include <QSpinBox>
#include <QLabel>

namespace eda::graphics {
    class VIEW_ITEM;
}

class PROPERTY_ENTRY;

class GENERAL_PROPERTY_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit GENERAL_PROPERTY_PANEL(QWidget *parent = nullptr);

    void setItem(std::weak_ptr<eda::graphics::VIEW_ITEM> weak_item);

    void setItems(const std::vector<std::weak_ptr<eda::graphics::VIEW_ITEM>>& item_list);
private:
    void setupUi();
    QTreeWidget *m_treeWidget;

    // 自定义属性项辅助函数
    void addProperty(QTreeWidgetItem *parent, QString name, QWidget *editor);

    

    QWidget* createEditor(const PROPERTY_ENTRY& entry);
};

#endif



#endif