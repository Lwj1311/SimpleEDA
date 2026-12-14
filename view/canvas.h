#ifndef CANVAS_H
#define CANVAS_H

#include "core/symbol_library.h"
#include "renderer.h"
#include "schematic_grid.h"
#include "view_manager.h"
#include "viewport_state_data.h"
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QString>
#include <optional>

class EditorController;
class ToolController;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;

// 画布模式：Sheet 画图纸页面（纸张、装订带、图框与标题栏）；
// Symbol 只画符号内容，铺满网格并显示原点十字。
enum class CanvasMode {
    Sheet,
    Symbol,
};

class CANVAS_SHOW : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT
public:
    CANVAS_SHOW(EditorController& editor, ToolController& tools, QWidget* parent = nullptr);

    void zoom_in();
    void zoom_out();
    void reset_view();
    // 把当前图纸的整页图框适配到视口（新建/打开图纸的默认视图）。
    void fit_page();
    void set_canvas_mode(CanvasMode mode);
    [[nodiscard]] CanvasMode canvas_mode() const { return m_mode; }
    // 把文档内容包围盒（+ 余量）适配到视口；空文档按原点 ±20 mm 取景。
    void fit_content();
    // 标题栏显示的图纸名称，由文档上下文同步。
    void set_page_title(const QString& title);
    // 保持缩放，把给定世界矩形中心移到视口中心（ERC/DRC 结果定位）。
    void center_on(const eda::core::Rect2& rect);
    // 图框符号的入口清单：Symbol 模式下叠加显示在边框上。
    void set_frame_entries(std::vector<eda::core::FrameEntry> entries);
    [[nodiscard]] const std::vector<eda::core::FrameEntry>& frame_entries() const {
        return m_frame_entries;
    }
    VIEWPORT_STATE_DATA viewport_state() const;

signals:
    void coordinates_changed(double x_mm, double y_mm);
    void view_changed();
    // 双击图纸符号：请求打开其引用的子图纸（sheet_id 为项目图纸节点 id）。
    void sheet_symbol_activated(qulonglong sheet_id);

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int width, int height) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    eda::core::Point2 screen_point(const QPoint& point) const;
    eda::core::Point2 world_point(const QPoint& point) const;
    eda::core::Rect2 viewport_rect() const;
    // 网络标签/端口/总线名字/装饰文字使用 QPainter 叠加在 OpenGL 场景之上，
    // 含工具预览中的文字；hidden 中的对象（如拖动原对象）跳过，避免重影。
    void draw_annotations(const std::vector<eda::core::ObjectId>& hidden);
    // 更新/绘制当前光标吸附到的引脚高亮。
    void update_snap_highlight(const QPoint& pos, Qt::KeyboardModifiers modifiers);
    void draw_snap_highlight();
    // 绘制当前图纸幅面对应的图框与标题栏。
    void draw_page_frame();
    // 符号模式下的原点十字与小圆。
    void draw_origin_marker();
    // 图框符号的入口标记（贴边刻度 + 名称），按 frame_entry_point 换算。
    void draw_frame_entries();

    EditorController& m_editor;
    ToolController& m_tools;
    eda::graphics::VIEW_MANAGER m_view;
    RENDERER m_renderer;
    SCHEMATIC_GRID m_grid;
    bool m_is_panning = false;
    // 处于“整页适配”状态时，每次视口变化都重新适配图框；
    // 用户一旦缩放/平移即退出该状态。
    bool m_auto_fit = true;
    QPoint m_last_mouse_pos;
    // 图框标题栏中的图纸名称。
    QString m_page_title;
    CanvasMode m_mode = CanvasMode::Sheet;
    // 图框符号的入口清单（仅 Symbol 模式绘制）。
    std::vector<eda::core::FrameEntry> m_frame_entries;
    // 光标当前吸附到的引脚位置（用于高亮），未吸附时为空。
    std::optional<eda::core::Point2> m_snap_pin_point;
};

#endif
