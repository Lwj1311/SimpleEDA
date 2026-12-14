#include <gtest/gtest.h>

#include "component_library_panel.h"
#include "core/object.h"
#include "editor_controller.h"
#include "interactions/place_component_action.h"
#include "tool_manager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMetaObject>
#include <QMouseEvent>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <algorithm>
#include <memory>
#include <variant>

namespace {

// 临时往库尾追加一个多单元模板，析构时移除，避免影响其他用例。
class ScopedMultiUnitTemplate {
public:
    ScopedMultiUnitTemplate()
    {
        const COMPONENT_TEMPLATE base = component_templates().front();
        for (std::uint32_t section = 0; section < 2; ++section) {
            COMPONENT_TEMPLATE item = base;
            item.symbol_id = QStringLiteral("qa.multi_unit");
            item.name = QStringLiteral("双运放");
            item.category = QStringLiteral("QA");
            item.reference_prefix = QStringLiteral("U");
            item.section = section;
            item.section_count = 2;
            item.section_suffix = eda::core::SectionSuffixStyle::Letter;
            component_templates().push_back(item);
        }
    }

    ~ScopedMultiUnitTemplate()
    {
        auto& library = component_templates();
        library.erase(std::remove_if(library.begin(), library.end(),
                                     [](const COMPONENT_TEMPLATE& item) {
                                         return item.symbol_id == QStringLiteral("qa.multi_unit");
                                     }),
                      library.end());
    }

    ScopedMultiUnitTemplate(const ScopedMultiUnitTemplate&) = delete;
    ScopedMultiUnitTemplate& operator=(const ScopedMultiUnitTemplate&) = delete;
};

} // namespace

struct PanelFixture {
    EditorController editor;
    ToolController tools{editor};
    COMPONENT_LIBRARY_PANEL panel{tools};
    QTreeWidget* tree = nullptr;
    QLineEdit* search = nullptr;
    QLabel* info = nullptr;

    PanelFixture()
    {
        tree = panel.findChild<QTreeWidget*>();
        search = panel.findChild<QLineEdit*>();
        info = panel.findChild<QLabel*>();
    }
};

TEST(ComponentLibraryPanelTest, PopulatesCategoriesAndItems)
{
    PanelFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);
    ASSERT_NE(fixture.search, nullptr);
    ASSERT_NE(fixture.info, nullptr);

    // 内置模板顺序：电阻/电容（基础）→ 芯片（芯片）。
    ASSERT_EQ(fixture.tree->topLevelItemCount(), 2);
    QTreeWidgetItem* basic = fixture.tree->topLevelItem(0);
    QTreeWidgetItem* chip = fixture.tree->topLevelItem(1);
    EXPECT_EQ(basic->text(0), QStringLiteral("基础"));
    EXPECT_EQ(chip->text(0), QStringLiteral("芯片"));
    ASSERT_EQ(basic->childCount(), 2);
    ASSERT_EQ(chip->childCount(), 1);
    EXPECT_EQ(basic->child(0)->text(0), QStringLiteral("电阻"));
    EXPECT_EQ(basic->child(1)->text(0), QStringLiteral("电容"));
    EXPECT_EQ(chip->child(0)->text(0), QStringLiteral("芯片"));

    // 缩略图由模板几何离屏渲染，必须非空且条目可拖拽（带模板下标）。
    EXPECT_FALSE(basic->child(0)->icon(0).isNull());
    EXPECT_TRUE(basic->child(0)->data(0, Qt::UserRole).isValid());
    // 分类本身不可选中、不可拖拽。
    EXPECT_FALSE(basic->flags() & Qt::ItemIsSelectable);
    EXPECT_FALSE(basic->data(0, Qt::UserRole).isValid());
}

TEST(ComponentLibraryPanelTest, SearchFiltersItemsAndCategories)
{
    PanelFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);
    ASSERT_NE(fixture.search, nullptr);

    fixture.search->setText(QStringLiteral("电容"));
    QTreeWidgetItem* basic = fixture.tree->topLevelItem(0);
    QTreeWidgetItem* chip = fixture.tree->topLevelItem(1);
    EXPECT_TRUE(basic->child(0)->isHidden());
    EXPECT_FALSE(basic->child(1)->isHidden());
    EXPECT_FALSE(basic->isHidden());
    EXPECT_TRUE(chip->isHidden());

    // 匹配默认值/封装同样命中（芯片默认值 LM358）。
    fixture.search->setText(QStringLiteral("LM358"));
    EXPECT_TRUE(basic->isHidden());
    EXPECT_FALSE(chip->isHidden());
    EXPECT_FALSE(chip->child(0)->isHidden());

    // 无匹配时所有分类隐藏，清空后恢复。
    fixture.search->setText(QStringLiteral("不存在的器件"));
    EXPECT_TRUE(basic->isHidden());
    EXPECT_TRUE(chip->isHidden());

    fixture.search->clear();
    EXPECT_FALSE(basic->isHidden());
    EXPECT_FALSE(chip->isHidden());
    EXPECT_FALSE(basic->child(0)->isHidden());
}

