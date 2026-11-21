/*
 * canvas.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Canvas class for EDA drawing area with light warm color background and canvas-related functionality.
 *
 * Last Modified: 2026-02-08
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef CANVAS_H
#define CANVAS_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <core/core_basic_types.h>


class SCHEMATIC_GRID;
class SCHEMATIC_CONTEXT;

// namespace eda {
// namespace graphics {
//     class CANVAS_COROUTINE_MANAGER;
// }}

// using namespace eda::graphics;

class CANVAS_SHOW : public QOpenGLWidget, protected QOpenGLFunctions
{
    Q_OBJECT
public:
    explicit CANVAS_SHOW(QWidget *parent = nullptr);
    ~CANVAS_SHOW();

    // Set view parameters
    void set_view_parameters(double scale, const POINT2D& offset);

    // Set schematic context
    void set_schematic_context(SCHEMATIC_CONTEXT* context);

    // Update canvas
    void update();

    // Draw grid
    void draw_grid(const MATRIX3D& view_matrix);

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;

    // Mouse event handlers
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    
    // Keyboard event handler
    void keyPressEvent(QKeyEvent *event) override;

    

// //协程
// private:
//     eda::graphics::CANVAS_COROUTINE_MANAGER*  m_coroutine_manager;

private:
    // View properties
    double m_scale;
    POINT2D m_offset;

    // Mouse interaction
    bool m_is_panning;
    QPoint m_last_mouse_pos;
    bool m_is_dragging; // Whether we're dragging selected items

    // Schematic context
    SCHEMATIC_CONTEXT* m_context;

    // Grid
    SCHEMATIC_GRID* m_grid;

    double  mouse_move_sensitivity = 0.5; // Adjust this value to control panning speed
};

#endif // CANVAS_H
