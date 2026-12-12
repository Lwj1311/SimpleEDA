#ifndef NETLIST_PANEL_H
#define NETLIST_PANEL_H

#include "core/hierarchical_bom.h"
#include "core/hierarchical_erc.h"
#include "core/hierarchical_netlist.h"
#include "core/object.h"
#include <QList>
#include <QMetaObject>
#include <QWidget>
#include <functional>

class QComboBox;
class QLabel;
class QTreeWidget;
class EditorController;

// 网表 Dock：实时展示 derive_netlist 结果，并提供 CSV 导出、ERC/DRC 检查。
class NETLIST_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit NETLIST_PANEL(EditorController& editor, QWidget* parent = nullptr);
    explicit NETLIST_PANEL(EditorController* editor, QWidget* parent = nullptr);
    // 切换活动文档：断开旧信号、连接新信号并刷新网表。
    void bind_editor(EditorController* editor);
    // 项目层次数据源：由主窗口提供（需要项目上下文）；为空表示不可用。
    struct PROJECT_SOURCE {
        std::function<eda::core::HierarchicalNetlist()> netlist;
        std::function<std::vector<eda::core::HIER_BOM_ROW>()> bom;
        std::function<std::vector<eda::core::HIER_ERC_VIOLATION>()> erc;
    };
    void set_project_source(PROJECT_SOURCE source);

public slots:
    void refresh();

signals:
    // ERC/DRC 结果行被点击：请求主窗口选中并定位到相关对象。
    void objects_activated(const QList<qulonglong>& ids);

private:
    void refresh_hierarchy();
    void export_csv();
    void export_bom();
    void show_erc();
    void show_drc();
    QString pin_label(eda::core::ObjectId id) const;
    [[nodiscard]] bool project_scope() const;

    EditorController* m_editor = nullptr;
    QMetaObject::Connection m_document_connection;
    QComboBox* m_scope = nullptr;
    PROJECT_SOURCE m_project_source;
    QLabel* m_summary = nullptr;
    QTreeWidget* m_tree = nullptr;
};

#endif // NETLIST_PANEL_H
