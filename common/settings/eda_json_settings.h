#ifndef EDA_SETTINGS_H
#define EDA_SETTINGS_H

#include "./config/common_export.h"

// 前置声明，不包含头文件
struct EDA_CONFIG;

/**
 * @brief 对外暴露的设置访问器
 * 它隐藏了 MANAGER_JSON_SETTING 的模板细节
 */
class COMMON_EXPORT EDA_JSON_SETTINGS {
public:
    // 获取配置单例的引用
    static EDA_CONFIG* get_eda_config();
    
    // 保存配置
    static bool save();
    
    // 加载配置
    static bool load();
};

#endif