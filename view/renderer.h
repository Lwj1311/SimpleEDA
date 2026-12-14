#ifndef RENDERER_H
#define RENDERER_H

#include "core/document.h"
#include "core/scene.h"
#include "core/selection.h"
#include <QOpenGLFunctions>

class RENDERER : protected QOpenGLFunctions {
public:
    void initialize();
    void set_window_size(int width, int height);
    void begin_frame(const Eigen::Matrix3d& view_matrix);
    void end_frame();

    void render_scene(const eda::core::Document& document, const eda::core::Scene& scene,
                      const eda::core::Selection& selection,
                      const eda::core::Rect2& viewport,
                      const std::vector<eda::core::ObjectId>& hidden = {});
    // 图纸页面底色：在场景之前绘制纸张、装订带与标题栏底色。
    void draw_page_background(const eda::core::Rect2& page, double margin_mm,
                              const eda::core::Rect2& title_block);
    void draw_shape(const eda::core::Entity& entity, const eda::core::Style& style,
                    bool selected = false);

private:
    void fill_rect(const eda::core::Rect2& rect, std::uint32_t rgba);
    void draw_component(const eda::core::Component& component, const eda::core::Style& style,
                        std::uint32_t stroke, bool selected);
    void draw_pin(const eda::core::Pin& pin, const eda::core::Style& style, std::uint32_t stroke);
    void draw_polyline(const std::vector<eda::core::Point2>& points, bool closed,
                       const eda::core::Style& style, std::uint32_t stroke);
    void set_color(std::uint32_t rgba);

    bool m_initialized = false;
    eda::core::Point2 m_screen_size = eda::core::Point2::Zero();
    double m_scale = 1.0;
};

#endif
