#pragma once

// 打开图纸时的一致性校验：只处理多单元位号相关的问题，不改文档、不抛异常。
// 库改版或单元重排可能让已保存的图纸出现越界/重复单元，这里负责把它们挑出来。

#include "core/document.h"

#include <string>
#include <vector>

namespace eda::core {

struct UnitIssue {
    ObjectId object;    // 出问题的组件
    std::string message;  // 直接可展示的中文说明
};

[[nodiscard]] std::vector<UnitIssue> check_units(const Document& document);

} // namespace eda::core