#ifndef TOOL_MANAGER_H
#define TOOL_MANAGER_H

#include "core/geometry.h"
#include "snap_settings.h"

#include <QList>
#include <QObject>
#include <QString>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

class QAction;
class BASE_ACTION;
class EditorController;
struct SHEET_SYMBOL_SPEC;

namespace eda::core {
struct SymbolDefinition;
}

class ToolController : public QObject {
    Q_OBJECT
public:
    // 工具动作始终作用于“当前活动文档”，因此编辑器可重定向。
    explicit ToolController(EditorController* editor = nullptr, QObject* parent = nullptr);
    // 兼容单文档调用方：等价于绑定该编辑器的指针。
    explicit ToolController(EditorController& editor, QObject* parent = nullptr);
    ~ToolController() override;

    EditorController& editor() { return *m_editor; }
    EditorController* editor_ptr() const { return m_editor; }
    void set_editor(EditorController* editor);
    BASE_ACTION* current_action() const { return m_current_action.get(); }

    QAction* select_action() const { return m_select; }
    QAction* line_action() const { return m_draw_line; }
    QAction* circle_action() const { return m_draw_circle; }
    QAction* arc_action() const { return m_draw_arc; }
    QAction* polyline_action() const { return m_draw_polyline; }
    QAction* spline_action() const { return m_draw_spline; }
    QAction* rectangle_action() const { return m_draw_rectangle; }
    QAction* point_action() const { return m_draw_point; }
    QAction* wire_action() const { return m_draw_wire; }
    QAction* net_label_action() const { return m_draw_net_label; }
    QAction* text_action() const { return m_draw_text; }
    QAction* port_action() const { return m_place_port; }
    QAction* bus_action() const { return m_draw_bus; }
    QAction* bus_entry_action() const { return m_draw_bus_entry; }
    QAction* no_connect_action() const { return m_no_connect; }
    QAction* orthogonal_action() const { return m_orthogonal; }
    // 符号编辑器专用：引脚放置工具。
    QAction* pin_action() const { return m_place_pin; }
    // 正交走线模式：开启后布线/端点拖拽约束到水平、垂直或 45°。
    bool orthogonal_mode() const;
    const SNAP_SETTINGS& snap_settings() const { return m_snap_settings; }
    void set_snap_settings(const SNAP_SETTINGS& settings);
    void set_grid_size(double grid_size_mm);
    const QList<QAction*>& place_actions() const { return m_place_actions; }

    void activate_select();
    void activate_wire();
    void activate_net_label();
    // 进入引脚放置态（仅符号编辑器）。
    void activate_pin();
    // 装载内置库第 index 个模板并进入放置态。
    void activate_place(int index);
    // 同上，但指定放置的单元索引（异质多单元符号必须指定）。
    void activate_place_section(int index, std::uint32_t section);
    // 在指定世界坐标直接放置（元器件库拖拽落点），并保持连续放置状态。
    // 直接在世界坐标放置第 index 个模板；section 为空表示按同质自动挑单元。
    void place_component_at(int index, const eda::core::Point2& world,
                            std::optional<std::uint32_t> section = std::nullopt);
    // 进入图纸符号放置态：按给定子图纸与入口清单放置层次符号。
    void activate_place_sheet_symbol(const SHEET_SYMBOL_SPEC& spec);
    // 由库符号驱动放置端口：名称与方向取自符号定义。
    void activate_place_port_symbol(const eda::core::SymbolDefinition& symbol);
    // 由库符号驱动放置图框：入口清单取自符号的 frame_entries。
    void activate_place_frame_symbol(const eda::core::SymbolDefinition& symbol,
                                     std::uint64_t sheet_id, const QString& name,
                                     const QString& sheet_path);
    void refresh();
    void notify_status(const QString& message);

    // 符号编辑器工具子集：只保留选择与 7 种图元绘制，隐藏/禁用
    // 布线、网络标签、文字、端口、总线、空脚与器件/图纸符号放置。
    void set_symbol_toolset(bool symbol_mode);
    [[nodiscard]] bool symbol_toolset() const { return m_symbol_toolset; }
    // 符号类别允许的引脚数：0 不限、正整数为上限、-1 表示不支持引脚。
    void set_symbol_pin_limit(int limit) { m_symbol_pin_limit = limit; }
    [[nodiscard]] int symbol_pin_limit() const { return m_symbol_pin_limit; }

signals:
    void update_requested();
    void status_message(const QString& message);
    // 网格/吸附设置发生变化（View 面板与状态栏据此同步）。
    void snap_settings_changed();

private:
    void set_current_action(std::unique_ptr<BASE_ACTION> action);

    EditorController* m_editor = nullptr;
    std::unique_ptr<BASE_ACTION> m_current_action;
    QAction* m_select = nullptr;
    QAction* m_draw_wire = nullptr;
    QAction* m_draw_net_label = nullptr;
    QAction* m_draw_text = nullptr;
    QAction* m_place_port = nullptr;
    QAction* m_draw_bus = nullptr;
    QAction* m_draw_bus_entry = nullptr;
    QAction* m_no_connect = nullptr;
    QAction* m_orthogonal = nullptr;
    QAction* m_place_pin = nullptr;
    QAction* m_draw_line = nullptr;
    QAction* m_draw_circle = nullptr;
    QAction* m_draw_arc = nullptr;
    QAction* m_draw_polyline = nullptr;
    QAction* m_draw_spline = nullptr;
    QAction* m_draw_rectangle = nullptr;
    QAction* m_draw_point = nullptr;
    QList<QAction*> m_place_actions;
    SNAP_SETTINGS m_snap_settings;
    bool m_symbol_toolset = false;
    int m_symbol_pin_limit = 0;
};

#endif
