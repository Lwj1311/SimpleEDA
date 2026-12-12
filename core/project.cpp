#include "project.h"

#include <algorithm>

namespace eda::core {

namespace {

ProjectNode* find_node_impl(std::vector<ProjectNode>& nodes, std::uint64_t id)
{
    for (ProjectNode& node : nodes) {
        if (node.id == id) {
            return &node;
        }
        if (ProjectNode* found = find_node_impl(node.children, id)) {
            return found;
        }
    }
    return nullptr;
}

const ProjectNode* find_node_impl(const std::vector<ProjectNode>& nodes, std::uint64_t id)
{
    for (const ProjectNode& node : nodes) {
        if (node.id == id) {
            return &node;
        }
        if (const ProjectNode* found = find_node_impl(node.children, id)) {
            return found;
        }
    }
    return nullptr;
}

ProjectNode* find_parent_impl(std::vector<ProjectNode>& nodes, std::uint64_t id)
{
    for (ProjectNode& node : nodes) {
        if (std::any_of(node.children.begin(), node.children.end(),
                        [id](const ProjectNode& child) { return child.id == id; })) {
            return &node;
        }
        if (ProjectNode* found = find_parent_impl(node.children, id)) {
            return found;
        }
    }
    return nullptr;
}

const ProjectNode* find_parent_impl(const std::vector<ProjectNode>& nodes, std::uint64_t id)
{
    for (const ProjectNode& node : nodes) {
        if (std::any_of(node.children.begin(), node.children.end(),
                        [id](const ProjectNode& child) { return child.id == id; })) {
            return &node;
        }
        if (const ProjectNode* found = find_parent_impl(node.children, id)) {
            return found;
        }
    }
    return nullptr;
}

std::uint64_t max_node_id(const std::vector<ProjectNode>& nodes)
{
    std::uint64_t maximum = 0;
    for (const ProjectNode& node : nodes) {
        maximum = std::max(maximum, node.id);
        maximum = std::max(maximum, max_node_id(node.children));
    }
    return maximum;
}

bool remove_node_impl(std::vector<ProjectNode>& nodes, std::uint64_t id)
{
    const auto it = std::find_if(nodes.begin(), nodes.end(),
                                 [id](const ProjectNode& node) { return node.id == id; });
    if (it != nodes.end()) {
        nodes.erase(it);
        return true;
    }
    for (ProjectNode& node : nodes) {
        if (remove_node_impl(node.children, id)) {
            return true;
        }
    }
    return false;
}

void count_nodes_impl(const std::vector<ProjectNode>& nodes, ProjectCounts& counts)
{
    for (const ProjectNode& node : nodes) {
        if (node.type == ProjectNodeType::Folder) {
            ++counts.folders;
        } else {
            ++counts.schematics;
        }
        count_nodes_impl(node.children, counts);
    }
}

} // namespace

ProjectNode* find_node(Project& project, std::uint64_t id)
{
    return find_node_impl(project.roots, id);
}

const ProjectNode* find_node(const Project& project, std::uint64_t id)
{
    return find_node_impl(project.roots, id);
}

ProjectNode* find_parent(Project& project, std::uint64_t id)
{
    return find_parent_impl(project.roots, id);
}

const ProjectNode* find_parent(const Project& project, std::uint64_t id)
{
    return find_parent_impl(project.roots, id);
}

bool remove_node(Project& project, std::uint64_t id)
{
    return remove_node_impl(project.roots, id);
}

std::uint64_t allocate_node_id(Project& project)
{
    project.next_node_id = std::max(project.next_node_id, max_node_id(project.roots) + 1);
    return project.next_node_id++;
}

ProjectCounts count_nodes(const Project& project)
{
    ProjectCounts counts;
    count_nodes_impl(project.roots, counts);
    return counts;
}

std::filesystem::path schematic_absolute_path(const Project& project, const ProjectNode& node)
{
    if (node.path.empty()) {
        return {};
    }
    const std::filesystem::path base =
        project.file_path.empty() ? std::filesystem::path{} : project.file_path.parent_path();
    return (base / std::filesystem::path(node.path)).lexically_normal();
}

std::string schematic_relative_path(const Project& project,
                                    const std::filesystem::path& absolute)
{
    if (project.file_path.empty() || absolute.empty()) {
        return {};
    }
    const std::filesystem::path base = project.file_path.parent_path().lexically_normal();
    const std::filesystem::path relative = absolute.lexically_normal().lexically_relative(base);
    if (relative.empty()) {
        return {};
    }
    const auto first = relative.begin();
    if (first != relative.end() && *first == "..") {
        return {};
    }
    return relative.generic_string();
}

} // namespace eda::core
