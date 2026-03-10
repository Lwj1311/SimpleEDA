/*
 * schematic_scene.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-09
 * Email: lweijian210@gmail.com
 *
 * Description: SCHEMATIC_SCENE class for managing view items using quadtree data structure
 *              to optimize spatial queries and rendering performance.
 *
 * Last Modified: 2026-02-09
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef SCHEMATIC_SCENE_H
#define SCHEMATIC_SCENE_H

#include <map>
#include <memory>
#include <vector>
// #include <items/view_item.h>
#include <core/core_basic_types.h>
#include <unordered_set>

namespace eda::graphics {
    class VIEW_ITEM;
}

namespace eda {
namespace core {

// 定义树节点
struct SceneNode {
    RECT_BOX boundary;        // 节点覆盖的物理范围
    std::vector<std::weak_ptr<eda::graphics::VIEW_ITEM>> items; // 落在该区域的图元
    std::unique_ptr<SceneNode> children[4]; // 四个子象限
    
    bool is_leaf() const { return children[0] == nullptr; }
};

class SCHEMATIC_SCENE {
public:
    SCHEMATIC_SCENE();
    ~SCHEMATIC_SCENE();
    
    // 快速检索：只返回当前视图窗口（ViewPort）内的物体
    void query_visible_items(const RECT_BOX& viewport, std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>>& out_results);
    
    // 插入物体时自动更新树结构
    void insert_item(std::shared_ptr<eda::graphics::VIEW_ITEM> item);
    
    // 移除物体
    void remove_item(std::shared_ptr<eda::graphics::VIEW_ITEM> item);

    std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>> get_all_items();

    void clear_all_items();

private:
    std::unique_ptr<SceneNode> m_root;

    std::unordered_set<std::shared_ptr<eda::graphics::VIEW_ITEM>> m_all_items;
    
    // 私有辅助方法
    void insert_item_recursive(SceneNode* node, std::shared_ptr<eda::graphics::VIEW_ITEM> item);
    void remove_item_recursive(SceneNode* node, std::shared_ptr<eda::graphics::VIEW_ITEM> item);
    void query_items_recursive(SceneNode* node, const RECT_BOX& viewport, std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>>& out_results);
    void split_node(SceneNode* node);
    bool should_split(const SceneNode* node) const;
};

} // namespace core
} // namespace eda

#endif // SCHEMATIC_SCENE_H