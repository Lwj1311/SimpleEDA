#include <gtest/gtest.h>

#include "core/drc.h"

using namespace eda::core;

namespace {

Style wire_style(double width_mm)
{
    Style style;
    style.line_width = width_mm;
    return style;
}

} // namespace

TEST(DrcTest, DefaultConfigConvertsMilToMillimeters)
{
    const DrcConfig config;
    EXPECT_DOUBLE_EQ(config.min_trace_width_mm, 10.0 * 0.0254);
    EXPECT_DOUBLE_EQ(config.min_clearance_mm, 10.0 * 0.0254);
}

TEST(DrcTest, CleanDesignHasNoViolations)
{
    Document document;
    document.add(Wire{Point2(0, 0), Point2(10, 0)}, wire_style(0.3));
    document.add(Wire{Point2(0, 5), Point2(10, 5)}, wire_style(0.3));

    DrcConfig config;
    config.min_trace_width_mm = 0.254;
    config.min_clearance_mm = 0.254;
    EXPECT_TRUE(run_drc(document, config).empty());
}

TEST(DrcTest, DetectsWireWidthBelowMinimum)
{
    Document document;
    const ObjectId thin = document.add(Wire{Point2(0, 0), Point2(10, 0)}, wire_style(0.15)).added.front();

    DrcConfig config;
    config.min_trace_width_mm = 0.254;
    config.min_clearance_mm = 0.0;

    const auto violations = run_drc(document, config);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations.front().rule, "trace_width");
    EXPECT_EQ(violations.front().severity, DrcSeverity::Error);
    ASSERT_EQ(violations.front().objects.size(), 1);
    EXPECT_EQ(violations.front().objects.front(), thin);
}

TEST(DrcTest, DetectsClearanceBelowMinimum)
{
    Document document;
    document.add(Wire{Point2(0, 0), Point2(10, 0)}, wire_style(0.1));
    document.add(Wire{Point2(0, 0.3), Point2(10, 0.3)}, wire_style(0.1));

    DrcConfig config;
    config.min_trace_width_mm = 0.0;
    config.min_clearance_mm = 0.5;

    const auto violations = run_drc(document, config);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations.front().rule, "clearance");
    EXPECT_EQ(violations.front().severity, DrcSeverity::Error);
    EXPECT_EQ(violations.front().objects.size(), 2);
}

TEST(DrcTest, ConnectedWiresDoNotTriggerClearance)
{
    Document document;
    document.add(Wire{Point2(0, 0), Point2(10, 0)}, wire_style(0.1));
    document.add(Wire{Point2(10, 0), Point2(10, 10)}, wire_style(0.1));

    DrcConfig config;
    config.min_trace_width_mm = 0.0;
    config.min_clearance_mm = 1.0;

    // 两条导线共享端点，视为已连接，不检查间距。
    EXPECT_TRUE(run_drc(document, config).empty());
}