TEST(ComponentLibraryPanelTest, InfoReflectsSelectedTemplate)
{
    PanelFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);
    ASSERT_NE(fixture.info, nullptr);

    EXPECT_TRUE(fixture.info->text().contains(QStringLiteral("拖拽")));

    QTreeWidgetItem* chip_item = fixture.tree->topLevelItem(1)->child(0);
    fixture.tree->setCurrentItem(chip_item);

    const QString text = fixture.info->text();
    EXPECT_TRUE(text.contains(QStringLiteral("U?")));
    EXPECT_TRUE(text.contains(QStringLiteral("LM358")));
    EXPECT_TRUE(text.contains(QStringLiteral("SOIC-8")));
    EXPECT_TRUE(text.contains(QStringLiteral("3 引脚")));
}

namespace {

// 暴露受保护的 eventFilter，并重写 start_drag 拦截拖动启动，避开 QDrag::exec 阻塞。
class TEST_PANEL : public COMPONENT_LIBRARY_PANEL {
public:
    using COMPONENT_LIBRARY_PANEL::COMPONENT_LIBRARY_PANEL;
    using COMPONENT_LIBRARY_PANEL::eventFilter;

    int drag_count = 0;
    QTreeWidgetItem* last_drag_item = nullptr;

protected:
    void start_drag(QTreeWidgetItem* item) override
    {
        ++drag_count;
        last_drag_item = item;
    }
};

} // namespace

TEST(ComponentLibraryPanelTest, ClickActivatesPlaceToolForItem)
{
    PanelFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);
    QTreeWidgetItem* chip = fixture.tree->topLevelItem(1)->child(0); // 芯片，模板下标 2
    ASSERT_NE(chip, nullptr);

    // 发射 itemClicked 等价于用户单击条目，应装载对应模板并进入放置态。
    ASSERT_TRUE(QMetaObject::invokeMethod(fixture.tree, "itemClicked",
                                          Q_ARG(QTreeWidgetItem*, chip), Q_ARG(int, 0)));
    auto* action = dynamic_cast<PLACE_COMPONENT_ACTION*>(fixture.tools.current_action());
    ASSERT_NE(action, nullptr);

    // 下标 2 = 芯片模板：放置后应得到 U1 且带 3 个引脚，证明装载的是正确模板。
    action->place_at(eda::core::Point2(0.0, 0.0));
    ASSERT_EQ(fixture.tools.editor().document().size(), 4u);

    const eda::core::Component* placed = nullptr;
    for (const auto& [id, object] : fixture.tools.editor().document().objects()) {
        (void)id;
        if (const auto* component = std::get_if<eda::core::Component>(&object.entity)) {
            placed = component;
        }
    }
    ASSERT_NE(placed, nullptr);
    EXPECT_EQ(placed->reference, "U1");
    EXPECT_EQ(placed->value, "LM358");
}

TEST(ComponentLibraryPanelTest, ClickCategoryDoesNotActivatePlace)
{
    PanelFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);
    QTreeWidgetItem* category = fixture.tree->topLevelItem(0); // 分类无模板下标
    ASSERT_NE(category, nullptr);
    ASSERT_EQ(dynamic_cast<PLACE_COMPONENT_ACTION*>(fixture.tools.current_action()), nullptr);

    ASSERT_TRUE(QMetaObject::invokeMethod(fixture.tree, "itemClicked",
                                          Q_ARG(QTreeWidgetItem*, category), Q_ARG(int, 0)));
    // 分类条目没有模板下标，不应进入放置态。
    EXPECT_EQ(dynamic_cast<PLACE_COMPONENT_ACTION*>(fixture.tools.current_action()), nullptr);
}

