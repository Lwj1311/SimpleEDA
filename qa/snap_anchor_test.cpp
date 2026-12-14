#include "core/document.h"
#include "schematic/interactions/snap.h"

#include <gtest/gtest.h>

namespace {

TEST(SnapAnchorTest, PinPositionIsAnAnchor)
{
    eda::core::Document document;
    eda::core::Component component;
    component.reference = "U1";

    eda::core::Pin pin;
    pin.position = eda::core::Point2(5.0, 2.0);
    pin.number = "1";
    pin.electrical_type = eda::core::PinElectricalType::Passive;
    pin.orientation = eda::core::PinOrientation::Up;
    pin.length = 2.0;

    document.add_component(component, {pin});

    const auto anchor = wire_snap::anchor_point(
        document, eda::core::Point2(5.1, 2.1), 0.5);
    ASSERT_TRUE(anchor.has_value());
    EXPECT_NEAR(anchor->x(), 5.0, 1e-9);
    EXPECT_NEAR(anchor->y(), 2.0, 1e-9);
}

} // namespace
