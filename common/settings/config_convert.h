#ifndef CONFIG_CONVERT_H
#define CONFIG_CONVERT_H
#include <string>
#include "./config/common_export.h"

class COMMON_EXPORT CONFIG_CONVERTER {
public:
    // 针对你的具体配置类 T 提供模板声明
    template<typename T>
    static std::string to_string(const T& obj);

    template<typename T>
    static void from_string(const std::string& str, T& obj);
};

// 在这里为你具体的 EDA_CONFIG 做特化声明（防止链接错误）
struct EDA_CONFIG; 
template<> COMMON_EXPORT std::string CONFIG_CONVERTER::to_string<EDA_CONFIG>(const EDA_CONFIG& obj);
template<> COMMON_EXPORT void CONFIG_CONVERTER::from_string<EDA_CONFIG>(const std::string& str, EDA_CONFIG& obj);
#endif // CONFIG_CONVERT_H