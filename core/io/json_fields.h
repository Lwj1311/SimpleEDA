#pragma once

// 各 JSON 读写模块共用的字段级工具：类型化取值、点/图元、枚举名映射。
// 这里的函数只认识 nlohmann::json，不依赖 Qt，也不绑定具体的文件格式。

#include "core/object.h"

#include <cstdint>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace eda::core {

using Json = nlohmann::json;

// 字段级错误。各格式的入口（from_json / from_library_json）负责把它包装成
// 自己的异常类型，调用方只需捕获顶层异常。
class JsonFieldError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[noreturn]] void fail_json(const std::string& message);

// 取必填字段；不是对象或缺字段都按错误处理。
const Json& required(const Json& value, const char* key, const std::string& context);

std::uint64_t read_u64(const Json& value, const std::string& context);
std::int64_t read_i64(const Json& value, const std::string& context);
std::uint32_t read_u32(const Json& value, const std::string& context);
double read_double(const Json& value, const std::string& context);
std::string read_string(const Json& value, const std::string& context);
bool read_bool(const Json& value, const std::string& context);

// 点统一写成 {"x": …, "y": …}；数组形式 [x, y] 不再接受。
Point2 read_point(const Json& value, const std::string& context);
Json point_json(const Point2& point);
std::vector<Point2> read_points(const Json& value, const std::string& context);
Json points_json(const std::vector<Point2>& points);

std::string_view electrical_type_name(PinElectricalType type) noexcept;
PinElectricalType read_electrical_type(const Json& value, const std::string& context);
std::string_view orientation_name(PinOrientation orientation) noexcept;
PinOrientation read_orientation(const Json& value, const std::string& context);
std::string_view port_direction_name(PortDirection direction) noexcept;
// direction 为可选字段，缺省按无源处理。
PortDirection read_port_direction(const Json& value, const std::string& context);

// Component.body 中的装饰图元。
Json shape_json(const Shape& shape);
Shape shape_from_json(const Json& value, const std::string& context);

// 样式字段。图纸与元器件库共用，保证同一套校验与写出格式。
Style read_style(const Json& value, const std::string& context);
Json style_json(const Style& style);

// 逐图元样式。style 子对象可选：旧文件缺失时用 fallback（对象级样式）；
// 写出时总是带上 style，避免新文件再依赖回退。
Json styled_shape_json(const StyledShape& shape);
StyledShape styled_shape_from_json(const Json& value, const std::string& context,
                                   const Style& fallback);

// Pin 的公共字段（不含 parent_id），原理图对象表与元器件库共用。
void write_pin_fields(Json& value, const Pin& pin);
Pin read_pin_fields(const Json& value, const std::string& context);

} // namespace eda::core
