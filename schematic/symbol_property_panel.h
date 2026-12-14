#ifndef SYMBOL_PROPERTY_PANEL_H
#define SYMBOL_PROPERTY_PANEL_H

// 符号编辑器右侧属性面板：通用字段 + 按类别显示的专属字段
// （普通：位号前缀/同质异质/后缀样式；电源：网络名；端口：方向；图框：入口列表）。

#include "core/symbol_library.h"

#include <QWidget>

class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QTableWidget;

class SYMBOL_PROPERTY_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit SYMBOL_PROPERTY_PANEL(QWidget* parent = nullptr);

    // 装载一个符号定义（不触发 edited）。
    void show_definition(const eda::core::SymbolDefinition& definition);
    // 把当前控件值并回定义。
    [[nodiscard]] eda::core::SymbolDefinition current_definition() const;

signals:
    void edited();

private:
    void build_ui();
    void apply_to_widgets();
    void collect_from_widgets();
    void refresh_row_visibility();
    void add_frame_entry_row(const eda::core::FrameEntry& entry);
    [[nodiscard]] std::vector<eda::core::FrameEntry> read_frame_entries() const;

    eda::core::SymbolDefinition m_definition;
    bool m_updating = false;

    QLabel* m_class_label = nullptr;
    QLineEdit* m_name = nullptr;
    QLineEdit* m_id = nullptr;
    QLineEdit* m_category = nullptr;
    QLineEdit* m_prefix = nullptr;
    QComboBox* m_unit_kind = nullptr;
    QComboBox* m_suffix_style = nullptr;
    QLineEdit* m_value = nullptr;
    QComboBox* m_port_direction = nullptr;
    QTableWidget* m_frame_entries = nullptr;

    QFormLayout* m_form = nullptr;
};

#endif