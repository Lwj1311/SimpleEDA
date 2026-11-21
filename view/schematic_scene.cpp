/*
 * schematic_scene.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-09
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of SCHEMATIC_SCENE class for managing view items using quadtree data structure
 *              to optimize spatial queries and rendering performance.
 *
 * Last Modified: 2026-02-09
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "schematic_scene.h"
#include <algorithm>
#include "log/log_manager.h"
#include "../schematic/items/view_item.h"

namespace eda {
namespace core {

SCHEMATIC_SCENE::SCHEMATIC_SCENE() {
    // 初始化根节点，使用一个较大的初始边界
    // 使用内部单位（纳米），相当于-10毫米到10毫米
    RECT_BOX initial_boundary;
    initial_boundary.min() = POINT2D(-10e9, -10e9);
    initial_boundary.max() = POINT2D(10e9, 10e9);

    m_root = std::make_unique<SceneNode>();
    m_root->boundary = initial_boundary;
}

SCHEMATIC_SCENE::~SCHEMATIC_SCENE() {
}

 void SCHEMATIC_SCENE::clear_all_items() {
    m_all_items.clear(); // 释放所有所有权
        // 重建根节点（清空四叉树索引）
    m_root = std::make_unique<SceneNode>();
    RECT_BOX initial_boundary;
    initial_boundary.min() = POINT2D(-10e9, -10e9);
    initial_boundary.max() = POINT2D(10e9, 10e9);
    m_root->boundary = initial_boundary;
}

void SCHEMATIC_SCENE::insert_item(std::shared_ptr<eda::graphics::VIEW_ITEM> item) {
    if (!item) return;
    
     // 1. 先加入总仓库（掌控所有权）
    m_all_items.insert(item);

    insert_item_recursive(m_root.get(), item);
}

void SCHEMATIC_SCENE::insert_item_recursive(SceneNode* node, std::shared_ptr<eda::graphics::VIEW_ITEM> item) {
    // 检查item是否在当前节点的边界内
    if( item == nullptr) return;

    RECT_BOX item_boundary;
    item_boundary.min() = item->getBoundingBoxMin();
    item_boundary.max() = item->getBoundingBoxMax();
    
    if (!node->boundary.intersects(item_boundary)) {
        return;
    }
    
    // 如果是叶节点，直接添加
    if (node->is_leaf()) {
        node->items.push_back(item);
        
        // 检查是否需要分裂
        if (should_split(node)) {
            split_node(node);
        }
    } else {
        // 否则递归插入到子节点
        for (int i = 0; i < 4; ++i) {
            insert_item_recursive(node->children[i].get(), item);
        }
    }
}

void SCHEMATIC_SCENE::remove_item(std::shared_ptr<eda::graphics::VIEW_ITEM> item) {
    if (!item) return;
    
     m_all_items.erase(item);

    remove_item_recursive(m_root.get(), item);
}

void SCHEMATIC_SCENE::remove_item_recursive(SceneNode* node, std::shared_ptr<eda::graphics::VIEW_ITEM> item) {
    if (!node) return;
    
    // 检查item是否在当前节点中
    auto it = node->items.begin();
    while (it != node->items.end()) {
        if (auto shared_item = it->lock()) {
            if (shared_item == item) {
                it = node->items.erase(it);
                continue;
            }
        }
        ++it;
    }
    
    // 如果不是叶节点，递归删除
    if (!node->is_leaf()) {
        for (int i = 0; i < 4; ++i) {
            remove_item_recursive(node->children[i].get(), item);
        }
    }
}

void SCHEMATIC_SCENE::query_visible_items(const RECT_BOX& viewport, std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>>& out_results) {
    query_items_recursive(m_root.get(), viewport, out_results);
}

void SCHEMATIC_SCENE::query_items_recursive(SceneNode* node, const RECT_BOX& viewport, std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>>& out_results) {
    if (!node) return;
    
    // 检查当前节点是否与视口相交
    if (!node->boundary.intersects(viewport)) {
        return;
    }
    
    // 如果是叶节点，检查其中的每个item
    if (node->is_leaf()) {
        for (auto& weak_item : node->items) {
            if (auto item = weak_item.lock()) {
                RECT_BOX item_boundary;
                item_boundary.min() = item->getBoundingBoxMin();
                item_boundary.max() = item->getBoundingBoxMax();
                
                if (item_boundary.intersects(viewport)) {
                    out_results.push_back(item);
                }
            }
        }
    } else {
        // 否则递归查询子节点
        for (int i = 0; i < 4; ++i) {
            query_items_recursive(node->children[i].get(), viewport, out_results);
        }
    }
}

void SCHEMATIC_SCENE::split_node(SceneNode* node) {
    if (!node || !node->is_leaf()) return;
    
    // 计算子节点的边界
    POINT2D center;
    center.x() = (node->boundary.min().x() + node->boundary.max().x()) / 2.0;
    center.y() = (node->boundary.min().y() + node->boundary.max().y()) / 2.0;
    
    // 创建四个子节点
    // 象限顺序：左下、右下、左上、右上
    node->children[0] = std::make_unique<SceneNode>();
    node->children[0]->boundary.min() = POINT2D(node->boundary.min().x(), node->boundary.min().y());
    node->children[0]->boundary.max() = POINT2D(center.x(), center.y());
    
    node->children[1] = std::make_unique<SceneNode>();
    node->children[1]->boundary.min() = POINT2D(center.x(), node->boundary.min().y());
    node->children[1]->boundary.max() = POINT2D(node->boundary.max().x(), center.y());
    
    node->children[2] = std::make_unique<SceneNode>();
    node->children[2]->boundary.min() = POINT2D(node->boundary.min().x(), center.y());
    node->children[2]->boundary.max() = POINT2D(center.x(), node->boundary.max().y());
    
    node->children[3] = std::make_unique<SceneNode>();
    node->children[3]->boundary.min() = POINT2D(center.x(), center.y());
    node->children[3]->boundary.max() = POINT2D(node->boundary.max().x(), node->boundary.max().y());
    
    // 将当前节点的item重新分配到子节点
    for (auto& weak_item : node->items) {
        if (auto item = weak_item.lock()) {
            RECT_BOX item_boundary;
            item_boundary.min() = item->getBoundingBoxMin();
            item_boundary.max() = item->getBoundingBoxMax();
            
            for (int i = 0; i < 4; ++i) {
                if (node->children[i]->boundary.intersects(item_boundary)) {
                    node->children[i]->items.push_back(item);
                }
            }
        }
    }
    
    // 清空当前节点的item
    node->items.clear();
}

bool SCHEMATIC_SCENE::should_split(const SceneNode* node) const {
    // 简单的分裂策略：当节点中的item数量超过阈值时分裂
    const int MAX_ITEMS_PER_NODE = 4;
    return node->items.size() > MAX_ITEMS_PER_NODE;
}

std::vector<std::shared_ptr<eda::graphics::VIEW_ITEM>> SCHEMATIC_SCENE::get_all_items() {
        return {m_all_items.begin(), m_all_items.end()};
    }


} // namespace core
} // namespace eda