TEST(ComponentLibraryPanelTest, DragGestureDetectsThresholdAndStartsDrag)
{
    EditorController editor;
    ToolController tools(editor);
    TEST_PANEL panel(tools);
    panel.resize(420, 520);
    panel.show();
    QCoreApplication::processEvents();

    auto* tree = panel.findChild<QTreeWidget*>();
    ASSERT_NE(tree, nullptr);
    auto* viewport = tree->viewport();
    QTreeWidgetItem* child = tree->topLevelItem(0)->child(0); // 电阻
    ASSERT_NE(child, nullptr);
    const QPoint press_pos = tree->visualItemRect(child).center();
    ASSERT_FALSE(press_pos.isNull());
    ASSERT_EQ(tree->itemAt(press_pos), child);

    const auto make_mouse = [](QEvent::Type type, const QPoint& pos, Qt::MouseButtons buttons) {
        return QMouseEvent(type, pos, Qt::LeftButton, buttons, Qt::NoModifier);
    };

    // 左键按下记录起点与候选条目。
    QMouseEvent press = make_mouse(QEvent::MouseButtonPress, press_pos, Qt::LeftButton);
    panel.eventFilter(viewport, &press);

    // 位移小于拖动阈值：不启动拖动，事件不被拦截。
    QMouseEvent small = make_mouse(QEvent::MouseMove, press_pos + QPoint(1, 1), Qt::LeftButton);
    EXPECT_FALSE(panel.eventFilter(viewport, &small));
    EXPECT_EQ(panel.drag_count, 0);

    // 位移超过 startDragDistance：启动拖动并把正确条目传给 start_drag。
    QMouseEvent big = make_mouse(QEvent::MouseMove, press_pos + QPoint(200, 0), Qt::LeftButton);
    EXPECT_TRUE(panel.eventFilter(viewport, &big));
    EXPECT_EQ(panel.drag_count, 1);
    EXPECT_EQ(panel.last_drag_item, child);

    // 起点已清空，继续移动不会重复触发。
    QMouseEvent again = make_mouse(QEvent::MouseMove, press_pos + QPoint(250, 0), Qt::LeftButton);
    EXPECT_FALSE(panel.eventFilter(viewport, &again));
    EXPECT_EQ(panel.drag_count, 1);

    // 释放重置状态。
    QMouseEvent release = make_mouse(QEvent::MouseButtonRelease, press_pos, Qt::NoButton);
    panel.eventFilter(viewport, &release);
}

TEST(ComponentLibraryPanelTest, MultiUnitSymbolShowsSectionChildren)
{
    ScopedMultiUnitTemplate guard;
    PanelFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);

    QTreeWidgetItem* qa_category = nullptr;
    for (int index = 0; index < fixture.tree->topLevelItemCount(); ++index) {
        if (fixture.tree->topLevelItem(index)->text(0) == QStringLiteral("QA")) {
            qa_category = fixture.tree->topLevelItem(index);
        }
    }
    ASSERT_NE(qa_category, nullptr);
    ASSERT_EQ(qa_category->childCount(), 1);

    QTreeWidgetItem* symbol = qa_category->child(0);
    EXPECT_EQ(symbol->text(0), QStringLiteral("双运放"));
    ASSERT_EQ(symbol->childCount(), 2);
    EXPECT_EQ(symbol->child(0)->text(0), QStringLiteral("单元 A"));
    EXPECT_EQ(symbol->child(1)->text(0), QStringLiteral("单元 B"));
    // 符号节点本身不可放置，单元节点带模板下标与单元号。
    EXPECT_FALSE(symbol->data(0, Qt::UserRole).isValid());
    EXPECT_TRUE(symbol->child(1)->data(0, Qt::UserRole).isValid());
    EXPECT_EQ(symbol->child(1)->data(0, Qt::UserRole + 1).toUInt(), 1u);
}

TEST(ComponentLibraryPanelTest, ClickingSectionPlacesThatUnit)
{
    ScopedMultiUnitTemplate guard;
    PanelFixture fixture;
    ASSERT_NE(fixture.tree, nullptr);

    QTreeWidgetItem* qa_category = nullptr;
    for (int index = 0; index < fixture.tree->topLevelItemCount(); ++index) {
        if (fixture.tree->topLevelItem(index)->text(0) == QStringLiteral("QA")) {
            qa_category = fixture.tree->topLevelItem(index);
        }
    }
    ASSERT_NE(qa_category, nullptr);
    QTreeWidgetItem* unit_b = qa_category->child(0)->child(1);
    ASSERT_NE(unit_b, nullptr);

    ASSERT_TRUE(QMetaObject::invokeMethod(fixture.tree, "itemClicked",
                                          Q_ARG(QTreeWidgetItem*, unit_b), Q_ARG(int, 0)));
    auto* action = dynamic_cast<PLACE_COMPONENT_ACTION*>(fixture.tools.current_action());
    ASSERT_NE(action, nullptr);

    action->place_at(eda::core::Point2(0.0, 0.0));
    const eda::core::Component* placed = nullptr;
    for (const auto& [id, object] : fixture.tools.editor().document().objects()) {
        (void)id;
        if (const auto* component = std::get_if<eda::core::Component>(&object.entity)) {
            placed = component;
        }
    }
    ASSERT_NE(placed, nullptr);
    EXPECT_EQ(placed->section, 1u);
    EXPECT_EQ(placed->section_count, 2u);
    EXPECT_EQ(eda::core::reference_label(*placed), "U1B");
}

TEST(ComponentLibraryPanelTest, MimeCarriesSectionAndStaysBackwardCompatible)
{
    const std::unique_ptr<QMimeData> single{make_component_mime_data(3)};
    EXPECT_EQ(component_index_from_mime(single.get()), 3);
    EXPECT_EQ(component_section_from_mime(single.get()), 0u);

    const std::unique_ptr<QMimeData> multi{make_component_mime_data(4, 2)};
    EXPECT_EQ(component_index_from_mime(multi.get()), 4);
    EXPECT_EQ(component_section_from_mime(multi.get()), 2u);
}
