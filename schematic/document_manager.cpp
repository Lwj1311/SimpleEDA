#include "document_manager.h"

#include "tool_manager.h"
#include "view/canvas.h"

#include "core/document_check.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QTabWidget>
#include <algorithm>

namespace {

// 路径去重使用的身份键：优先规范化路径，文件不存在时退回绝对路径。
QString path_identity(const QString& path)
{
    if (path.isEmpty()) {
        return {};
    }
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? info.absoluteFilePath() : canonical;
}

} // namespace

DOCUMENT_MANAGER::DOCUMENT_MANAGER(ToolController& tools, QTabWidget* tabs, QObject* parent)
    : QObject(parent)
    , m_tools(tools)
    , m_tabs(tabs)
{
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) {
        if (m_suppress_tab_signals) {
            return;
        }
        if (DOCUMENT_CONTEXT* context = context_at(index)) {
            activate(context);
        }
    });
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int index) {
        if (DOCUMENT_CONTEXT* context = context_at(index)) {
            close(context, m_tabs->window());
        }
    });
}

DOCUMENT_MANAGER::~DOCUMENT_MANAGER()
{
    m_storage.clear();
    m_contexts.clear();
    m_active = nullptr;
}

DOCUMENT_CONTEXT* DOCUMENT_MANAGER::open_sheet(std::uint64_t sheet_id,
                                               const QString& display_name,
                                               const QString& absolute_path, QString* error)
{
    if (DOCUMENT_CONTEXT* existing = find_by_sheet(sheet_id)) {
        activate(existing);
        return existing;
    }
    if (DOCUMENT_CONTEXT* existing = find_by_path(absolute_path)) {
        activate(existing);
        return existing;
    }
    auto context = std::make_unique<DOCUMENT_CONTEXT>(sheet_id, display_name, absolute_path);
    if (!absolute_path.isEmpty()) {
        if (!context->editor().open_file(absolute_path, error)) {
            return nullptr;
        }
        // 打开即校验位号一致性：库改版/单元重排可能让旧图纸出现越界或重复单元。
        QStringList warnings;
        for (const eda::core::UnitIssue& issue : eda::core::check_units(context->editor().document())) {
            warnings << QString::fromStdString(issue.message);
        }
        context->set_open_warnings(std::move(warnings));
    } else {
        context->editor().new_file();
    }
    attach(std::move(context));
    return m_active;
}

DOCUMENT_CONTEXT* DOCUMENT_MANAGER::create_sheet(std::uint64_t sheet_id,
                                                 const QString& display_name,
                                                 const QString& absolute_path)
{
    if (DOCUMENT_CONTEXT* existing = find_by_sheet(sheet_id)) {
        activate(existing);
        return existing;
    }
    auto context = std::make_unique<DOCUMENT_CONTEXT>(sheet_id, display_name, absolute_path);
    context->editor().new_file();
    if (!absolute_path.isEmpty()) {
        context->editor().set_file_path(absolute_path);
    }
    // 记录上下文指针：attach 会接管所有权。
    DOCUMENT_CONTEXT* raw = context.get();
    attach(std::move(context));
    return raw;
}

DOCUMENT_CONTEXT* DOCUMENT_MANAGER::find_by_sheet(std::uint64_t sheet_id) const
{
    if (sheet_id == 0) {
        return nullptr;
    }
    for (DOCUMENT_CONTEXT* context : m_contexts) {
        if (context->sheet_id() == sheet_id) {
            return context;
        }
    }
    return nullptr;
}

DOCUMENT_CONTEXT* DOCUMENT_MANAGER::find_by_path(const QString& absolute_path) const
{
    const QString identity = path_identity(absolute_path);
    if (identity.isEmpty()) {
        return nullptr;
    }
    for (DOCUMENT_CONTEXT* context : m_contexts) {
        if (path_identity(context->absolute_path()) == identity) {
            return context;
        }
    }
    return nullptr;
}

void DOCUMENT_MANAGER::activate(DOCUMENT_CONTEXT* context)
{
    if (context == nullptr) {
        return;
    }
    const int index = index_of(context);
    if (index < 0) {
        return;
    }
    const bool changed = m_active != context;
    m_active = context;
    if (m_tabs->currentIndex() != index) {
        const QSignalBlocker blocker(m_tabs);
        m_tabs->setCurrentIndex(index);
    }
    if (changed) {
        emit context_activated(context);
    }
}

bool DOCUMENT_MANAGER::save(DOCUMENT_CONTEXT* context, QWidget* dialog_parent, SAVE_MODE mode)
{
    if (context == nullptr) {
        return false;
    }
    QString target = context->absolute_path();
    const bool needs_dialog = mode == SAVE_MODE::SaveAs || target.isEmpty();
    if (needs_dialog) {
        target = QFileDialog::getSaveFileName(dialog_parent, tr("Save Schematic"), target,
                                              tr("SimpleEDA (*.json);;All Files (*)"));
        if (target.isEmpty()) {
            return false;
        }
        if (QFileInfo(target).suffix().isEmpty()) {
            target += QStringLiteral(".json");
        }
    }
    QString error;
    const bool ok = needs_dialog ? context->editor().save_file_as(target, &error)
                                 : context->editor().save_file(&error);
    if (!ok) {
        QMessageBox::critical(dialog_parent, tr("Save Failed"), error);
        return false;
    }
    context->set_absolute_path(target);
    sync_tab_title(context);
    emit context_saved(context);
    return true;
}

