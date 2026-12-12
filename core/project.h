#ifndef CORE_PROJECT_H
#define CORE_PROJECT_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace eda::core {

// 项目节点类型：文件夹仅用于分组，原理图节点对应一个图纸文件。
enum class ProjectNodeType {
    Folder,
    Schematic,
};

struct ProjectNode {
    std::uint64_t id = 0;
    ProjectNodeType type = ProjectNodeType::Schematic;
    std::string name;
    // 仅 Schematic 节点有效：相对项目文件所在目录的路径，统一使用 '/' 分隔。
    std::string path;
    std::vector<ProjectNode> children;
    bool expanded = true;
};

struct Project {
    std::string name;
    // 空表示项目尚未保存到磁盘。
    std::filesystem::path file_path;
    std::vector<ProjectNode> roots;
    std::uint64_t active_sheet_id = 0;
    std::uint64_t next_node_id = 1;
};

struct ProjectCounts {
    std::size_t schematics = 0;
    std::size_t folders = 0;
};

[[nodiscard]] ProjectNode* find_node(Project& project, std::uint64_t id);
[[nodiscard]] const ProjectNode* find_node(const Project& project, std::uint64_t id);

// 返回节点的直接父节点；根节点返回 nullptr。
[[nodiscard]] ProjectNode* find_parent(Project& project, std::uint64_t id);
[[nodiscard]] const ProjectNode* find_parent(const Project& project, std::uint64_t id);

// 从项目中移除节点（含子树）；项目根不可移除。成功返回 true。
bool remove_node(Project& project, std::uint64_t id);

// 分配新的节点 ID，并保证 next_node_id 始终大于所有已用 ID。
[[nodiscard]] std::uint64_t allocate_node_id(Project& project);

[[nodiscard]] ProjectCounts count_nodes(const Project& project);

// 把节点的相对路径解析为绝对路径；节点没有路径时返回空路径。
[[nodiscard]] std::filesystem::path schematic_absolute_path(const Project& project,
                                                            const ProjectNode& node);

// 把绝对路径转换为相对项目目录的路径；无法表示时返回空字符串。
[[nodiscard]] std::string schematic_relative_path(const Project& project,
                                                  const std::filesystem::path& absolute);

} // namespace eda::core

#endif // CORE_PROJECT_H
