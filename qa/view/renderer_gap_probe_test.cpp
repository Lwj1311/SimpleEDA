#include <gtest/gtest.h>

#include "core/object.h"
#include "renderer.h"

#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QPoint>
#include <QSurfaceFormat>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace {

// 离屏渲染探针：在真实 GL 上下文里画一条粗折线，检查拐点处是否有空洞。
// offscreen 平台没有 GL 上下文，直接跳过（ctest 里跳过，手工跑默认平台时生效）。
class RenderProbe {
public:
    bool prepare(int size)
    {
        if (QGuiApplication::platformName() == QStringLiteral("offscreen")) {
            return false;
        }
        QSurfaceFormat format;
        format.setDepthBufferSize(0);
        format.setStencilBufferSize(0);
        m_context.setFormat(format);
        if (!m_context.create()) {
            return false;
        }
        m_surface.setFormat(format);
        m_surface.create();
        if (!m_surface.isValid() || !m_context.makeCurrent(&m_surface)) {
            return false;
        }
        m_size = size;
        m_fbo = std::make_unique<QOpenGLFramebufferObject>(size, size);
        return m_fbo->isValid();
    }

    RENDERER& renderer() { return m_renderer; }

    QImage render(int size, double scale, const std::function<void(RENDERER&)>& draw)
    {
        m_fbo->bind();
        auto* functions = m_context.functions();
        functions->glViewport(0, 0, size, size);
        functions->glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
        functions->glClear(GL_COLOR_BUFFER_BIT);
        m_renderer.set_window_size(size, size);
        Eigen::Matrix3d view = Eigen::Matrix3d::Identity();
        view(0, 0) = scale;
        view(1, 1) = scale;
        view(0, 2) = size * 0.5;
        view(1, 2) = size * 0.5;
        m_renderer.begin_frame(view);
        draw(m_renderer);
        m_renderer.end_frame();
        m_fbo->release();
        return m_fbo->toImage();
    }

    void initialize() { m_renderer.initialize(); }

private:
    int m_size = 0;
    QOpenGLContext m_context;
    QOffscreenSurface m_surface;
    std::unique_ptr<QOpenGLFramebufferObject> m_fbo;
    RENDERER m_renderer;
};

bool is_dark(const QImage& image, int x, int y)
{
    if (x < 0 || y < 0 || x >= image.width() || y >= image.height()) {
        return false;
    }
    const QColor color = image.pixelColor(x, y);
    return color.red() < 128 && color.green() < 128 && color.blue() < 128;
}

// 世界坐标 → 图像坐标（y 轴翻转）。
QPoint image_point(int size, double scale, double world_x, double world_y)
{
    const double screen_x = world_x * scale + size * 0.5;
    const double screen_y = world_y * scale + size * 0.5;
    return QPoint(static_cast<int>(std::lround(screen_x)),
                  static_cast<int>(std::lround(size - screen_y)));
}

TEST(RendererStroke, PolylineCornerIsFilled)
{
    RenderProbe probe;
    if (!probe.prepare(400)) {
        GTEST_SKIP() << "需要真实 OpenGL 上下文，offscreen 平台跳过";
    }
    probe.initialize();
    constexpr int kSize = 400;
    constexpr double kScale = 40.0; // 40 px / mm
    const QImage image = probe.render(kSize, kScale, [](RENDERER& renderer) {
        eda::core::Style style;
        style.line_width = 0.4; // 16 px 粗，任何缝隙都清晰可见
        eda::core::Polyline polyline;
        polyline.points = {eda::core::Point2(-2.0, 0.0), eda::core::Point2(0.0, 0.0),
                           eda::core::Point2(0.0, 2.0)};
        renderer.draw_shape(polyline, style);
    });
    ASSERT_FALSE(image.isNull());
    // 直线段中部必须是实心。
    EXPECT_TRUE(is_dark(image, image_point(kSize, kScale, -1.0, 0.0).x(),
                        image_point(kSize, kScale, -1.0, 0.0).y()));
    // 拐点外侧的斜接区：旧实现（GL_LINE_STRIP）这里是背景色。
    const QPoint outer = image_point(kSize, kScale, 0.12, -0.12);
    EXPECT_TRUE(is_dark(image, outer.x(), outer.y())) << "拐点外侧存在缺口";
    const QPoint corner = image_point(kSize, kScale, 0.0, 0.0);
    EXPECT_TRUE(is_dark(image, corner.x(), corner.y()));
}

TEST(RendererStroke, RectangleCornersAreFilled)
{
    RenderProbe probe;
    if (!probe.prepare(400)) {
        GTEST_SKIP() << "需要真实 OpenGL 上下文，offscreen 平台跳过";
    }
    probe.initialize();
    constexpr int kSize = 400;
    constexpr double kScale = 20.0;
    const QImage image = probe.render(kSize, kScale, [](RENDERER& renderer) {
        eda::core::Style style;
        style.line_width = 0.6;
        eda::core::Rectangle rectangle;
        rectangle.position = eda::core::Point2(-3.0, -2.0);
        rectangle.size = eda::core::Vector2(6.0, 4.0);
        renderer.draw_shape(rectangle, style);
    });
    ASSERT_FALSE(image.isNull());
    const QPoint corner = image_point(kSize, kScale, 3.0, 2.0);
    EXPECT_TRUE(is_dark(image, corner.x(), corner.y()));
    const QPoint outside = image_point(kSize, kScale, 3.24, 2.24);
    EXPECT_TRUE(is_dark(image, outside.x(), outside.y())) << "矩形外角缺口";
}

} // namespace