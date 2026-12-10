#include <gtest/gtest.h>

#include "core/object.h"
#include "editor_controller.h"
#include "general_property_panel.h"
#include "tool_manager.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {

using eda::core::ObjectId;
using eda::core::Point2;

ObjectId find_component_id(const eda::core::Document& document, const std::string& reference)
{
    for (const auto& [id, object] : document.objects()) {
        if (const auto* component = std::get_if<eda::core::Component>(&object.entity)) {
            if (reference.empty() || component->reference == reference) {
                return id;
            }
        }
    }
    return {};
}

const eda::core::Component* find_component(const eda::core::Document& document,
                                           const std::string& reference = {})
{
    const ObjectId id = find_component_id(document, reference);
    if (!id) {
        return nullptr;
    }
    const auto* object = document.find(id);
    return object ? std::get_if<eda::core::Component>(&object->entity) : nullptr;
}

// 按引脚号排序后返回世界坐标，便于比较旋转/镜像前后的引脚位移。
std::vector<Point2> sorted_pin_positions(const eda::core::Document& document, ObjectId component_id)
{
    std::vector<std::pair<std::string, Point2>> pins;
    for (const auto& [id, object] : document.objects()) {
        (void)id;
        if (const auto* pin = std::get_if<eda::core::Pin>(&object.entity)) {
            if (pin->parent_id == component_id) {
                pins.emplace_back(pin->number, pin->position);
            }
        }
    }
    std::sort(pins.begin(), pins.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<Point2> result;
    result.reserve(pins.size());
    for (const auto& pin : pins) {
        result.push_back(pin.second);
    }
    return result;
}

bool positions_equal(const std::vector<Point2>& a, const std::vector<Point2>& b,
                     double tolerance = 1e-9)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::abs(a[i].x() - b[i].x()) > tolerance ||
            std::abs(a[i].y() - b[i].y()) > tolerance) {
            return false;
        }
    }
    return true;
}

// 在属性树中按「分组名 + 字段名」定位第 1 列的编辑控件。
QWidget* field_widget(QTreeWidget* tree, const QString& group, const QString& field)
{
    for (int i = 0; i < tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* g = tree->topLevelItem(i);
        if (g->text(0) != group) {
            continue;
        }
        for (int j = 0; j < g->childCount(); ++j) {
            QTreeWidgetItem* child = g->child(j);
            if (child->text(0) == field) {
                return tree->itemWidget(child, 1);
            }
        }
    }
    return nullptr;
}

struct PropertyFixture {
    EditorController editor;
    ToolController tools{editor};
    GENERAL_PROPERTY_PANEL panel{editor};
    QTreeWidget* tree = nullptr;

    PropertyFixture()
    {
        // 放置 R1：1 个器件 + 2 个引脚。
        tools.place_component_at(0, Point2(0.0, 0.0));
        tree = panel.findChild<QTreeWidget*>();
    }

    void refresh(ObjectId id)
    {
        editor.select_only(id);
        panel.refresh();
    }
};

} // namespace

TEST(GeneralPropertyPanelTest, ShowsComponentFieldsWhenSelected)
{
    PropertyFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);
    const ObjectId id = find_component_id(fixture.editor.document(), "R1");
    ASSERT_TRUE(id);
    fixture.refresh(id);

    auto* ref = qobject_cast<QLineEdit*>(field_widget(fixture.tree, "元器件", "位号"));
    auto* value = qobject_cast<QLineEdit*>(field_widget(fixture.tree, "元器件", "值"));
    auto* footprint = qobject_cast<QLineEdit*>(field_widget(fixture.tree, "元器件", "封装"));
    auto* rotation = qobject_cast<QComboBox*>(field_widget(fixture.tree, "元器件", "旋转"));
    auto* mirror = qobject_cast<QCheckBox*>(field_widget(fixture.tree, "元器件", "镜像"));
    auto* pin_count = qobject_cast<QLabel*>(field_widget(fixture.tree, "元器件", "引脚数"));
    ASSERT_NE(ref, nullptr);
    ASSERT_NE(value, nullptr);
    ASSERT_NE(footprint, nullptr);
    ASSERT_NE(rotation, nullptr);
    ASSERT_NE(mirror, nullptr);
    ASSERT_NE(pin_count, nullptr);

    EXPECT_EQ(ref->text(), QStringLiteral("R1"));
    EXPECT_EQ(value->text(), QStringLiteral("10k"));
    EXPECT_EQ(footprint->text(), QStringLiteral("0603"));
    EXPECT_EQ(rotation->currentIndex(), 0);
    EXPECT_FALSE(mirror->isChecked());
    EXPECT_EQ(pin_count->text(), QStringLiteral("2"));
}

