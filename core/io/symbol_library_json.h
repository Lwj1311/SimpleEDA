#pragma once

// 符号库文件（*.sedalib）的读写：整库解析、四类符号、多 section。
// 不依赖 Qt；界面层只做路径与错误提示适配。

#include "core/symbol_library.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace eda::core {

class SymbolLibraryJsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] std::string to_symbol_library_json(const SymbolLibrary& library, int indent = 2);
[[nodiscard]] SymbolLibrary from_symbol_library_json(std::string_view text);

void save_symbol_library_json(const SymbolLibrary& library, const std::filesystem::path& path,
                              int indent = 2);
[[nodiscard]] SymbolLibrary load_symbol_library_json(const std::filesystem::path& path);

} // namespace eda::core