#ifndef HIERARCHY_TREE_PANEL_H
#define HIERARCHY_TREE_PANEL_H

#include <QWidget>
#include <functional>
#include <vector>

class QLabel;
class QTreeWidget;
class QTreeWidgetItem;

// 层次结构树的一行：一个图纸实例。
struct HIERARCHY_TREE_ENTRY {
    qulonglong sheet_id = 0;
    QString instance;   // 实例路径（顶层为空，子图纸形如 "PWR/"）
    QString name;       // 显示名（顶层图纸名或符号实例名）
    QString sheet_path; // 图纸相对路径
    int depth = 0;      // 0 为顶层
    bool missing = false;
    bool active = false;
};

// 层次结构 Dock：按实例展开项目图纸引用关系，双击定位到对应图纸。
class HIERARCHY_TREE_PANEL : public QWidget {
    Q_OBJECT
public:
    using SOURCE = std::function<std::vector<HIERARCHY_TREE_ENTRY>()>;

    explicit HIERARCHY_TREE_PANEL(QWidget* parent = nullptr);

    void set_source(SOURCE source);
    void refresh();

signals:
    // 双击实例：请求打开对应图纸（sheet_id 为项目图纸节点 id）。
    void sheet_activated(qulonglong sheet_id);

private:
    SOURCE m_source;
    QLabel* m_summary = nullptr;
    QTreeWidget* m_tree = nullptr;
};

#endif // HIERARCHY_TREE_PANEL_H
