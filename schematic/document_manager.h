#ifndef DOCUMENT_MANAGER_H
#define DOCUMENT_MANAGER_H

#include "document_context.h"

#include <QObject>
#include <QString>
#include <cstdint>
#include <memory>
#include <vector>

class QTabWidget;
class QWidget;
class ToolController;

// 多文档生命周期管理：创建上下文与画布、维护活动文档、关闭与保存流程。
class DOCUMENT_MANAGER : public QObject {
    Q_OBJECT
public:
    enum class SAVE_MODE {
        Save,
        SaveAs,
    };

    DOCUMENT_MANAGER(ToolController& tools, QTabWidget* tabs, QObject* parent = nullptr);
    ~DOCUMENT_MANAGER() override;

    // 打开已存在的图纸文件；同一 sheet_id 或同一绝对路径只会创建一个上下文。
    DOCUMENT_CONTEXT* open_sheet(std::uint64_t sheet_id, const QString& display_name,
                                 const QString& absolute_path, QString* error = nullptr);
    // 创建空白图纸上下文，可预设首次保存路径。
    DOCUMENT_CONTEXT* create_sheet(std::uint64_t sheet_id, const QString& display_name,
                                   const QString& absolute_path);

    [[nodiscard]] DOCUMENT_CONTEXT* find_by_sheet(std::uint64_t sheet_id) const;
    [[nodiscard]] DOCUMENT_CONTEXT* find_by_path(const QString& absolute_path) const;
    [[nodiscard]] DOCUMENT_CONTEXT* active() const { return m_active; }
    [[nodiscard]] const std::vector<DOCUMENT_CONTEXT*>& contexts() const { return m_contexts; }

    void activate(DOCUMENT_CONTEXT* context);
    // 同步标签页标题与 tooltip（文件路径变化后调用）。
    void refresh_tab(DOCUMENT_CONTEXT* context);

    // 关闭单个文档；脏文档先询问保存/不保存/取消，取消返回 false。
    bool close(DOCUMENT_CONTEXT* context, QWidget* dialog_parent);
    // 关闭全部文档；任一取消则整体中止且不关闭任何文档。
    bool close_all(QWidget* dialog_parent);
    // 关闭指定文档集合；同样先统一询问脏文档，避免半完成状态。
    bool close_many(const std::vector<DOCUMENT_CONTEXT*>& targets, QWidget* dialog_parent);
    bool save(DOCUMENT_CONTEXT* context, QWidget* dialog_parent, SAVE_MODE mode);
    bool save_all(QWidget* dialog_parent);

signals:
    void context_opened(DOCUMENT_CONTEXT* context);
    void context_activated(DOCUMENT_CONTEXT* context);
    void context_closed(DOCUMENT_CONTEXT* context);
    void context_dirty_changed(DOCUMENT_CONTEXT* context);
    void context_saved(DOCUMENT_CONTEXT* context);

private:
    void attach(std::unique_ptr<DOCUMENT_CONTEXT> context);
    void destroy_context(DOCUMENT_CONTEXT* context);
    [[nodiscard]] DOCUMENT_CONTEXT* context_at(int tab_index) const;
    [[nodiscard]] int index_of(const DOCUMENT_CONTEXT* context) const;
    void sync_tab_title(DOCUMENT_CONTEXT* context);

    ToolController& m_tools;
    QTabWidget* m_tabs = nullptr;
    std::vector<std::unique_ptr<DOCUMENT_CONTEXT>> m_storage;
    std::vector<DOCUMENT_CONTEXT*> m_contexts;
    DOCUMENT_CONTEXT* m_active = nullptr;
    bool m_suppress_tab_signals = false;
};

#endif // DOCUMENT_MANAGER_H
