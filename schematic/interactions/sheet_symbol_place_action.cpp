#include "sheet_symbol_place_action.h"

#include "editor_controller.h"
#include "snap.h"
#include "tool_manager.h"
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QTimer>
#include <algorithm>

namespace {

eda::core::Style preview_style()
{
    eda::core::Style style;
    style.stroke_color = 0xFF1F4E79;
    style.line_width = 0.2;
    return style;
}

// 符号最小尺寸与入口间距（mm）：入口沿左边框自上而下等距排列。
constexpr double kMinWidth = 40.0;
constexpr double kMinHeight = 15.0;
constexpr double kEntrySpacing = 4.0;
constexpr double kTopMargin = 4.0;
constexpr double kBottomMargin = 2.0;

double symbol_height(std::size_t entry_count)
{
    const double needed =
        kTopMargin + kBottomMargin + kEntrySpacing * static_cast<double>(entry_count);
    return std::max(kMinHeight, needed);
}

} // namespace

SHEET_SYMBOL_PLACE_ACTION::SHEET_SYMBOL_PLACE_ACTION(ToolController& owner,
                                                     SHEET_SYMBOL_SPEC spec)
    : BASE_ACTION(owner)
    , m_spec(std::move(spec))
{
}

void SHEET_SYMBOL_PLACE_ACTION::on_activate()
{
    QGuiApplication::setOverrideCursor(Qt::CrossCursor);
    m_owner.notify_status(QStringLiteral("图纸符号：左键放置（%1，%2 个入口） / Alt 自由坐标 / Esc 退出")
                              .arg(m_spec.name)
                              .arg(static_cast<int>(m_spec.entries.size())));
}

void SHEET_SYMBOL_PLACE_ACTION::on_deactivate()
{
    QGuiApplication::restoreOverrideCursor();
}

eda::core::SheetSymbol SHEET_SYMBOL_PLACE_ACTION::make_symbol(
    const eda::core::Point2& top_left) const
{
    eda::core::SheetSymbol symbol;
    symbol.position = top_left;
    symbol.size = eda::core::Vector2(kMinWidth, symbol_height(m_spec.entries.size()));
    symbol.name = m_spec.name.toStdString();
    symbol.sheet_path = m_spec.sheet_path.toStdString();
    symbol.sheet_id = m_spec.sheet_id;
    return symbol;
}

std::vector<eda::core::SheetEntry> SHEET_SYMBOL_PLACE_ACTION::make_entries(
    const eda::core::SheetSymbol& symbol) const
{
    std::vector<eda::core::SheetEntry> entries;
    entries.reserve(m_spec.entries.size());
    for (std::size_t index = 0; index < m_spec.entries.size(); ++index) {
        eda::core::SheetEntry entry;
        entry.name = m_spec.entries[index].first.toStdString();
        entry.direction = m_spec.entries[index].second;
        // 左边框连接点：自顶部向下等距；orientation 指向符号内部（右）。
        entry.position =
            eda::core::Point2(symbol.position.x(),
                              symbol.position.y() +
                                  (symbol.size.y() - kTopMargin) -
                                  kEntrySpacing * static_cast<double>(index));
        entry.orientation = eda::core::PinOrientation::Right;
        entries.push_back(std::move(entry));
    }
    return entries;
}

void SHEET_SYMBOL_PLACE_ACTION::on_mouse_press(const QPoint&, const eda::core::Point2& point,
                                               Qt::MouseButton button,
                                               Qt::KeyboardModifiers modifiers)
{
    if (button != Qt::LeftButton) {
        return;
    }
    const eda::core::Point2 target = wire_snap::resolve_cursor(
        m_owner.editor().document(), point, m_owner.snap_settings(),
        modifiers.testFlag(Qt::AltModifier));
    const eda::core::SheetSymbol symbol = make_symbol(target);
    const std::vector<eda::core::SheetEntry> entries = make_entries(symbol);
    const eda::core::ObjectId id = m_owner.editor().add_sheet_symbol(symbol, entries);
    if (!id) {
        return;
    }
    m_owner.editor().select_only(id);
    m_owner.notify_status(
        QStringLiteral("已放置图纸符号 %1（双击可下钻到子图纸）").arg(m_spec.name));
    m_owner.refresh();
}

void SHEET_SYMBOL_PLACE_ACTION::on_mouse_move(const QPoint&, const eda::core::Point2& point,
                                              Qt::KeyboardModifiers modifiers)
{
    m_cursor = wire_snap::resolve_cursor(m_owner.editor().document(), point,
                                         m_owner.snap_settings(),
                                         modifiers.testFlag(Qt::AltModifier));
    m_has_cursor = true;
    m_owner.refresh();
}

void SHEET_SYMBOL_PLACE_ACTION::on_key_press(QKeyEvent& event)
{
    if (event.key() == Qt::Key_Escape) {
        ToolController* owner = &m_owner;
        QTimer::singleShot(0, owner, [owner] { owner->activate_select(); });
        event.accept();
    }
}

std::vector<PREVIEW_PRIMITIVE> SHEET_SYMBOL_PLACE_ACTION::preview() const
{
    if (!m_has_cursor) {
        return {};
    }
    const eda::core::SheetSymbol symbol = make_symbol(m_cursor);
    std::vector<PREVIEW_PRIMITIVE> primitives;
    primitives.push_back({eda::core::Entity{symbol}, preview_style()});
    for (const eda::core::SheetEntry& entry : make_entries(symbol)) {
        primitives.push_back({eda::core::Entity{entry}, preview_style()});
    }
    return primitives;
}
