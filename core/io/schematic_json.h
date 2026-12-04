#pragma once

#include "core/document.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace eda::core {

class SchematicJsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] std::string to_json(const Document& document, int indent = 2);
[[nodiscard]] Document from_json(std::string_view text);
void load_from_json(Document& document, std::string_view text);

void save_json(const Document& document, const std::filesystem::path& path, int indent = 2);
[[nodiscard]] Document load_json(const std::filesystem::path& path);
void load_json(Document& document, const std::filesystem::path& path);

} // namespace eda::core