bool DOCUMENT_MANAGER::save_all(QWidget* dialog_parent)
{
    const std::vector<DOCUMENT_CONTEXT*> targets = m_contexts;
    for (DOCUMENT_CONTEXT* context : targets) {
        if (!context->is_dirty()) {
            continue;
        }
        if (!save(context, dialog_parent, SAVE_MODE::Save)) {
            return false;
        }
    }
    return true;
}

bool DOCUMENT_MANAGER::close(DOCUMENT_CONTEXT* context, QWidget* dialog_parent)
{
    if (context == nullptr) {
        return true;
    }
    if (context->is_dirty()) {
        const auto choice = QMessageBox::warning(
            dialog_parent, tr("Unsaved Changes"),
            tr("Save changes to \"%1\"?").arg(context->display_name()),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel) {
            return false;
        }
        if (choice == QMessageBox::Save && !save(context, dialog_parent, SAVE_MODE::Save)) {
            return false;
        }
    }
    destroy_context(context);
    return true;
}

bool DOCUMENT_MANAGER::close_all(QWidget* dialog_parent)
{
    return close_many(m_contexts, dialog_parent);
}

bool DOCUMENT_MANAGER::close_many(const std::vector<DOCUMENT_CONTEXT*>& targets,
                                  QWidget* dialog_parent)
{
    // 第一阶段：逐个询问脏文档，任一取消则整体中止，不关闭任何文档。
    const std::vector<DOCUMENT_CONTEXT*> closing = targets;
    std::vector<DOCUMENT_CONTEXT*> to_save;
    for (DOCUMENT_CONTEXT* context : closing) {
        if (!context->is_dirty()) {
            continue;
        }
        const auto choice = QMessageBox::warning(
            dialog_parent, tr("Unsaved Changes"),
            tr("Save changes to \"%1\"?").arg(context->display_name()),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel) {
            return false;
        }
        if (choice == QMessageBox::Save) {
            to_save.push_back(context);
        }
    }
    for (DOCUMENT_CONTEXT* context : to_save) {
        if (!save(context, dialog_parent, SAVE_MODE::Save)) {
            return false;
        }
    }
    // 第二阶段：全部关闭。
    for (DOCUMENT_CONTEXT* context : closing) {
        destroy_context(context);
    }
    return true;
}

void DOCUMENT_MANAGER::attach(std::unique_ptr<DOCUMENT_CONTEXT> context)
{
    DOCUMENT_CONTEXT* raw = context.get();
    auto* canvas = new CANVAS_SHOW(raw->editor(), m_tools);
    raw->set_canvas(canvas);

    connect(raw, &DOCUMENT_CONTEXT::title_changed, this, [this, raw] { sync_tab_title(raw); });
    connect(raw, &DOCUMENT_CONTEXT::dirty_changed, this,
            [this, raw](bool) { emit context_dirty_changed(raw); });

    m_storage.push_back(std::move(context));
    m_contexts.push_back(raw);
    m_tabs->addTab(canvas, raw->tab_title());
    m_tabs->setTabToolTip(m_tabs->indexOf(canvas), raw->absolute_path());
    emit context_opened(raw);
    activate(raw);
}

void DOCUMENT_MANAGER::destroy_context(DOCUMENT_CONTEXT* context)
{
    const int index = index_of(context);
    if (index < 0) {
        return;
    }
    {
        const QSignalBlocker blocker(m_tabs);
        m_tabs->removeTab(index);
    }
    m_contexts.erase(std::remove(m_contexts.begin(), m_contexts.end(), context),
                     m_contexts.end());

    DOCUMENT_CONTEXT* next = nullptr;
    if (!m_contexts.empty()) {
        const std::size_t next_index =
            std::min(static_cast<std::size_t>(std::max(index, 0)), m_contexts.size() - 1);
        next = m_contexts[next_index];
    }

    // 先把活动指针置空，接收方才能在 context_closed 中正确判断“已无活动文档”。
    const bool was_active = m_active == context;
    if (was_active) {
        m_active = nullptr;
    }
    emit context_closed(context);
    const auto owner = std::find_if(m_storage.begin(), m_storage.end(),
                                    [context](const auto& item) { return item.get() == context; });
    if (owner != m_storage.end()) {
        std::unique_ptr<DOCUMENT_CONTEXT> dying = std::move(*owner);
        m_storage.erase(owner);
        dying.reset();
    }
    if (was_active && next != nullptr) {
        activate(next);
    }
}

DOCUMENT_CONTEXT* DOCUMENT_MANAGER::context_at(int tab_index) const
{
    if (tab_index < 0) {
        return nullptr;
    }
    QWidget* page = m_tabs->widget(tab_index);
    for (DOCUMENT_CONTEXT* context : m_contexts) {
        if (context->canvas() == page) {
            return context;
        }
    }
    return nullptr;
}

int DOCUMENT_MANAGER::index_of(const DOCUMENT_CONTEXT* context) const
{
    if (context == nullptr || context->canvas() == nullptr) {
        return -1;
    }
    return m_tabs->indexOf(context->canvas());
}

void DOCUMENT_MANAGER::refresh_tab(DOCUMENT_CONTEXT* context)
{
    sync_tab_title(context);
}

void DOCUMENT_MANAGER::sync_tab_title(DOCUMENT_CONTEXT* context)
{
    const int index = index_of(context);
    if (index < 0) {
        return;
    }
    m_tabs->setTabText(index, context->tab_title());
    m_tabs->setTabToolTip(index, context->absolute_path());
}
