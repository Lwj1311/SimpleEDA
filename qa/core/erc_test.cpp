#include <gtest/gtest.h>

#include "core/erc.h"

using namespace eda::core;

namespace {

Component make_component(const std::string& reference)
{
    Component component;
    component.reference = reference;
    return component;
}

Pin make_pin(const Point2& position, const std::string& number = "1")
{
    Pin pin;
    pin.position = position;
    pin.number = number;
    return pin;
}

} // namespace

TEST(ErcTest, CleanDocumentHasNoViolations)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(0, 0))});
    document.add_component(make_component("R2"), {make_pin(Point2(20, 0))});
    document.add_wire(Wire{Point2(0, 0), Point2(20, 0)}, {});
    EXPECT_TRUE(run_erc(document).empty());
}

TEST(ErcTest, DetectsDuplicateAndMissingReferences)
{
    Document document;
    document.add_component(make_component("R1"), {});
    document.add_component(make_component("R1"), {});
    document.add_component(make_component(""), {});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 2);
    // Error 排在 Warning 前。
    EXPECT_EQ(violations[0].rule, "duplicate_reference");
    EXPECT_EQ(violations[0].severity, ErcSeverity::Error);
    EXPECT_EQ(violations[0].objects.size(), 2);
    EXPECT_EQ(violations[1].rule, "missing_reference");
    EXPECT_EQ(violations[1].severity, ErcSeverity::Warning);
}

TEST(ErcTest, DetectsUnconnectedPin)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(5, 5))});

    const auto violations = run_erc(document);
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations[0].rule, "unconnected_pin");
    EXPECT_EQ(violations[0].severity, ErcSeverity::Warning);
    EXPECT_NE(violations[0].message.find("R1.1"), std::string::npos);
}

TEST(ErcTest, ReportsLabelConflictsAsErrors)
{
    Document document;
    document.add_component(make_component("R1"), {make_pin(Point2(0, 0))});
    document.add_wire(Wire{Point2(0, 0), Point2(10, 0)}, {});
    NetLabel first;
    first.position = Point2(0, 0);
    first.text = "VCC";
    NetLabel second;
    second.position = Point2(10, 0);
    second.text = "GND";
    document.add(Entity{first});
    document.add(Entity{second});

    const auto violations = run_erc(document);
    // 引脚经导线连接到另一节点，不算未连接；但同一网络出现两个标签名。
    ASSERT_EQ(violations.size(), 1);
    EXPECT_EQ(violations[0].rule, "label_conflict");
    EXPECT_EQ(violations[0].severity, ErcSeverity::Error);
}
