/*
 * schematic_context.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: SCHEMATIC_CONTEXT class for managing Canvas and ViewManager.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef SCHEMATIC_CONTEXT_H
#define SCHEMATIC_CONTEXT_H

#include "include/core/core_basic_types.h"
#include <QString>
#include <selection_mask.h>

class QWidget;
class CANVAS_SHOW;
namespace eda::graphics {
class VIEW_MANAGER;
class SELECTION_MANAGER;
}
using eda::graphics::VIEW_MANAGER;
using eda::graphics::SELECTION_MANAGER;
class RENDERER;
namespace eda::core {
class SCHEMATIC_SCENE;
}
using eda::core::SCHEMATIC_SCENE;

namespace eda::graphics {
class VIEW_ITEM;
}

class STATUS_BAR_MANAGER;
class QPoint;
class GENERAL_PROPERTY_PANEL;
class VIEWPORT_PROPERTY_PANEL;

class SCHEMATIC_CONTEXT
{
public:
    explicit SCHEMATIC_CONTEXT(QWidget* parent = nullptr);
    ~SCHEMATIC_CONTEXT();

    // Get canvas
    CANVAS_SHOW* get_canvas() const;

    // Initialize with canvas (deprecated)
    // void initialize(CANVAS_SHOW* canvas);

    // View manipulation functions
    void zoom_in(const POINT2D& screen_pos);
    void zoom_out(const POINT2D& screen_pos);
    void reset_view();
    void pan(const POINT2D& delta);

    // 当 Canvas 发生鼠标拖拽时，通知 Manager 计算，然后刷新
    void on_canvas_panned(const POINT2D& delta);

    // Get view manager
    VIEW_MANAGER* get_view_manager() const;

    // Get renderer
    RENDERER* get_renderer() const;

    // Get scene
    SCHEMATIC_SCENE* get_scene() const;

    // Get selection manager
    SELECTION_MANAGER* get_selection_manager() const;

    // Get view parameters
    double get_scale() const;
    POINT2D get_offset() const;

    // Set view parameters to canvas
    void set_view_parameters_to_canvas();

    // Render all elements
    void render_all();

    // Get current viewport in world coordinates
    RECT_BOX get_current_viewport_world() const;

    // Coordinate conversion
    POINT2D screen_to_world(const POINT2D& screen_pos) const;

    POINT2D get_internal_pos_from_screen_pos(const QPoint& screen_pos, bool y_reversed = false);

    // Get parent widget
    QWidget* parent() const;

    // 更新状态提示信息
    void update_status_message(const QString& message);

    // 更新坐标显示
    void update_coordinates(const POINT2D& pos);

    // 更新视图管理器信息
    void update_viewport_panel_message();

    //canvas update
    void update_canvas();

    int get_canvas_height();

    //insert item to scene
    void insert_items_to_scene(std::shared_ptr<eda::graphics::VIEW_ITEM> item);

    // 管理选择掩码
    void set_selection_mask(const SELECTION_MASK& mask) { m_mask = mask; }

    const SELECTION_MASK& get_selection_mask() const { return m_mask; }

    GENERAL_PROPERTY_PANEL* get_prop_panel() { return m_prop_panel;}

    void set_prop_panel(GENERAL_PROPERTY_PANEL* prop_panel) { m_prop_panel = prop_panel;}

    void set_viewport_panel( VIEWPORT_PROPERTY_PANEL* panel) { m_view_port_panel = panel;}

private:
    // Create and initialize canvas
    void create_canvas(QWidget* parent);

private:
    // Parent widget
    QWidget* m_parent;

    // Canvas for rendering
    CANVAS_SHOW* m_canvas;

    // View manager for handling pan/zoom
    VIEW_MANAGER* m_view_manager;

    // Renderer for drawing operations
    RENDERER* m_renderer;

    // Scene manager for handling graphics items
    SCHEMATIC_SCENE* m_scene;

    // Selection manager for handling item selection
    SELECTION_MANAGER* m_selection_manager;

    STATUS_BAR_MANAGER* m_status_bar_manager;

    SELECTION_MASK m_mask;

    GENERAL_PROPERTY_PANEL* m_prop_panel;

    VIEWPORT_PROPERTY_PANEL* m_view_port_panel;
};

#endif // SCHEMATIC_CONTEXT_H
