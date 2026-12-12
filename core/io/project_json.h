#ifndef CORE_IO_PROJECT_JSON_H
#define CORE_IO_PROJECT_JSON_H

#include "core/project.h"

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace eda::core {

class ProjectJsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] std::string to_project_json(const Project& project, int indent = 2);
[[nodiscard]] Project from_project_json(std::string_view text);

void save_project_json(const Project& project, const std::filesystem::path& path, int indent = 2);
[[nodiscard]] Project load_project_json(const std::filesystem::path& path);

} // namespace eda::core

#endif // CORE_IO_PROJECT_JSON_H
