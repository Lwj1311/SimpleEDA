/*
 * view_item_test.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Comprehensive unit tests for view item classes including
 *              VIEW_ITEM base class and all derived item types.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include <gtest/gtest.h>
#include <memory>
#include "items/view_item.h"
#include "items/line_view_item.h"
#include "items/arc_view_item.h"
#include "items/text_view_item.h"
#include "items/pin_view_item.h"
#include "items/symbol_view_item.h"
#include "items/wire_view_item.h"
// 引入 common_lib 导出的日志管理，输出测试运行时日志
#include "log/log_manager.h"

using namespace eda::graphics;

// ========== VIEW_ITEM 基类测试 ==========

class ViewItemTest : public ::testing::Test {
protected:
    VIEW_ITEM::Ptr viewItem;

    void SetUp() override {
        viewItem = std::make_shared<LINE_VIEW_ITEM>();
    }
};

TEST_F(ViewItemTest, Construction) {
    EXPECT_NE(viewItem, nullptr);
    EXPECT_EQ(viewItem->getType(), TYPE_LINE);
    EXPECT_EQ(viewItem->getId(), 0);
    EXPECT_TRUE(viewItem->isVisible());
    EXPECT_FALSE(viewItem->isSelected());
}

TEST_F(ViewItemTest, StateManagement) {
    // 测试选中状态
    EXPECT_FALSE(viewItem->isSelected());
    viewItem->setSelected(true);
    EXPECT_TRUE(viewItem->isSelected());
    viewItem->setSelected(false);
    EXPECT_FALSE(viewItem->isSelected());

    // 测试高亮状态
    EXPECT_FALSE(viewItem->isHighlighted());
    viewItem->setHighlighted(true);
    EXPECT_TRUE(viewItem->isHighlighted());

    // 测试锁定状态
    EXPECT_FALSE(viewItem->isLocked());
    viewItem->setLocked(true);
    EXPECT_TRUE(viewItem->isLocked());

    // 测试可见状态
    EXPECT_TRUE(viewItem->isVisible());
    viewItem->setVisible(false);
    EXPECT_FALSE(viewItem->isVisible());
}

TEST_F(ViewItemTest, BasicProperties) {
    // 测试ID设置
    viewItem->setId(123);
    EXPECT_EQ(viewItem->getId(), 123);

    // 测试位置设置
    POINT2D pos(10.0, 20.0);
    viewItem->setPosition(pos);
    EXPECT_NEAR(viewItem->getPosition().x(), 10.0, 1e-6);
    EXPECT_NEAR(viewItem->getPosition().y(), 20.0, 1e-6);

    // 测试颜色设置
    viewItem->setStrokeColor(0xFF0000FF);
    EXPECT_EQ(viewItem->getStrokeColor(), 0xFF0000FF);

    viewItem->setFillColor(0x00FF00FF);
    EXPECT_EQ(viewItem->getFillColor(), 0x00FF00FF);

    // 测试线宽设置
    viewItem->setLineWidth(2.5);
    EXPECT_NEAR(viewItem->getLineWidth(), 2.5, 1e-6);
}

TEST_F(ViewItemTest, Translation) {
    viewItem->setPosition(POINT2D(0.0, 0.0));
    VECTOR2D delta(5.0, 10.0);
    viewItem->translate(delta);
    
    EXPECT_NEAR(viewItem->getPosition().x(), 5.0, 1e-6);
    EXPECT_NEAR(viewItem->getPosition().y(), 10.0, 1e-6);
}

TEST_F(ViewItemTest, SharedPtr) {
    auto ptr = viewItem->shared_from_this();
    EXPECT_EQ(ptr, viewItem);
    EXPECT_EQ(ptr.use_count(), 2); // 原始指针和共享指针
}

// ========== LINE_VIEW_ITEM 测试 ==========

class LineViewItemTest : public ::testing::Test {
protected:
    LINE_VIEW_ITEM::Ptr lineItem;

    void SetUp() override {
        lineItem = std::make_shared<LINE_VIEW_ITEM>();
    }
};

TEST_F(LineViewItemTest, Construction) {
    EXPECT_NE(lineItem, nullptr);
    EXPECT_EQ(lineItem->getType(), TYPE_LINE);
}

TEST_F(LineViewItemTest, Endpoints) {
    POINT2D start(0.0, 0.0);
    POINT2D end(10.0, 0.0);
    
    lineItem->setStartPoint(start);
    lineItem->setEndPoint(end);
    
    EXPECT_NEAR(lineItem->getStartPoint().x(), 0.0, 1e-6);
    EXPECT_NEAR(lineItem->getEndPoint().x(), 10.0, 1e-6);
}

TEST_F(LineViewItemTest, Length) {
    lineItem->setStartPoint(POINT2D(0.0, 0.0));
    lineItem->setEndPoint(POINT2D(3.0, 4.0));
    
    REAL length = lineItem->getLength();
    EXPECT_NEAR(length, 5.0, 1e-6); // 3-4-5 直角三角形
}

TEST_F(LineViewItemTest, BoundingBox) {
    lineItem->setStartPoint(POINT2D(0.0, 0.0));
    lineItem->setEndPoint(POINT2D(10.0, 10.0));
    
    POINT2D minBox = lineItem->getBoundingBoxMin();
    POINT2D maxBox = lineItem->getBoundingBoxMax();
    
    EXPECT_LE(minBox.x(), 0.0);
    EXPECT_LE(minBox.y(), 0.0);
    EXPECT_GE(maxBox.x(), 10.0);
    EXPECT_GE(maxBox.y(), 10.0);
}

TEST_F(LineViewItemTest, ContainsPoint) {
    lineItem->setStartPoint(POINT2D(0.0, 0.0));
    lineItem->setEndPoint(POINT2D(10.0, 0.0));
    lineItem->setLineWidth(2.0);
    
    // 线上的点应该被包含
    EXPECT_TRUE(lineItem->containsPoint(POINT2D(5.0, 0.0)));
    
    // 线附近的点应该被包含（考虑线宽）
    EXPECT_TRUE(lineItem->containsPoint(POINT2D(5.0, 0.5)));
}

// ========== ARC_VIEW_ITEM 测试 ==========

class ArcViewItemTest : public ::testing::Test {
protected:
    ARC_VIEW_ITEM::Ptr arcItem;

    void SetUp() override {
        arcItem = std::make_shared<ARC_VIEW_ITEM>();
    }
};

TEST_F(ArcViewItemTest, Construction) {
    EXPECT_NE(arcItem, nullptr);
    EXPECT_EQ(arcItem->getType(), TYPE_ARC);
}

TEST_F(ArcViewItemTest, ArcProperties) {
    POINT2D center(0.0, 0.0);
    REAL radius = 5.0;
    REAL startAngle = 0.0;
    REAL endAngle = PI / 2.0;
    
    arcItem->setArc(center, radius, startAngle, endAngle);
    
    EXPECT_NEAR(arcItem->getCenter().x(), 0.0, 1e-6);
    EXPECT_NEAR(arcItem->getRadius(), 5.0, 1e-6);
    EXPECT_NEAR(arcItem->getStartAngle(), 0.0, 1e-6);
    EXPECT_NEAR(arcItem->getEndAngle(), PI / 2.0, 1e-6);
}

TEST_F(ArcViewItemTest, RadiusValidation) {
    arcItem->setRadius(-5.0); // 负数应该被设置为0
    EXPECT_GE(arcItem->getRadius(), 0.0);
}

TEST_F(ArcViewItemTest, BoundingBox) {
    arcItem->setArc(POINT2D(0.0, 0.0), 5.0, 0.0, PI / 2.0);
    
    POINT2D minBox = arcItem->getBoundingBoxMin();
    POINT2D maxBox = arcItem->getBoundingBoxMax();
    
    EXPECT_LE(minBox.x(), 0.0);
    EXPECT_LE(minBox.y(), 0.0);
}

// ========== TEXT_VIEW_ITEM 测试 ==========

class TextViewItemTest : public ::testing::Test {
protected:
    TEXT_VIEW_ITEM::Ptr textItem;

    void SetUp() override {
        textItem = std::make_shared<TEXT_VIEW_ITEM>();
    }
};

TEST_F(TextViewItemTest, Construction) {
    EXPECT_NE(textItem, nullptr);
    EXPECT_EQ(textItem->getType(), TYPE_TEXT);
}

TEST_F(TextViewItemTest, TextProperties) {
    std::string testText = "Hello World";
    textItem->setText(testText);
    EXPECT_EQ(textItem->getText(), testText);
}

TEST_F(TextViewItemTest, FontSize) {
    textItem->setFontSize(14.0);
    EXPECT_NEAR(textItem->getFontSize(), 14.0, 1e-6);
    
    // 负数应该被设置为最小值
    textItem->setFontSize(-5.0);
    EXPECT_GE(textItem->getFontSize(), 1.0);
}

TEST_F(TextViewItemTest, Alignment) {
    textItem->setHorizontalAlign(TEXT_VIEW_ITEM::HAlign::CENTER);
    EXPECT_EQ(textItem->getHorizontalAlign(), TEXT_VIEW_ITEM::HAlign::CENTER);
    
    textItem->setVerticalAlign(TEXT_VIEW_ITEM::VAlign::MIDDLE);
    EXPECT_EQ(textItem->getVerticalAlign(), TEXT_VIEW_ITEM::VAlign::MIDDLE);
}

// ========== PIN_VIEW_ITEM 测试 ==========

class PinViewItemTest : public ::testing::Test {
protected:
    PIN_VIEW_ITEM::Ptr pinItem;

    void SetUp() override {
        pinItem = std::make_shared<PIN_VIEW_ITEM>();
    }
};

TEST_F(PinViewItemTest, Construction) {
    EXPECT_NE(pinItem, nullptr);
    EXPECT_EQ(pinItem->getType(), TYPE_PIN);
}

TEST_F(PinViewItemTest, PinProperties) {
    pinItem->setPinName("GND");
    EXPECT_EQ(pinItem->getPinName(), "GND");
    
    pinItem->setPinNumber(1);
    EXPECT_EQ(pinItem->getPinNumber(), 1);
}

TEST_F(PinViewItemTest, PinType) {
    pinItem->setPinType(PIN_VIEW_ITEM::PinType::INPUT);
    EXPECT_EQ(pinItem->getPinType(), PIN_VIEW_ITEM::PinType::INPUT);
    
    pinItem->setPinType(PIN_VIEW_ITEM::PinType::OUTPUT);
    EXPECT_EQ(pinItem->getPinType(), PIN_VIEW_ITEM::PinType::OUTPUT);
}

TEST_F(PinViewItemTest, PinShape) {
    pinItem->setPinShape(PIN_VIEW_ITEM::PinShape::CIRCLE);
    EXPECT_EQ(pinItem->getPinShape(), PIN_VIEW_ITEM::PinShape::CIRCLE);
}

TEST_F(PinViewItemTest, PinSize) {
    pinItem->setPinSize(3.0);
    EXPECT_NEAR(pinItem->getPinSize(), 3.0, 1e-6);
    
    // 负数应该被设置为最小值
    pinItem->setPinSize(-1.0);
    EXPECT_GE(pinItem->getPinSize(), 0.1);
}

TEST_F(PinViewItemTest, ConnectionPoint) {
    POINT2D connPoint(5.0, 5.0);
    pinItem->setConnectionPoint(connPoint);
    
    EXPECT_NEAR(pinItem->getConnectionPoint().x(), 5.0, 1e-6);
    EXPECT_NEAR(pinItem->getConnectionPoint().y(), 5.0, 1e-6);
}

// ========== SYMBOL_VIEW_ITEM 测试 ==========

class SymbolViewItemTest : public ::testing::Test {
protected:
    SYMBOL_VIEW_ITEM::Ptr symbolItem;

    void SetUp() override {
        symbolItem = std::make_shared<SYMBOL_VIEW_ITEM>();
    }
};

TEST_F(SymbolViewItemTest, Construction) {
    EXPECT_NE(symbolItem, nullptr);
    EXPECT_EQ(symbolItem->getType(), TYPE_SYMBOL);
}

TEST_F(SymbolViewItemTest, SymbolProperties) {
    symbolItem->setSymbolName("IC1");
    EXPECT_EQ(symbolItem->getSymbolName(), "IC1");
    
    symbolItem->setSymbolValue("LM7805");
    EXPECT_EQ(symbolItem->getSymbolValue(), "LM7805");
}

TEST_F(SymbolViewItemTest, ChildManagement) {
    auto lineChild = std::make_shared<LINE_VIEW_ITEM>();
    symbolItem->addChild(lineChild);
    
    EXPECT_EQ(symbolItem->getChildCount(), 1);
    
    symbolItem->removeChild(lineChild);
    EXPECT_EQ(symbolItem->getChildCount(), 0);
}

TEST_F(SymbolViewItemTest, PinManagement) {
    auto pin1 = std::make_shared<PIN_VIEW_ITEM>();
    pin1->setPinName("VCC");
    pin1->setPinNumber(1);
    
    auto pin2 = std::make_shared<PIN_VIEW_ITEM>();
    pin2->setPinName("GND");
    pin2->setPinNumber(2);
    
    symbolItem->addPin(pin1);
    symbolItem->addPin(pin2);
    
    EXPECT_EQ(symbolItem->getPins().size(), 2);
    EXPECT_NE(symbolItem->getPinByName("VCC"), nullptr);
    EXPECT_NE(symbolItem->getPinByNumber(1), nullptr);
}

TEST_F(SymbolViewItemTest, Rotation) {
    symbolItem->setPosition(POINT2D(0.0, 0.0));
    symbolItem->setRotationAngle(0.0);
    
    symbolItem->rotate(PI / 2.0, POINT2D(0.0, 0.0));
    EXPECT_NEAR(symbolItem->getRotationAngle(), PI / 2.0, 1e-6);
}

TEST_F(SymbolViewItemTest, Mirroring) {
    EXPECT_FALSE(symbolItem->isMirrored());
    symbolItem->setMirrored(true);
    EXPECT_TRUE(symbolItem->isMirrored());
}

// ========== WIRE_VIEW_ITEM 测试 ==========

class WireViewItemTest : public ::testing::Test {
protected:
    WIRE_VIEW_ITEM::Ptr wireItem;

    void SetUp() override {
        wireItem = std::make_shared<WIRE_VIEW_ITEM>();
    }
};

TEST_F(WireViewItemTest, Construction) {
    EXPECT_NE(wireItem, nullptr);
    EXPECT_EQ(wireItem->getType(), TYPE_LINE);
}

TEST_F(WireViewItemTest, PathPoints) {
    wireItem->addPathPoint(POINT2D(0.0, 0.0));
    wireItem->addPathPoint(POINT2D(10.0, 0.0));
    wireItem->addPathPoint(POINT2D(10.0, 10.0));
    
    EXPECT_EQ(wireItem->getPathPoints().size(), 3);
}

TEST_F(WireViewItemTest, TotalLength) {
    wireItem->addPathPoint(POINT2D(0.0, 0.0));
    wireItem->addPathPoint(POINT2D(3.0, 4.0));
    wireItem->addPathPoint(POINT2D(6.0, 4.0));
    
    REAL length = wireItem->getTotalLength();
    REAL expectedLength = 5.0 + 3.0; // 第一段 + 第二段
    EXPECT_NEAR(length, expectedLength, 1e-6);
}

TEST_F(WireViewItemTest, PinConnection) {
    auto pin1 = std::make_shared<PIN_VIEW_ITEM>();
    auto pin2 = std::make_shared<PIN_VIEW_ITEM>();
    
    wireItem->setStartPin(pin1);
    wireItem->setEndPin(pin2);
    
    EXPECT_EQ(wireItem->getStartPin(), pin1);
    EXPECT_EQ(wireItem->getEndPin(), pin2);
}

// ========== Logging test using common_lib's LOG_MANAGER ==========
TEST(LoggingTest, CommonLibLogging) {
    // 初始化日志到 qa_test.log（同时会输出到控制台）
    LOG_MANAGER::instance().init("qa_test.log");
    LOG_INFO("Starting QA logging test: {}","CommonLibLogging");
    LOG_DEBUG("This is a debug message from test.");
    LOG_WARN("This is a warning from test.");
    // 简单断言，确保测试框架正常
    EXPECT_TRUE(true);
}

TEST_F(WireViewItemTest, ClearPathPoints) {
    wireItem->addPathPoint(POINT2D(0.0, 0.0));
    wireItem->addPathPoint(POINT2D(10.0, 0.0));
    
    EXPECT_EQ(wireItem->getPathPoints().size(), 2);
    
    wireItem->clearPathPoints();
    EXPECT_EQ(wireItem->getPathPoints().size(), 0);
}

// ========== 集成测试 ==========

TEST(ViewItemIntegrationTest, SchematicBuild) {
    // 创建一个简单的原理图元素
    auto symbol = std::make_shared<SYMBOL_VIEW_ITEM>();
    symbol->setSymbolName("U1");
    symbol->setSymbolValue("74HC00");
    symbol->setPosition(POINT2D(100.0, 100.0));
    
    // 添加引脚
    for (int i = 0; i < 14; ++i) {
        auto pin = std::make_shared<PIN_VIEW_ITEM>();
        pin->setPinNumber(i + 1);
        pin->setPinName("P" + std::to_string(i + 1));
        symbol->addPin(pin);
    }
    
    EXPECT_EQ(symbol->getPins().size(), 14);
    EXPECT_NE(symbol->getPinByNumber(1), nullptr);
    
    // 添加导线连接
    auto wire = std::make_shared<WIRE_VIEW_ITEM>();
    wire->addPathPoint(POINT2D(150.0, 100.0));
    wire->addPathPoint(POINT2D(200.0, 100.0));
    
    EXPECT_GT(wire->getTotalLength(), 0.0);
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
