#ifndef SHEET_SYMBOL_PLACE_ACTION_H
#define SHEET_SYMBOL_PLACE_ACTION_H

#include "base_action.h"
#include "core/object.h"
#include <QString>
#include <cstdint>
#include <utility>
#include <vector>

// 图纸符号放置参数：由主窗口根据项目树与子图纸端口收集。
struct SHEET_SYMBOL_SPEC {
    std::uint64_t sheet_id = 0;   // 目标子图纸的项目节点 id
    QString name;                 // 实例名（默认取子图纸名）
    QString sheet_path;           // 子图纸相对路径（仅展示与容错）
    // 入口清单：入口名 + 电气方向，按顺序沿符号左边框自上而下排列。
    std::vector<std::pair<QString, eda::core::PortDirection>> entries;
};

// 图纸符号放置工具：左键落点放置一个引用子图纸的符号，
// 入口按子图纸端口自动生成，Alt 可自由坐标。
class SHEET_SYMBOL_PLACE_ACTION : public BASE_ACTION {
public:
    SHEET_SYMBOL_PLACE_ACTION(ToolController& owner, SHEET_SYMBOL_SPEC spec);

    void on_activate() override;
    void on_deactivate() override;
    void on_mouse_press(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                        Qt::KeyboardModifiers) override;
    void on_mouse_move(const QPoint&, const eda::core::Point2&, Qt::KeyboardModifiers) override;
    void on_mouse_release(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                          Qt::KeyboardModifiers) override {}
    void on_key_press(QKeyEvent&) override;
    std::vector<PREVIEW_PRIMITIVE> preview() const override;

private:
    [[nodiscard]] eda::core::SheetSymbol make_symbol(const eda::core::Point2& top_left) const;
    [[nodiscard]] std::vector<eda::core::SheetEntry> make_entries(
        const eda::core::SheetSymbol& symbol) const;

    SHEET_SYMBOL_SPEC m_spec;
    eda::core::Point2 m_cursor = eda::core::Point2::Zero();
    bool m_has_cursor = false;
};

#endif // SHEET_SYMBOL_PLACE_ACTION_H
