#pragma once

#include "core/document.h"

#include <string>
#include <vector>

namespace eda::core {

// 一个网络（Net）：由连接拓扑推导出的等电位集合，不持久化。
struct Net {
    std::string name;
    std::vector<ObjectId> pins;
    std::vector<ObjectId> wires;
    std::vector<ObjectId> junctions;
    std::vector<ObjectId> labels;
    std::vector<std::string> label_texts;
};

struct Netlist {
    std::vector<Net> nets;
    // 同一网络出现多个不同网络标签文本时的冲突描述，供后续 ERC 使用。
    std::vector<std::string> label_conflicts;
};

// 从文档连接拓扑推导网络集合。
// 规则：位置距离在 epsilon 内的端点视为同一节点；导线连接其两端；
// 连接点（Junction）落在导线中段时把该导线并入该连接点所在网络。
// 仅输出至少包含一个 Pin 或一条 Wire 的网络。
[[nodiscard]] Netlist derive_netlist(const Document& document, double epsilon = 0.01);

// 规划新增导线时需要自动插入的连接点位置：
// 1) 新导线端点落在已有导线中段（不含端点重合）；
// 2) 已有导线端点落在新导线中段（T 型反接）；
// 3) 两条导线在中段严格相交。
// 结果按 epsilon 去重，并跳过已存在 Junction / Pin 的位置；
// ignore 用于排除正在移动/改写的导线自身。
[[nodiscard]] std::vector<Point2> plan_junctions(const Document& document,
                                                 const Point2& start,
                                                 const Point2& end,
                                                 double epsilon = 0.01,
                                                 ObjectId ignore = {});

} // namespace eda::core
