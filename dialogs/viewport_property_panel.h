#ifndef VIEWPORT_PROPERTY_PANEL_H
#define VIEWPORT_PROPERTY_PANEL_H

#include <QWidget>
#include <QTreeWidget>
#include <QGraphicsView>
#include "property_entry.h" // 假设你的 PROPERTY_ENTRY 定义在这里

class VIEWPORT_STATE_DATA;

class VIEWPORT_PROPERTY_PANEL : public QWidget
{
    Q_OBJECT
public:
    explicit VIEWPORT_PROPERTY_PANEL( QWidget *parent = nullptr);

    // // 当视图发生缩放、平移时，调用此函数刷新面板数值
    // void updateFromView();

    void setData(const VIEWPORT_STATE_DATA& data);

private:
    void setupUi();

    QGraphicsView *m_targetView;
    QTreeWidget *m_treeWidget;

    // 内部创建编辑器的方法（可以复用你之前的逻辑）
    QWidget *createEditor(const PROPERTY_ENTRY &entry);
};

#endif