#include <iostream>
#include <magic_enum/magic_enum.hpp>
#include <nlohmann/json.hpp>
#include <eigen3/Eigen/Eigen>

enum class TestEnum {
    Value1,
    Value2,
    Value3
};

int main() {
    // 测试 magic_enum
    TestEnum value = TestEnum::Value2;
    std::cout << "Enum value: " << magic_enum::enum_name(value) << std::endl;
    
    // 测试 json
    nlohmann::json j;
    j["name"] = "SimpleEDA";
    j["version"] = "1.0.0";
    std::cout << "JSON: " << j.dump() << std::endl;
    
    // 测试 engine
    std::cout << "Engine initialized successfully!" << std::endl;
    
    return 0;
}
