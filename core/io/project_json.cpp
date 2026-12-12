#include "core/io/project_json.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace eda::core {
namespace {

using Json = nlohmann::json;

constexpr std::string_view kFormat = "simpleeda-project";
constexpr std::uint64_t kFormatVersion = 1;

[[noreturn]] void fail(const std::string& message)
{
    throw ProjectJsonError(message);
}

const Json& required(const Json& value, const char* key, const std::string& context)
{
    if (!value.is_object()) {
        fail(context + " must be an object");
    }
    const auto iterator = value.find(key);
    if (iterator == value.end()) {
        fail(context + " is missing required field '" + key + "'");
    }
    return *iterator;
}

std::uint64_t read_u64(const Json& value, const std::string& context)
{
    if (value.is_number_unsigned()) {
        return value.get<std::uint64_t>();
    }
    if (value.is_number_integer()) {
        const auto signed_value = value.get<std::int64_t>();
        if (signed_value >= 0) {
            return static_cast<std::uint64_t>(signed_value);
        }
    }
    fail(context + " must be a non-negative integer");
}

std::string read_string(const Json& value, const std::string& context)
{
    if (!value.is_string()) {
        fail(context + " must be a string");
    }
    return value.get<std::string>();
}

// 图纸路径必须是项目目录内的相对路径，禁止绝对路径、.. 逃逸与非 .json 扩展名。
void validate_relative_schematic_path(const std::string& raw, const std::string& context)
{
    if (raw.empty()) {
        fail(context + " must not be empty");
    }
    const std::filesystem::path path(raw);
    if (path.is_absolute()) {
        fail(context + " must be a relative path: " + raw);
    }
    for (const auto& part : path) {
        if (part == "..") {
            fail(context + " must not escape the project directory: " + raw);
        }
    }
    if (path.extension() != ".json") {
        fail(context + " must use the .json extension: " + raw);
    }
}

ProjectNode read_node(const Json& value, std::set<std::uint64_t>& used_ids,
                      const std::string& context)
{
    ProjectNode node;
    node.id = read_u64(required(value, "id", context), context + ".id");
    if (node.id == 0) {
        fail(context + ".id must be greater than 0");
    }
    if (!used_ids.insert(node.id).second) {
        fail("duplicate node id " + std::to_string(node.id));
    }
    node.name = read_string(required(value, "name", context), context + ".name");

    const std::string type = read_string(required(value, "type", context), context + ".type");
    if (type == "folder") {
        node.type = ProjectNodeType::Folder;
        if (const auto expanded = value.find("expanded"); expanded != value.end()) {
            if (!expanded->is_boolean()) {
                fail(context + ".expanded must be a boolean");
            }
            node.expanded = expanded->get<bool>();
        }
        if (const auto children = value.find("children"); children != value.end()) {
            if (!children->is_array()) {
                fail(context + ".children must be an array");
            }
            int index = 0;
            for (const Json& child : *children) {
                const std::string child_context = context + ".children[" + std::to_string(index) + "]";
                node.children.push_back(read_node(child, used_ids, child_context));
                ++index;
            }
        }
    } else if (type == "schematic") {
        node.type = ProjectNodeType::Schematic;
        node.path = read_string(required(value, "path", context), context + ".path");
        validate_relative_schematic_path(node.path, context + ".path");
    } else {
        fail(context + ".type must be 'folder' or 'schematic'");
    }
    return node;
}

Json write_node(const ProjectNode& node)
{
    Json value;
    value["id"] = node.id;
    value["type"] = node.type == ProjectNodeType::Folder ? "folder" : "schematic";
    value["name"] = node.name;
    if (node.type == ProjectNodeType::Folder) {
        value["expanded"] = node.expanded;
        Json children = Json::array();
        for (const ProjectNode& child : node.children) {
            children.push_back(write_node(child));
        }
        value["children"] = std::move(children);
    } else {
        value["path"] = node.path;
    }
    return value;
}

std::uint64_t max_id_impl(const std::vector<ProjectNode>& nodes)
{
    std::uint64_t maximum = 0;
    for (const ProjectNode& node : nodes) {
        maximum = std::max(maximum, node.id);
        maximum = std::max(maximum, max_id_impl(node.children));
    }
    return maximum;
}

} // namespace

std::string to_project_json(const Project& project, int indent)
{
    Json value;
    value["format"] = kFormat;
    value["format_version"] = kFormatVersion;
    value["name"] = project.name;
    value["active_sheet"] = project.active_sheet_id;
    value["next_node_id"] = std::max(project.next_node_id, max_id_impl(project.roots) + 1);
    Json nodes = Json::array();
    for (const ProjectNode& node : project.roots) {
        nodes.push_back(write_node(node));
    }
    value["nodes"] = std::move(nodes);
    return value.dump(indent);
}

Project from_project_json(std::string_view text)
{
    Json value;
    try {
        value = Json::parse(text.begin(), text.end());
    } catch (const Json::exception& exception) {
        fail(std::string("invalid project JSON: ") + exception.what());
    }
    if (!value.is_object()) {
        fail("project JSON must be an object");
    }
    const std::string format = read_string(required(value, "format", "project"), "format");
    if (format != kFormat) {
        fail("unexpected project format '" + format + "'");
    }
    const std::uint64_t version =
        read_u64(required(value, "format_version", "project"), "format_version");
    if (version != kFormatVersion) {
        fail("unsupported project format_version " + std::to_string(version));
    }

    Project project;
    if (const auto name = value.find("name"); name != value.end()) {
        project.name = read_string(*name, "name");
    }
    if (const auto active = value.find("active_sheet"); active != value.end()) {
        project.active_sheet_id = read_u64(*active, "active_sheet");
    }

    std::set<std::uint64_t> used_ids;
    if (const auto nodes = value.find("nodes"); nodes != value.end()) {
        if (!nodes->is_array()) {
            fail("nodes must be an array");
        }
        int index = 0;
        for (const Json& node : *nodes) {
            project.roots.push_back(
                read_node(node, used_ids, "nodes[" + std::to_string(index) + "]"));
            ++index;
        }
    }

    const std::uint64_t max_id = max_id_impl(project.roots);
    if (const auto next = value.find("next_node_id"); next != value.end()) {
        project.next_node_id = read_u64(*next, "next_node_id");
        if (project.next_node_id <= max_id) {
            fail("next_node_id must be greater than the maximum node id");
        }
    } else {
        project.next_node_id = max_id + 1;
    }

    if (project.active_sheet_id != 0) {
        const ProjectNode* active = find_node(project, project.active_sheet_id);
        if (active == nullptr) {
            fail("active_sheet does not reference an existing node");
        }
        if (active->type != ProjectNodeType::Schematic) {
            fail("active_sheet must reference a schematic node");
        }
    }
    return project;
}

void save_project_json(const Project& project, const std::filesystem::path& path, int indent)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        fail("unable to open project file for writing: " + path.string());
    }
    const std::string text = to_project_json(project, indent);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!stream) {
        fail("failed to write project file: " + path.string());
    }
}

Project load_project_json(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        fail("unable to open project file: " + path.string());
    }
    const std::string text((std::istreambuf_iterator<char>(stream)),
                           std::istreambuf_iterator<char>());
    Project project = from_project_json(text);
    project.file_path = path;
    return project;
}

} // namespace eda::core
