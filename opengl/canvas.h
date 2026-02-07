/*
 * canvas.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Canvas class for EDA drawing area with light warm color background and canvas-related functionality.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef CANVAS_H
#define CANVAS_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include "../include/core/core_basic_types.h"

class Grid;

class Canvas : public QOpenGLWidget, protected QOpenGLFunctions
{
    Q_OBJECT
public:
    explicit Canvas(QWidget *parent = nullptr);
    ~Canvas();

    // Canvas manipulation functions
    void zoom_in();
    void zoom_out();
    void reset_view();
    void pan(const POINT2D& delta);

    // Getter functions
    double get_scale() const;
    POINT2D get_offset() const;

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int w, int h) override;

    // Mouse event handlers
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    // View properties
    double m_scale;
    POINT2D m_offset;

    // Mouse interaction
    bool m_is_panning;
    QPoint m_last_mouse_pos;

    // Grid
    Grid* m_grid;
};

#endif // CANVAS_H