TEST(GeneralPropertyPanelTest, EditingTextFieldsWritesThroughToDocument)
{
    PropertyFixture fixture;
    const ObjectId id = find_component_id(fixture.editor.document(), "R1");
    ASSERT_TRUE(id);
    fixture.refresh(id);

    auto* ref = qobject_cast<QLineEdit*>(field_widget(fixture.tree, "元器件", "位号"));
    auto* value = qobject_cast<QLineEdit*>(field_widget(fixture.tree, "元器件", "值"));
    auto* footprint = qobject_cast<QLineEdit*>(field_widget(fixture.tree, "元器件", "封装"));
    ASSERT_NE(ref, nullptr);
    ASSERT_NE(value, nullptr);
    ASSERT_NE(footprint, nullptr);

    ref->setText("R99");
    ASSERT_TRUE(QMetaObject::invokeMethod(ref, "editingFinished"));
    EXPECT_EQ(find_component(fixture.editor.document(), "R1"), nullptr);
    const auto* renamed = find_component(fixture.editor.document(), "R99");
    ASSERT_NE(renamed, nullptr);

    value->setText("1k");
    ASSERT_TRUE(QMetaObject::invokeMethod(value, "editingFinished"));
    EXPECT_EQ(find_component(fixture.editor.document(), "R99")->value, "1k");

    footprint->setText("0402");
    ASSERT_TRUE(QMetaObject::invokeMethod(footprint, "editingFinished"));
    EXPECT_EQ(find_component(fixture.editor.document(), "R99")->footprint, "0402");
}

TEST(GeneralPropertyPanelTest, RejectsEmptyAndDuplicateReference)
{
    PropertyFixture fixture;
    // 再放置一个器件得到 R2，用于制造位号冲突。
    fixture.tools.place_component_at(0, Point2(10.0, 0.0));
    const ObjectId r1 = find_component_id(fixture.editor.document(), "R1");
    const ObjectId r2 = find_component_id(fixture.editor.document(), "R2");
    ASSERT_TRUE(r1);
    ASSERT_TRUE(r2);
    fixture.refresh(r1);

    auto* ref = qobject_cast<QLineEdit*>(field_widget(fixture.tree, "元器件", "位号"));
    ASSERT_NE(ref, nullptr);
    const std::uint64_t revision = fixture.editor.document().revision();

    // 纯空白位号被拒绝，文档不变。
    ref->setText("   ");
    ASSERT_TRUE(QMetaObject::invokeMethod(ref, "editingFinished"));
    EXPECT_EQ(find_component(fixture.editor.document(), "R1")->reference, "R1");

    // 与现有 R2 重复的位号被拒绝，文档不变。
    ref->setText("R2");
    ASSERT_TRUE(QMetaObject::invokeMethod(ref, "editingFinished"));
    EXPECT_EQ(find_component(fixture.editor.document(), "R1")->reference, "R1");
    EXPECT_EQ(find_component(fixture.editor.document(), "R2")->reference, "R2");
    EXPECT_EQ(fixture.editor.document().revision(), revision);
}

TEST(GeneralPropertyPanelTest, RotationChoiceTransformsComponentAndPins)
{
    PropertyFixture fixture;
    const ObjectId id = find_component_id(fixture.editor.document(), "R1");
    ASSERT_TRUE(id);
    fixture.refresh(id);
    const auto before = sorted_pin_positions(fixture.editor.document(), id);
    ASSERT_EQ(before.size(), 2u);

    auto* rotation = qobject_cast<QComboBox*>(field_widget(fixture.tree, "元器件", "旋转"));
    ASSERT_NE(rotation, nullptr);
    rotation->setCurrentIndex(1);
    ASSERT_TRUE(QMetaObject::invokeMethod(rotation, "activated", Q_ARG(int, 1)));

    const auto* component = find_component(fixture.editor.document(), "R1");
    ASSERT_NE(component, nullptr);
    EXPECT_DOUBLE_EQ(component->rotation, 90.0);
    const auto after = sorted_pin_positions(fixture.editor.document(), id);
    EXPECT_EQ(after.size(), 2u);
    EXPECT_FALSE(positions_equal(before, after));

    // 撤销一步应回滚位姿与引脚坐标。
    fixture.editor.undo();
    component = find_component(fixture.editor.document(), "R1");
    ASSERT_NE(component, nullptr);
    EXPECT_DOUBLE_EQ(component->rotation, 0.0);
    EXPECT_TRUE(positions_equal(before, sorted_pin_positions(fixture.editor.document(), id)));
}

