#ifndef SYMBOL_EDITOR_MODEL_H
#define SYMBOL_EDITOR_MODEL_H

// 符号编辑器的数据层：库结构（符号 + section）+ 每个 section 独立编辑上下文。
// 每个 section 天生一份 EditorController，因此撤销栈天然按 section 隔离；
// 切标签页只是切换编辑器，不会清栈。

#include "core/symbol_library.h"
#include "editor_controller.h"

#include <QObject>
#include <QString>
#include <memory>
#include <vector>

class SYMBOL_EDITOR_MODEL : public QObject {
    Q_OBJECT
public:
    struct SectionSlot {
        QString name;
        std::unique_ptr<EditorController> editor;
    };
    struct SymbolSlot {
        eda::core::SymbolDefinition definition;
        std::vector<SectionSlot> sections;
    };

    explicit SYMBOL_EDITOR_MODEL(QObject* parent = nullptr);

    // 整库装载：每个 section 压成独立 Document（Symbol 模式）。
    void load_library(const eda::core::SymbolLibrary& library);
    // 收拢当前编辑态为库结构（保存前调用）。
    [[nodiscard]] eda::core::SymbolLibrary to_library() const;

    [[nodiscard]] int symbol_count() const;
    [[nodiscard]] const eda::core::SymbolDefinition& definition(int symbol_index) const;
    void set_definition(int symbol_index, eda::core::SymbolDefinition definition);

    [[nodiscard]] int section_count(int symbol_index) const;
    [[nodiscard]] QString section_name(int symbol_index, int section_index) const;
    [[nodiscard]] EditorController& section_editor(int symbol_index, int section_index);

    // 符号树四根节点：返回该类别下的符号索引（保持库内顺序）。
    [[nodiscard]] std::vector<int> symbols_of_class(eda::core::SymbolClass symbol_class) const;

    // 库级结构操作：直接改模型并标脏，不进撤销栈。
    int add_symbol(eda::core::SymbolDefinition definition);
    // copy_from >= 0 时复制该 section 的内容，用于“复制单元”。
    void add_section(int symbol_index, int copy_from = -1);
    // 至少保留一个 section；最后一个不允许删除。
    bool remove_section(int symbol_index, int section_index);
    void remove_symbol(int symbol_index);

    [[nodiscard]] bool is_dirty() const;
    // 保存成功后清除结构脏标记与各 section 脏标记（保留撤销栈）。
    void mark_saved();

    [[nodiscard]] QString file_path() const { return m_file_path; }
    void set_file_path(const QString& path) { m_file_path = path; }

signals:
    void structure_changed();
    void dirty_changed();

private:
    [[nodiscard]] QString next_section_name(int symbol_index) const;
    [[nodiscard]] SectionSlot make_section_slot(const eda::core::SymbolSection& section);
    void mark_structure_changed();

    std::vector<SymbolSlot> m_symbols;
    QString m_file_path;
    bool m_structure_dirty = false;
};

#endif