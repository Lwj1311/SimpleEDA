#include "core/erc.h"

#include "core/connectivity.h"

#include <algorithm>
#include <cstdio>
#include <map>

namespace eda::core {
namespace {

std::string pin_display_name(const Document& document, ObjectId pin_id) {
    const Object* object = document.find(pin_id);
    const Pin* pin = object != nullptr ? std::get_if<Pin>(&object->entity) : nullptr;
    if (pin == nullptr) {
        return "?";
    }
    std::string reference = "?";
    if (const Object* parent = document.find(pin->parent_id)) {
        if (const Component* component = std::get_if<Component>(&parent->entity)) {
            if (!component->reference.empty()) {
                reference = component->reference;
            }
        }
    }
    return reference + "." + (pin->number.empty() ? std::string("?") : pin->number);
}

} // namespace

std::vector<ErcViolation> run_erc(const Document& document) {
    std::vector<ErcViolation> violations;

    std::map<std::string, std::vector<ObjectId>> components_by_reference;
    for (const auto& [id, object] : document.objects()) {
        const Component* component = std::get_if<Component>(&object.entity);
        if (component == nullptr) {
            continue;
        }
        if (component->reference.empty()) {
            char position[64];
            std::snprintf(position, sizeof(position), "%.2f, %.2f", component->position.x(),
                          component->position.y());
            violations.push_back(ErcViolation{
                ErcSeverity::Warning, "missing_reference",
                std::string("Component at (") + position + ") has an empty reference", {id}});
        } else {
            components_by_reference[component->reference].push_back(id);
        }
    }
    for (const auto& [reference, ids] : components_by_reference) {
        if (ids.size() < 2) {
            continue;
        }
        violations.push_back(ErcViolation{
            ErcSeverity::Error, "duplicate_reference",
            "Duplicate reference '" + reference + "' used by " + std::to_string(ids.size()) +
                " components",
            ids});
    }

    const Netlist netlist = derive_netlist(document);
    for (const std::string& conflict : netlist.label_conflicts) {
        violations.push_back(ErcViolation{ErcSeverity::Error, "label_conflict", conflict, {}});
    }
    for (const std::string& error : netlist.bus_errors) {
        violations.push_back(ErcViolation{ErcSeverity::Error, "bus_entry", error, {}});
    }
    for (const Net& net : netlist.nets) {
        // Output 引脚与 Output 端口都是驱动源；同一网络多个驱动源属于错误。
        std::vector<ObjectId> drivers;
        for (const ObjectId pin_id : net.pins) {
            const Object* object = document.find(pin_id);
            const Pin* pin = object != nullptr ? std::get_if<Pin>(&object->entity) : nullptr;
            if (pin != nullptr && pin->electrical_type == PinElectricalType::Output) {
                drivers.push_back(pin_id);
            }
        }
        for (const ObjectId port_id : net.ports) {
            const Object* object = document.find(port_id);
            const Port* port = object != nullptr ? std::get_if<Port>(&object->entity) : nullptr;
            if (port != nullptr && port->direction == PortDirection::Output) {
                drivers.push_back(port_id);
            }
        }
        if (drivers.size() > 1) {
            std::sort(drivers.begin(), drivers.end());
            violations.push_back(ErcViolation{
                ErcSeverity::Error, "multiple_drivers",
                "Net '" + net.name + "' has " + std::to_string(drivers.size()) +
                    " output drivers",
                std::move(drivers)});
        }

        // 只有一个引脚且没有任何导线的网络：该引脚实际未连接。
        if (net.pins.size() != 1 || !net.wires.empty()) {
            continue;
        }
        const ObjectId pin_id = net.pins.front();
        violations.push_back(ErcViolation{
            ErcSeverity::Warning, "unconnected_pin",
            "Pin " + pin_display_name(document, pin_id) + " is not connected (net '" + net.name +
                "')",
            {pin_id}});
    }

    std::stable_sort(violations.begin(), violations.end(),
                     [](const ErcViolation& lhs, const ErcViolation& rhs) {
                         if (lhs.severity != rhs.severity) {
                             return lhs.severity == ErcSeverity::Error;
                         }
                         if (lhs.rule != rhs.rule) {
                             return lhs.rule < rhs.rule;
                         }
                         return lhs.message < rhs.message;
                     });
    return violations;
}

} // namespace eda::core