TEST(GeneralPropertyPanelTest, MirrorCheckboxTogglesComponentMirror)
{
    PropertyFixture fixture;
    const ObjectId id = find_component_id(fixture.editor.document(), "R1");
    ASSERT_TRUE(id);
    fixture.refresh(id);
    const auto before = sorted_pin_positions(fixture.editor.document(), id);

    auto* mirror = qobject_cast<QCheckBox*>(field_widget(fixture.tree, "元器件", "镜像"));
    ASSERT_NE(mirror, nullptr);
    ASSERT_FALSE(mirror->isChecked());

    mirror->setChecked(true); // 触发 toggled(true) → transform_component(..., mirrored=true)

    const auto* component = find_component(fixture.editor.document(), "R1");
    ASSERT_NE(component, nullptr);
    EXPECT_TRUE(component->mirrored);
    const auto after = sorted_pin_positions(fixture.editor.document(), id);
    EXPECT_FALSE(positions_equal(before, after));

    fixture.editor.undo();
    component = find_component(fixture.editor.document(), "R1");
    ASSERT_NE(component, nullptr);
    EXPECT_FALSE(component->mirrored);
    EXPECT_TRUE(positions_equal(before, sorted_pin_positions(fixture.editor.document(), id)));
}

TEST(GeneralPropertyPanelTest, ObjectVisibilityAndLockCheckboxesWriteThrough)
{
    PropertyFixture fixture;
    const ObjectId id = find_component_id(fixture.editor.document(), "R1");
    ASSERT_TRUE(id);
    fixture.refresh(id);

    auto* visible = qobject_cast<QCheckBox*>(field_widget(fixture.tree, "对象", "可见"));
    auto* locked = qobject_cast<QCheckBox*>(field_widget(fixture.tree, "对象", "锁定"));
    ASSERT_NE(visible, nullptr);
    ASSERT_NE(locked, nullptr);
    EXPECT_TRUE(visible->isChecked());
    EXPECT_FALSE(locked->isChecked());

    // 隐藏后仍保留选择，便于立即恢复显示。
    visible->setChecked(false);
    ASSERT_NE(fixture.editor.document().find(id), nullptr);
    EXPECT_FALSE(fixture.editor.document().find(id)->visible);
    EXPECT_TRUE(fixture.editor.is_selected(id));
    visible->setChecked(true);
    EXPECT_TRUE(fixture.editor.document().find(id)->visible);

    // 锁定器件时引脚同步锁定，并收起其余属性分组。
    locked->setChecked(true);
    ASSERT_NE(fixture.editor.document().find(id), nullptr);
    EXPECT_TRUE(fixture.editor.document().find(id)->locked);
    for (const auto pin_id : fixture.editor.document().children_of(id)) {
        ASSERT_NE(fixture.editor.document().find(pin_id), nullptr);
        EXPECT_TRUE(fixture.editor.document().find(pin_id)->locked);
    }

    fixture.panel.refresh();
    auto* unlock = qobject_cast<QCheckBox*>(field_widget(fixture.tree, "对象", "锁定"));
    ASSERT_NE(unlock, nullptr);
    EXPECT_TRUE(unlock->isChecked());
    EXPECT_NE(field_widget(fixture.tree, "对象", "状态"), nullptr);
    EXPECT_EQ(field_widget(fixture.tree, "元器件", "位号"), nullptr);

    unlock->setChecked(false);
    ASSERT_NE(fixture.editor.document().find(id), nullptr);
    EXPECT_FALSE(fixture.editor.document().find(id)->locked);
    for (const auto pin_id : fixture.editor.document().children_of(id)) {
        ASSERT_NE(fixture.editor.document().find(pin_id), nullptr);
        EXPECT_FALSE(fixture.editor.document().find(pin_id)->locked);
    }
}
