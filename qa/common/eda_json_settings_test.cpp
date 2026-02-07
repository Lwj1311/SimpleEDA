/*
 * eda_json_settings_test.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Unit tests for EDA_JSON_SETTINGS class using Google Test framework.
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "../../common/settings/eda_json_settings.h"
#include <gtest/gtest.h>

class EdaJsonSettingsTest : public ::testing::Test
{
protected:
    void SetUp() override {
        // Setup code if needed
    }
    
    void TearDown() override {
        // Tear down code if needed
    }
};



TEST_F(EdaJsonSettingsTest, LoadConfig)
{
    // Test that load returns true (success)
    bool result = EDA_JSON_SETTINGS::load();
    EXPECT_TRUE(result);
}

TEST_F(EdaJsonSettingsTest, SaveAndLoadConfig)
{
    // Test the sequence of save followed by load
    bool save_result = EDA_JSON_SETTINGS::save();
    EXPECT_TRUE(save_result);
    
    bool load_result = EDA_JSON_SETTINGS::load();
    EXPECT_TRUE(load_result);
}

TEST_F(EdaJsonSettingsTest, GetEdaConfig)
{
    // Test that get_eda_config returns a non-null pointer
    EDA_CONFIG* config = EDA_JSON_SETTINGS::get_eda_config();
    EXPECT_NE(config, nullptr);
    
    // Test that multiple calls return the same instance
    EDA_CONFIG* config2 = EDA_JSON_SETTINGS::get_eda_config();
    EXPECT_NE(config2, nullptr);
    EXPECT_EQ(config, config2);
}

TEST_F(EdaJsonSettingsTest, SaveConfig)
{
    // Test that save returns true (success)
    bool result = EDA_JSON_SETTINGS::save();
    EXPECT_TRUE(result);
}

int main(int argc, char **argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
