#ifndef CORE_ANNOTATION_H
#define CORE_ANNOTATION_H

#include "core/document.h"

#include <vector>

namespace eda::core {

// 自动位号：按位号字母前缀分组，组内按“自上而下、自左向右”的顺序从 1 重新编号
// （如 R1、R2…）。跳过锁定器件；返回需要写回的器件对象（未变化的器件不包含在内）。
[[nodiscard]] std::vector<Object> plan_reference_annotation(const Document& document);

} // namespace eda::core

#endif // CORE_ANNOTATION_H
