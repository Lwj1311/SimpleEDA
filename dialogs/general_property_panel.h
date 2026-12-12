#ifndef GENERAL_PROPERTY_PANEL_H
#define GENERAL_PROPERTY_PANEL_H

#include "core/object.h"
#include <QMetaObject>
#include <QString>
#include <QStringList>
#include <QWidget>
#include <functional>
#include <vector>

class EditorController;
class QTreeWidget;
class QTreeWidgetItem;

class GENERAL_PROPERTY_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit GENERAL_PROPERTY_PANEL(EditorController& editor, QWidget* parent = nullptr);
    explicit GENERAL_PROPERTY_PANEL(EditorController* editor, QWidget* parent = nullptr);
    // 切换到另一个文档的编辑器：断开旧信号、连接新信号并立即刷新。
    void bind_editor(EditorController* editor);
    void refresh();

private:
    using NumberSetter = std::function<void(eda::core::Object&, double)>;
    using ColorSetter = std::function<void(eda::core::Object&, std::uint32_t)>;
    using TextSetter = std::function<void(eda::core::Object&, const QString&)>;

    QTreeWidgetItem* group(const QString& name);
    void add_read_only(QTreeWidgetItem* group, const QString& name, const QString& value);
    void add_number(QTreeWidgetItem* group, const QString& name, double value,
                    eda::core::ObjectId id, const NumberSetter& setter);
    void add_color(QTreeWidgetItem* group, const QString& name, std::uint32_t value,
                   eda::core::ObjectId id, const ColorSetter& setter);
    void add_text(QTreeWidgetItem* group, const QString& name, const QString& value,
                  eda::core::ObjectId id, const TextSetter& setter);
    void add_bool(QTreeWidgetItem* group, const QString& name, bool value,
                  const std::function<void(bool)>& callback);
    void add_choice(QTreeWidgetItem* group, const QString& name, const QStringList& options,
                    int current, const std::function<void(int)>& callback);
    void add_component_group(const eda::core::Component& component, eda::core::ObjectId id);
    void add_pin_group(const eda::core::Pin& pin, eda::core::ObjectId id);
    void add_net_label_group(const eda::core::NetLabel& label, eda::core::ObjectId id);
    void add_port_group(const eda::core::Port& port, eda::core::ObjectId id);
    void add_text_entity_group(const eda::core::Text& text, eda::core::ObjectId id);
    void add_bus_group(const eda::core::Bus& bus, eda::core::ObjectId id);
    void add_sheet_symbol_group(const eda::core::SheetSymbol& symbol, eda::core::ObjectId id);
    void add_sheet_entry_group(const eda::core::SheetEntry& entry, eda::core::ObjectId id);

    EditorController* m_editor = nullptr;
    std::vector<QMetaObject::Connection> m_connections;
    QTreeWidget* m_tree = nullptr;
};

#endif
