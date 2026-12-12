#include "core/io/project_json.h"

#include <gtest/gtest.h>
#include <string>

namespace {

using eda::core::Project;
using eda::core::ProjectJsonError;
using eda::core::ProjectNode;
using eda::core::ProjectNodeType;

Project make_project()
{
    Project project;
    project.name = "DemoBoard";
    project.next_node_id = 6;

    ProjectNode folder;
    folder.id = 1;
    folder.type = ProjectNodeType::Folder;
    folder.name = "Power";
    folder.expanded = true;

    ProjectNode dcdc;
    dcdc.id = 2;
    dcdc.type = ProjectNodeType::Schematic;
    dcdc.name = "DCDC";
    dcdc.path = "sheets/dcdc.json";
    folder.children.push_back(dcdc);

    ProjectNode ldo;
    ldo.id = 5;
    ldo.type = ProjectNodeType::Schematic;
    ldo.name = "LDO";
    ldo.path = "sheets/ldo.json";
    folder.children.push_back(ldo);

    ProjectNode mcu;
    mcu.id = 3;
    mcu.type = ProjectNodeType::Schematic;
    mcu.name = "MCU";
    mcu.path = "sheets/mcu.json";

    project.roots = {folder, mcu};
    project.active_sheet_id = 2;
    return project;
}

const char* kValidProject = R"({
  "format": "simpleeda-project",
  "format_version": 1,
  "name": "Demo",
  "active_sheet": 2,
  "next_node_id": 4,
  "nodes": [
    {"id": 1, "type": "folder", "name": "Power", "expanded": true,
     "children": [
       {"id": 2, "type": "schematic", "name": "DCDC", "path": "sheets/dcdc.json"}
     ]},
    {"id": 3, "type": "schematic", "name": "MCU", "path": "sheets/mcu.json"}
  ]
})";

} // namespace

TEST(ProjectJsonTest, RoundTripPreservesStructure)
{
    const Project original = make_project();
    const Project restored = eda::core::from_project_json(eda::core::to_project_json(original));

    EXPECT_EQ(restored.name, original.name);
    EXPECT_EQ(restored.roots.size(), original.roots.size());
    EXPECT_EQ(restored.active_sheet_id, original.active_sheet_id);
    EXPECT_GE(restored.next_node_id, 6u);

    const ProjectNode* folder = eda::core::find_node(restored, 1);
    ASSERT_NE(folder, nullptr);
    ASSERT_EQ(folder->children.size(), 2u);
    EXPECT_EQ(folder->children[0].name, "DCDC");
    EXPECT_EQ(folder->children[0].path, "sheets/dcdc.json");
    EXPECT_EQ(folder->children[1].path, "sheets/ldo.json");

    const ProjectNode* mcu = eda::core::find_node(restored, 3);
    ASSERT_NE(mcu, nullptr);
    EXPECT_EQ(mcu->type, ProjectNodeType::Schematic);
}

TEST(ProjectJsonTest, NestedFolderRoundTrip)
{
    const Project restored = eda::core::from_project_json(kValidProject);
    const ProjectNode* folder = eda::core::find_node(restored, 1);
    ASSERT_NE(folder, nullptr);
    ASSERT_EQ(folder->children.size(), 1u);
    EXPECT_EQ(folder->children.front().id, 2u);
}

TEST(ProjectJsonTest, DuplicateNodeIdRejected)
{
    const std::string text = R"({
      "format": "simpleeda-project",
      "format_version": 1,
      "name": "Demo",
      "nodes": [
        {"id": 1, "type": "schematic", "name": "A", "path": "a.json"},
        {"id": 1, "type": "schematic", "name": "B", "path": "b.json"}
      ]
    })";
    EXPECT_THROW((void)eda::core::from_project_json(text), ProjectJsonError);
}

TEST(ProjectJsonTest, NextNodeIdMustExceedExistingIds)
{
    const std::string text = R"({
      "format": "simpleeda-project",
      "format_version": 1,
      "name": "Demo",
      "next_node_id": 2,
      "nodes": [
        {"id": 1, "type": "schematic", "name": "A", "path": "a.json"},
        {"id": 3, "type": "schematic", "name": "B", "path": "b.json"}
      ]
    })";
    EXPECT_THROW((void)eda::core::from_project_json(text), ProjectJsonError);
}

TEST(ProjectJsonTest, ActiveSheetMustReferenceSchematic)
{
    const std::string text = R"({
      "format": "simpleeda-project",
      "format_version": 1,
      "name": "Demo",
      "active_sheet": 1,
      "nodes": [
        {"id": 1, "type": "folder", "name": "F", "children": []}
      ]
    })";
    EXPECT_THROW((void)eda::core::from_project_json(text), ProjectJsonError);
}

TEST(ProjectJsonTest, PathEscapeRejected)
{
    const std::string text = R"({
      "format": "simpleeda-project",
      "format_version": 1,
      "name": "Demo",
      "nodes": [
        {"id": 1, "type": "schematic", "name": "A", "path": "../outside.json"}
      ]
    })";
    EXPECT_THROW((void)eda::core::from_project_json(text), ProjectJsonError);
}

TEST(ProjectJsonTest, AbsolutePathRejected)
{
    const std::string text = R"({
      "format": "simpleeda-project",
      "format_version": 1,
      "name": "Demo",
      "nodes": [
        {"id": 1, "type": "schematic", "name": "A", "path": "C:/outside.json"}
      ]
    })";
    EXPECT_THROW((void)eda::core::from_project_json(text), ProjectJsonError);
}

TEST(ProjectJsonTest, UnknownFormatVersionRejected)
{
    const std::string text = R"({
      "format": "simpleeda-project",
      "format_version": 99,
      "name": "Demo",
      "nodes": []
    })";
    EXPECT_THROW((void)eda::core::from_project_json(text), ProjectJsonError);
}

TEST(ProjectJsonTest, NonJsonSchematicPathRejected)
{
    const std::string text = R"({
      "format": "simpleeda-project",
      "format_version": 1,
      "name": "Demo",
      "nodes": [
        {"id": 1, "type": "schematic", "name": "A", "path": "a.txt"}
      ]
    })";
    EXPECT_THROW((void)eda::core::from_project_json(text), ProjectJsonError);
}
