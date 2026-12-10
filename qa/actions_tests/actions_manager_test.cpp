/*
 * actions_manager_test.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Unit tests for ACTIONS_MANAGER class.
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "../../common/actions/actions_manager.h"
#include <gtest/gtest.h>
#include <QApplication>
#include <QAction>
#include <QKeySequence>

class ActionsManagerTest : public ::testing::Test
{
protected:
    void SetUp() override {
        // Setup code if needed
    }
    
    void TearDown() override {
        // Tear down code if needed
    }
};

TEST_F(ActionsManagerTest, SingletonInstance)
{
    // Test that singleton instance is created correctly
    ACTIONS_MANAGER* instance1 = ACTIONS_MANAGER::instance();
    EXPECT_NE(instance1, nullptr);
    
    // Test that multiple calls return the same instance
    ACTIONS_MANAGER* instance2 = ACTIONS_MANAGER::instance();
    EXPECT_NE(instance2, nullptr);
    EXPECT_EQ(instance1, instance2);
}

TEST_F(ActionsManagerTest, FileActions)
{
    ACTIONS_MANAGER* manager = ACTIONS_MANAGER::instance();
    EXPECT_NE(manager, nullptr);
    
    // Test that file actions are created correctly
    QAction* action_new = manager->get_action_new();
    EXPECT_NE(action_new, nullptr);
    EXPECT_EQ(action_new->shortcut(), QKeySequence::New);

    QAction* action_open = manager->get_action_open();
    EXPECT_NE(action_open, nullptr);
    EXPECT_EQ(action_open->shortcut(), QKeySequence::Open);
    
    QAction* action_save = manager->get_action_save();
    EXPECT_NE(action_save, nullptr);

    QAction* action_save_as = manager->get_action_save_as();
    EXPECT_NE(action_save_as, nullptr);
}

TEST_F(ActionsManagerTest, EditActions)
{
    ACTIONS_MANAGER* manager = ACTIONS_MANAGER::instance();
    EXPECT_NE(manager, nullptr);
    
    // Test that edit actions are created correctly
    QAction* action_undo = manager->get_action_undo();
    EXPECT_NE(action_undo, nullptr);
    
    QAction* action_redo = manager->get_action_redo();
    EXPECT_NE(action_redo, nullptr);
}

TEST_F(ActionsManagerTest, ViewActions)
{
    ACTIONS_MANAGER* manager = ACTIONS_MANAGER::instance();
    EXPECT_NE(manager, nullptr);
    
    // Test that view actions are created correctly
    QAction* action_zoom_in = manager->get_action_zoom_in();
    EXPECT_NE(action_zoom_in, nullptr);
    
    QAction* action_zoom_out = manager->get_action_zoom_out();
    EXPECT_NE(action_zoom_out, nullptr);
    
    QAction* action_center_view = manager->get_action_center_view();
    EXPECT_NE(action_center_view, nullptr);
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
