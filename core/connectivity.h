#pragma once

#include "core/document.h"

#include <string>
#include <string_view>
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
    // 端口与标签一样命名所在网络；端口名优先于标签名。
    std::vector<ObjectId> ports;
    std::vector<std::string> port_texts;
    // 电源符号名（电源引脚所属器件的 value，缺省回退引脚名）：排在端口/标签之后、自动名之前。
    std::vector<std::string> power_texts;
    // 图纸入口：父图纸中的层次连接点，层次网表按名称与子图纸端口合并网络。
    std::vector<ObjectId> sheet_entries;
    std::vector<std::string> sheet_entry_texts;
    // 导线侧接入本网络的总线入口；BusEntry.start 不参与短接。
    std::vector<ObjectId> bus_entries;
};

// 总线信息：Bus 不短接网络，仅按名字展开成员清单供核对。
struct BusInfo {
    ObjectId id;
    std::string name;
    // 由 Bus 自身及落在其线段上的 NetLabel / Port 总线名展开的成员清单。
    std::vector<std::string> members;
    // 起点落在本总线上的全部入口，以及经入口实际连接成功的成员名。
    std::vector<ObjectId> entries;
    std::vector<std::string> connected_members;
};

struct Netlist {
    std::vector<Net> nets;
    // 同一网络出现多个不同命名文本（NetLabel / Port）时的冲突描述，供后续 ERC 使用。
    std::vector<std::string> label_conflicts;
    std::vector<BusInfo> buses;
    // 总线入口未唯一落在总线上、导线侧无网络、成员不匹配等错误。
    std::vector<std::string> bus_errors;
};

// 从文档连接拓扑推导网络集合。
// 规则：位置距离在 epsilon 内的端点视为同一节点；导线连接其两端；
// 连接点（Junction）落在导线中段时把该导线并入该连接点所在网络；
// BusEntry 仅将导线侧 end 接入网络，支持落在导线中段，start 不参与短接。
// 仅输出至少包含一个 Pin 或一条 Wire 的网络。
[[nodiscard]] Netlist derive_netlist(const Document& document, double epsilon = 0.01);

// 展开总线名："A[7:0]" → A7..A0，"D[0:3]" → D0..D3。
// 要求前缀非空、区间位于末尾且成员数不超过 64；不满足时返回空列表。
[[nodiscard]] std::vector<std::string> expand_bus_name(std::string_view name);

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
