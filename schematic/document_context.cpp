#include "document_context.h"

#include "view/canvas.h"

DOCUMENT_CONTEXT::DOCUMENT_CONTEXT(std::uint64_t sheet_id, const QString& display_name,
                                   const QString& absolute_path, QObject* parent)
    : QObject(parent)
    , m_sheet_id(sheet_id)
    , m_display_name(display_name)
    , m_absolute_path(absolute_path)
{
    connect(&m_editor, &EditorController::dirty_changed, this, [this] {
        emit dirty_changed(m_editor.is_dirty());
        emit title_changed();
    });
}

DOCUMENT_CONTEXT::~DOCUMENT_CONTEXT()
{
    delete m_canvas;
    m_canvas = nullptr;
}

void DOCUMENT_CONTEXT::set_canvas(CANVAS_SHOW* canvas)
{
    m_canvas = canvas;
    if (m_canvas != nullptr) {
        m_canvas->set_page_title(m_display_name);
    }
}

void DOCUMENT_CONTEXT::set_display_name(const QString& name)
{
    if (m_display_name == name) {
        return;
    }
    m_display_name = name;
    if (m_canvas != nullptr) {
        m_canvas->set_page_title(name);
    }
    emit title_changed();
}

void DOCUMENT_CONTEXT::set_absolute_path(const QString& path)
{
    m_absolute_path = path;
}

QString DOCUMENT_CONTEXT::tab_title() const
{
    return is_dirty() ? m_display_name + QStringLiteral("*") : m_display_name;
}
