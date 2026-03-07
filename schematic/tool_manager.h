/*
 * tool_manager.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-08
 * Email: lweijian210@gmail.com
 *
 * Description: Class for managing drawing actions in SimpleEDA application,
 *              including line, circle, arc, polyline, and spline drawing actions.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef TOOL_MANAGER_H
#define TOOL_MANAGER_H

#include <QObject>
#include <QAction>

class SCHEMATIC_CONTEXT;
class BASE_ACTION;

class TOOL_MANAGER : public QObject
{
    Q_OBJECT

public:
    explicit TOOL_MANAGER(QObject* parent = nullptr);
    ~TOOL_MANAGER();

    // 核心接口：获取当前正在工作的 Action（给 Canvas 使用）
    BASE_ACTION* get_current_action() const { return m_current_action.get(); }

    // 切换到特定工具
    void set_current_action(std::unique_ptr<BASE_ACTION> action);

    void on_action_select_triggered();

    //清空函数
    void clear_current_action();

    // Singleton instance access
    static TOOL_MANAGER* instance();

    // Getters for drawing actions
    QAction* get_action_draw_line() const;
    QAction* get_action_draw_circle() const;
    QAction* get_action_draw_arc() const;
    QAction* get_action_draw_polyline() const;
    QAction* get_action_draw_spline() const;
    QAction* get_action_draw_point() const;
    
    // Get drawing mode state
    bool is_drawing_point() const { return m_is_drawing_point; }
    bool is_drawing_line() const { return m_is_drawing_line; }
    
    // Set drawing mode state
    void set_drawing_point(bool state) { m_is_drawing_point = state; }
    void set_drawing_line(bool state) { m_is_drawing_line = state; }

    void set_action_connection();

    void set_schematic_context(SCHEMATIC_CONTEXT* context) {
        m_context = context;
    }
        

private Q_SLOTS:
    void on_action_draw_line_triggered();
    void on_action_draw_circle_triggered();
    void on_action_draw_arc_triggered();
    void on_action_draw_polyline_triggered();
    void on_action_draw_spline_triggered();
    void on_action_draw_point_triggered();

private:
    // Initialize all drawing actions
    void init_actions();

    // Drawing actions
    QAction* m_action_draw_line;    // Draw line action
    QAction* m_action_draw_circle;  // Draw circle action
    QAction* m_action_draw_arc;     // Draw arc action
    QAction* m_action_draw_polyline;// Draw polyline action
    QAction* m_action_draw_spline;  // Draw spline action
    QAction* m_action_draw_point;   // Draw point action

    // Singleton instance
    static TOOL_MANAGER* s_instance;

    // Drawing mode state
    bool m_is_drawing_point;  // Flag to indicate if we're in point drawing mode
    bool m_is_drawing_line;   // Flag to indicate if we're in line drawing mode

    SCHEMATIC_CONTEXT* m_context;

private:
    // 当前活跃的交互逻辑对象
    std::unique_ptr<BASE_ACTION> m_current_action;
};

#endif // TOOL_MANAGER_H
