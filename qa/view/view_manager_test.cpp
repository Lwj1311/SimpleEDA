#include <gtest/gtest.h>

#include "view_manager.h"

#include <QApplication>
#include <cmath>

namespace {

using eda::core::Point2;
using eda::core::Vector2;
using eda::graphics::VIEW_MANAGER;

} // namespace

TEST(ViewManagerTest, ResetViewCentersOriginAtDefaultScale)
{
    VIEW_MANAGER view;
    view.reset_view(800, 600);

    EXPECT_DOUBLE_EQ(view.scale(), 5.0);
    EXPECT_DOUBLE_EQ(view.offset().x(), 400.0);
    EXPECT_DOUBLE_EQ(view.offset().y(), 300.0);

    // 画布中心对应世界原点，与画布拖放的坐标换算假设一致。
    const Point2 origin = view.screen_to_world(Point2(400.0, 300.0));
    EXPECT_NEAR(origin.x(), 0.0, 1e-12);
    EXPECT_NEAR(origin.y(), 0.0, 1e-12);
}

TEST(ViewManagerTest, ScreenAndWorldConversionsAreInverse)
{
    VIEW_MANAGER view;
    view.reset_view(800, 600);
    view.pan(Vector2(37.0, -19.0));
    view.zoom_at(Point2(120.0, 90.0), 1.7);

    // 逐个取点：避免 Eigen 对齐类型数组在栈上的对齐要求。
    const auto check_round_trip = [&view](const Point2& screen) {
        const Point2 world = view.screen_to_world(screen);
        const Point2 back = view.world_to_screen(world);
        EXPECT_NEAR(back.x(), screen.x(), 1e-9);
        EXPECT_NEAR(back.y(), screen.y(), 1e-9);
    };
    check_round_trip(Point2(0.0, 0.0));
    check_round_trip(Point2(527.0, 300.0));
    check_round_trip(Point2(-40.0, 640.0));
}

TEST(ViewManagerTest, PanShiftsOffsetWithoutChangingScale)
{
    VIEW_MANAGER view;
    view.reset_view(800, 600);
    const double scale = view.scale();

    view.pan(Vector2(15.0, -25.0));
    EXPECT_DOUBLE_EQ(view.offset().x(), 415.0);
    EXPECT_DOUBLE_EQ(view.offset().y(), 275.0);
    EXPECT_DOUBLE_EQ(view.scale(), scale);

    // 平移后世界原点随之在屏幕上偏移同样位移。
    const Point2 screen_origin = view.world_to_screen(Point2(0.0, 0.0));
    EXPECT_NEAR(screen_origin.x(), 415.0, 1e-9);
    EXPECT_NEAR(screen_origin.y(), 275.0, 1e-9);
}

TEST(ViewManagerTest, ZoomAtKeepsWorldPointUnderCursor)
{
    VIEW_MANAGER view;
    view.reset_view(800, 600);

    // 光标下的世界点在缩放前后必须保持不变，否则放大时内容会漂移。
    const Point2 cursor(640.0, 180.0);
    const Point2 before = view.screen_to_world(cursor);

    view.zoom_at(cursor, 2.5);
    const Point2 after_zoom_in = view.screen_to_world(cursor);
    EXPECT_NEAR(after_zoom_in.x(), before.x(), 1e-9);
    EXPECT_NEAR(after_zoom_in.y(), before.y(), 1e-9);

    view.zoom_at(cursor, 0.3);
    const Point2 after_zoom_out = view.screen_to_world(cursor);
    EXPECT_NEAR(after_zoom_out.x(), before.x(), 1e-9);
    EXPECT_NEAR(after_zoom_out.y(), before.y(), 1e-9);

    // 缩放倍数应正确累乘：5.0 * 2.5 * 0.3。
    EXPECT_NEAR(view.scale(), 5.0 * 2.5 * 0.3, 1e-9);
}

TEST(ViewManagerTest, ZoomClampsToConfiguredLimits)
{
    VIEW_MANAGER view;
    view.reset_view(800, 600);

    for (int i = 0; i < 40; ++i) {
        view.zoom_in(Point2(400.0, 300.0));
    }
    EXPECT_DOUBLE_EQ(view.scale(), 100.0);

    for (int i = 0; i < 80; ++i) {
        view.zoom_out(Point2(400.0, 300.0));
    }
    EXPECT_DOUBLE_EQ(view.scale(), 0.1);

    // 钳制生效时仍保持光标下的世界点稳定。
    const Point2 cursor(300.0, 220.0);
    const Point2 before = view.screen_to_world(cursor);
    view.zoom_in(cursor);
    const Point2 after = view.screen_to_world(cursor);
    EXPECT_NEAR(after.x(), before.x(), 1e-9);
    EXPECT_NEAR(after.y(), before.y(), 1e-9);
}
