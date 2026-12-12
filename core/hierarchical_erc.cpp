#include "core/hierarchical_erc.h"

#include "core/connectivity.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>

namespace eda::core {

namespace {

std::string net_display_name(const Net& net, std::size_t index)
{
    if (!net.port_texts.empty()) {
        return net.port_texts.front();
    }
    if (!net.label_texts.empty()) {
        return net.label_texts.front();
    }
    return "网络#" + std::to_string(index + 1);
}

std::string pin_display(const Document& document, ObjectId pin_id, const std::string& instance)
{
    const Object* object = document.find(pin_id);
    if (object == nullptr) {
        return instance + "?";
    }
    const auto* pin = std::get_if<Pin>(&object->entity);
    if (pin == nullptr) {
        return instance + "?";
    }
    std::string label = instance;
    if (const Object* parent = document.find(pin->parent_id)) {
        if (const auto* component = std::get_if<Component>(&parent->entity)) {
            label += component->reference;
        }
    }
    if (!pin->number.empty()) {
        label += '.';
        label += pin->number;
    }
    return label;
}

} // namespace

std::vector<HIER_ERC_VIOLATION> run_hierarchical_erc(SHEET_PROVIDER& provider,
                                                     const std::vector<std::uint64_t>& root_sheet_ids)
{
    const SHEET_INSTANCE_TREE tree = collect_sheet_instances(provider, root_sheet_ids);

    std::vector<HIER_ERC_VIOLATION> violations;
    for (const SHEET_INSTANCE& instance : tree.instances) {
        if (instance.document == nullptr) {
            continue;
        }
        const Document& document = *instance.document;
        const Netlist netlist = derive_netlist(document);

        for (std::size_t index = 0; index < netlist.nets.size(); ++index) {
            const Net& net = netlist.nets[index];
            const std::string name = net_display_name(net, index);

            // 1) 多输出驱动：同一网络内两个及以上输出型引脚。
            std::vector<std::string> drivers;
            for (const ObjectId pin_id : net.pins) {
                const Object* object = document.find(pin_id);
                if (object == nullptr) {
                    continue;
                }
                const auto* pin = std::get_if<Pin>(&object->entity);
                if (pin != nullptr && pin->electrical_type == PinElectricalType::Output) {
                    drivers.push_back(pin_display(document, pin_id, instance.instance));
                }
            }
            if (drivers.size() >= 2) {
                std::string message = "网络「" + name + "」存在多个输出驱动：";
                for (std::size_t driver = 0; driver < drivers.size(); ++driver) {
                    if (driver != 0) {
                        message += "、";
                    }
                    message += drivers[driver];
                }
                violations.push_back(HIER_ERC_VIOLATION{ErcSeverity::Error, "multiple_drivers",
                                                        message, instance.instance,
                                                        instance.sheet_id});
            }

            // 2) 单引脚网络：该引脚未与任何其它对象相连。
            if (net.pins.size() == 1 && net.ports.empty() && net.sheet_entries.empty()) {
                violations.push_back(HIER_ERC_VIOLATION{
                    ErcSeverity::Warning, "unconnected_pin",
                    "引脚 " + pin_display(document, net.pins.front(), instance.instance) +
                        " 未连接任何网络",
                    instance.instance, instance.sheet_id});
            }
        }

        // 3) 图纸入口未连入任何网络（没有导线、引脚或端口与之相连）。
        std::set<ObjectId> connected_entries;
        for (const Net& net : netlist.nets) {
            connected_entries.insert(net.sheet_entries.begin(), net.sheet_entries.end());
        }
        for (const auto& [object_id, object] : document.objects()) {
            const auto* entry = std::get_if<SheetEntry>(&object.entity);
            if (entry == nullptr || connected_entries.count(object_id) != 0) {
                continue;
            }
            violations.push_back(HIER_ERC_VIOLATION{
                ErcSeverity::Warning, "dangling_entry",
                "图纸入口「" + entry->name + "」未连接任何导线", instance.instance,
                instance.sheet_id});
        }
    }

    std::stable_sort(violations.begin(), violations.end(),
                     [](const HIER_ERC_VIOLATION& left, const HIER_ERC_VIOLATION& right) {
                         if (left.severity != right.severity) {
                             return left.severity == ErcSeverity::Error;
                         }
                         return left.message < right.message;
                     });
    return violations;
}

} // namespace eda::core
