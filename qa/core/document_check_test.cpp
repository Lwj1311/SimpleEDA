// 打开图纸时的一致性校验：单元越界与重复单元。

#include "core/document_check.h"

#include <gtest/gtest.h>

#include <string>

using namespace eda::core;

namespace {

Component make_unit(const std::string& reference, std::uint32_t section,
                    std::uint32_t section_count, const std::string& symbol = "device.opamp")
{
    Component component;
    component.reference = reference;
    component.value = "OPAMP";
    component.symbol = symbol;
    component.section = section;
    component.section_count = section_count;
    return component;
}

} // namespace

TEST(DocumentCheckTest, CleanMultiUnitDocumentReportsNothing)
{
    Document document;
    document.add_component(make_unit("U1", 0, 2), {});
    document.add_component(make_unit("U1", 1, 2), {});
    document.add_component(make_unit("U2", 0, 1), {});

    EXPECT_TRUE(check_units(document).empty());
}

TEST(DocumentCheckTest, SectionBeyondCountIsReported)
{
    Document document;
    document.add_component(make_unit("U1", 3, 2), {});

    const auto issues = check_units(document);
    ASSERT_EQ(issues.size(), 1u);
    EXPECT_NE(issues.front().message.find("越界"), std::string::npos);
    EXPECT_NE(issues.front().message.find("U1"), std::string::npos);
}

TEST(DocumentCheckTest, DuplicateSectionIsReported)
{
    Document document;
    document.add_component(make_unit("U1", 0, 2), {});
    document.add_component(make_unit("U1", 0, 2), {});

    const auto issues = check_units(document);
    ASSERT_EQ(issues.size(), 1u);
    EXPECT_NE(issues.front().message.find("重复"), std::string::npos);
    // 后缀按 Letter 规则显示为 A。
    EXPECT_NE(issues.front().message.find("A"), std::string::npos);
}

TEST(DocumentCheckTest, SameSectionOfDifferentReferencesIsFine)
{
    Document document;
    document.add_component(make_unit("U1", 0, 2), {});
    document.add_component(make_unit("U2", 0, 2), {});

    EXPECT_TRUE(check_units(document).empty());
}

TEST(DocumentCheckTest, PowerSymbolsAreSkipped)
{
    Document document;
    Component power;
    power.value = "GND";
    document.add_component(power, {});

    EXPECT_TRUE(check_units(document).empty());
}