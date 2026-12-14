#pragma once

// 元器件库文件（*.json）的读写。不依赖 Qt：路径、错误消息都是标准库类型，
// 界面层只做 QString 与错误提示的适配。

#include "core/object.h"

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace eda::core {

class ComponentLibraryJsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// 库内的一个符号定义。pins 为本地坐标且不带 parent_id：放置时由模板复制。
struct LibrarySymbol {
    std::string symbol_id;            // 库内唯一 ID，如 builtin.resistor
    std::string name;
    std::string category;
    std::string icon;
    std::string reference_prefix = "U";
    std::string value;
    std::string footprint;
    std::string manufacturer_part_number;
    std::vector<StyledShape> body;
    std::vector<Pin> pins;
    // 多单元信息：扁平格式按「每单元一个条目」存放，缺省即单单元。
    std::uint32_t section = 0;
    std::uint32_t section_count = 1;
    SectionSuffixStyle section_suffix = SectionSuffixStyle::Letter;
};

[[nodiscard]] std::string to_library_json(const std::vector<LibrarySymbol>& symbols,
                                          int indent = 2);
[[nodiscard]] std::vector<LibrarySymbol> from_library_json(std::string_view text);

void save_library_json(const std::vector<LibrarySymbol>& symbols,
                       const std::filesystem::path& path,
                       int indent = 2);
[[nodiscard]] std::vector<LibrarySymbol> load_library_json(const std::filesystem::path& path);

} // namespace eda::core
