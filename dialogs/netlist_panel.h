#ifndef NETLIST_PANEL_H
#define NETLIST_PANEL_H

#include "core/object.h"
#include <QList>
#include <QMetaObject>
#include <QWidget>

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

public slots:
    void refresh();

signals:
    // ERC/DRC 结果行被点击：请求主窗口选中并定位到相关对象。
    void objects_activated(const QList<qulonglong>& ids);

private:
    void export_csv();
    void export_bom();
    void show_erc();
    void show_drc();
    QString pin_label(eda::core::ObjectId id) const;

    EditorController* m_editor = nullptr;
    QMetaObject::Connection m_document_connection;
    QLabel* m_summary = nullptr;
    QTreeWidget* m_tree = nullptr;
};

#endif // NETLIST_PANEL_H
