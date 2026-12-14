#ifndef DOCUMENT_CONTEXT_H
#define DOCUMENT_CONTEXT_H

#include "editor_controller.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <cstdint>
#include <utility>

class CANVAS_SHOW;

// 一个图纸的完整上下文：文档状态、撤销栈、文件路径与专属画布。
// 画布生命周期由本对象负责，关闭上下文时一并销毁。
class DOCUMENT_CONTEXT : public QObject {
    Q_OBJECT
public:
    DOCUMENT_CONTEXT(std::uint64_t sheet_id, const QString& display_name,
                     const QString& absolute_path, QObject* parent = nullptr);
    ~DOCUMENT_CONTEXT() override;

    EditorController& editor() { return m_editor; }
    const EditorController& editor() const { return m_editor; }

    CANVAS_SHOW* canvas() const { return m_canvas; }
    void set_canvas(CANVAS_SHOW* canvas);

    std::uint64_t sheet_id() const { return m_sheet_id; }
    QString display_name() const { return m_display_name; }
    void set_display_name(const QString& name);
    QString absolute_path() const { return m_absolute_path; }
    void set_absolute_path(const QString& path);
    bool is_dirty() const { return m_editor.is_dirty(); }
    // 打开时的位号一致性告警；为空表示无问题。
    const QStringList& open_warnings() const { return m_open_warnings; }
    void set_open_warnings(QStringList warnings) { m_open_warnings = std::move(warnings); }
    // 标签页标题：显示名 + 未保存时的星号。
    QString tab_title() const;

signals:
    void title_changed();
    void dirty_changed(bool dirty);

private:
    std::uint64_t m_sheet_id = 0;
    QString m_display_name;
    QString m_absolute_path;
    EditorController m_editor;
    CANVAS_SHOW* m_canvas = nullptr;
    QStringList m_open_warnings;
};

#endif // DOCUMENT_CONTEXT_H
