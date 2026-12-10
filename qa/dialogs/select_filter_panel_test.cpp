#include <gtest/gtest.h>

#include "editor_controller.h"
#include "select_filter_panel.h"
#include "tool_manager.h"

#include <QApplication>
#include <QCheckBox>
#include <QString>
#include <variant>

namespace {

using eda::core::Point2;

// 面板内部复选框无公开访问器，按显示文本定位。
QCheckBox* check_box(SELECTION_FILTER_PANEL& panel, const QString& text)
{
    for (auto* box : panel.findChildren<QCheckBox*>()) {
        if (box->text() == text) {
            return box;
        }
    }
    return nullptr;
}

const QStringList& type_names()
{
    static const QStringList names = {
        QStringLiteral("直线"),   QStringLiteral("矩形"),     QStringLiteral("点"),
        QStringLiteral("圆"),     QStringLiteral("圆弧"),     QStringLiteral("折线"),
        QStringLiteral("样条"),   QStringLiteral("器件"),     QStringLiteral("引脚"),
        QStringLiteral("导线"),   QStringLiteral("连接点"),   QStringLiteral("网络标签"),
        QStringLiteral("端口"),   QStringLiteral("总线"),     QStringLiteral("总线入口"),
        QStringLiteral("文字"),
    };
    return names;
}

} // namespace

TEST(SelectFilterPanelTest, DefaultsToAllCheckedWithoutEmitting)
{
    SELECTION_FILTER_PANEL panel;
    int emissions = 0;
    QObject::connect(&panel, &SELECTION_FILTER_PANEL::filter_changed,
                     [&emissions](const SELECTION_MASK&) { ++emissions; });

    // 默认全选：所有类型框与「所有项目」均勾选，构造期不发射信号。
    for (const QString& name : type_names()) {
        auto* box = check_box(panel, name);
        ASSERT_NE(box, nullptr) << name.toStdString();
        EXPECT_TRUE(box->isChecked()) << name.toStdString();
    }
    auto* all = check_box(panel, QStringLiteral("所有项目"));
    ASSERT_NE(all, nullptr);
    EXPECT_TRUE(all->isChecked());
    EXPECT_EQ(emissions, 0);
}

TEST(SelectFilterPanelTest, UncheckingOneTypeEmitsMaskAndClearsAllFlag)
{
    SELECTION_FILTER_PANEL panel;
    SELECTION_MASK last;
    int emissions = 0;
    QObject::connect(&panel, &SELECTION_FILTER_PANEL::filter_changed,
                     [&](const SELECTION_MASK& mask) {
                         last = mask;
                         ++emissions;
                     });

    auto* pin = check_box(panel, QStringLiteral("引脚"));
    ASSERT_NE(pin, nullptr);
    pin->setChecked(false);

    // 单次切换只发射一次；掩码只丢掉引脚，其他类型保持允许。
    ASSERT_EQ(emissions, 1);
    EXPECT_FALSE(last.pin);
    EXPECT_TRUE(last.line);
    EXPECT_TRUE(last.rectangle);
    EXPECT_TRUE(last.point);
    EXPECT_TRUE(last.component);
    // 存在未选中类型时「所有项目」自动取消勾选。
    EXPECT_FALSE(check_box(panel, QStringLiteral("所有项目"))->isChecked());

    // 勾回后「所有项目」恢复勾选。
    pin->setChecked(true);
    ASSERT_EQ(emissions, 2);
    EXPECT_TRUE(last.pin);
    EXPECT_TRUE(check_box(panel, QStringLiteral("所有项目"))->isChecked());
}

TEST(SelectFilterPanelTest, AllFlagDrivesEveryTypeAndEmitsOnce)
{
    SELECTION_FILTER_PANEL panel;
    SELECTION_MASK last;
    int emissions = 0;
    QObject::connect(&panel, &SELECTION_FILTER_PANEL::filter_changed,
                     [&](const SELECTION_MASK& mask) {
                         last = mask;
                         ++emissions;
                     });

    auto* all = check_box(panel, QStringLiteral("所有项目"));
    ASSERT_NE(all, nullptr);

// 取消「所有项目」：所有类型全部取消，仅发射一次。
    all->setChecked(false);
    ASSERT_EQ(emissions, 1);
    EXPECT_FALSE(last.line);
    EXPECT_FALSE(last.rectangle);
    EXPECT_FALSE(last.point);
    EXPECT_FALSE(last.component);
    EXPECT_FALSE(last.pin);
    for (const QString& name : type_names()) {
        EXPECT_FALSE(check_box(panel, name)->isChecked()) << name.toStdString();
    }

    // 重新勾选「所有项目」：五类全部恢复，仍只发射一次。
    all->setChecked(true);
    ASSERT_EQ(emissions, 2);
    EXPECT_TRUE(last.line);
    EXPECT_TRUE(last.rectangle);
    EXPECT_TRUE(last.point);
    EXPECT_TRUE(last.component);
    EXPECT_TRUE(last.pin);
}

TEST(SelectFilterPanelTest, FilterMaskPrunesControllerSelection)
{
    EditorController editor;
    ToolController tools(editor);
    SELECTION_FILTER_PANEL panel;
    // 复刻主窗口连线：筛选器变化直接驱动控制器。
    QObject::connect(&panel, &SELECTION_FILTER_PANEL::filter_changed, &editor,
                     &EditorController::set_filter);

    tools.place_component_at(0, Point2(0.0, 0.0)); // 电阻：1 器件 + 2 引脚
    editor.select_all();
    ASSERT_EQ(editor.selected_ids().size(), 3u);

    // 关掉「引脚」：引脚被移出选择，器件保留。
    check_box(panel, QStringLiteral("引脚"))->setChecked(false);
    const auto after_pin = editor.selected_ids();
    ASSERT_EQ(after_pin.size(), 1u);
    const auto* kept = editor.document().find(after_pin.front());
    ASSERT_NE(kept, nullptr);
    EXPECT_TRUE(std::holds_alternative<eda::core::Component>(kept->entity));

    // 再关掉「器件」：选择清空。
    check_box(panel, QStringLiteral("器件"))->setChecked(false);
    EXPECT_TRUE(editor.selected_ids().empty());

    // 恢复全选后重新可选中。
    check_box(panel, QStringLiteral("所有项目"))->setChecked(true);
    editor.select_all();
    EXPECT_EQ(editor.selected_ids().size(), 3u);
}

TEST(SelectFilterPanelTest, NewTypeCheckBoxesMapToMaskFields)
{
    SELECTION_FILTER_PANEL panel;
    SELECTION_MASK last;
    int emissions = 0;
    QObject::connect(&panel, &SELECTION_FILTER_PANEL::filter_changed,
                     [&](const SELECTION_MASK& mask) {
                         last = mask;
                         ++emissions;
                     });

    // 新增的电气/文字类型复选框必须映射到对应字段，而不是被忽略。
    auto* wire = check_box(panel, QStringLiteral("导线"));
    ASSERT_NE(wire, nullptr);
    wire->setChecked(false);
    ASSERT_EQ(emissions, 1);
    EXPECT_FALSE(last.wire);
    EXPECT_TRUE(last.net_label);
    EXPECT_TRUE(last.bus_entry);
    EXPECT_TRUE(last.text);

    auto* text = check_box(panel, QStringLiteral("文字"));
    ASSERT_NE(text, nullptr);
    text->setChecked(false);
    ASSERT_EQ(emissions, 2);
    EXPECT_FALSE(last.wire);
    EXPECT_FALSE(last.text);
    EXPECT_TRUE(last.port);
}
