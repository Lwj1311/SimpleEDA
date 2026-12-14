#include "core/io/symbol_library_json.h"

#include "core/io/json_fields.h"

#include <fstream>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

namespace eda::core {
namespace {

constexpr std::string_view kFormat = "simpleeda-symbol-library";
constexpr std::uint64_t kFormatVersion = 1;

[[noreturn]] void fail(const std::string& message)
{
    throw SymbolLibraryJsonError(message);
}

std::string trim(std::string text)
{
    const auto is_space = [](unsigned char character) {
        return character == ' ' || character == '\t' || character == '\r' || character == '\n';
    };
    std::size_t begin = 0;
    while (begin < text.size() && is_space(static_cast<unsigned char>(text[begin]))) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin && is_space(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::string optional_string(const Json& value, const char* key, const std::string& context)
{
    const auto iterator = value.find(key);
    if (iterator == value.end()) {
        return std::string{};
    }
    return read_string(*iterator, context + "." + key);
}

const Json& optional_array(const Json& value, const char* key, const std::string& context)
{
    static const Json empty = Json::array();
    const auto iterator = value.find(key);
    if (iterator == value.end()) {
        return empty;
    }
    if (!iterator->is_array()) {
        fail(context + "." + key + " must be an array");
    }
    return *iterator;
}

std::string read_enum(const Json& value, const char* key, const std::string& context,
                      std::string fallback)
{
    const auto iterator = value.find(key);
    if (iterator == value.end()) {
        return fallback;
    }
    return read_string(*iterator, context + "." + key);
}

PortDirection port_direction_from_text(const std::string& text, const std::string& context)
{
    if (text == "input") {
        return PortDirection::Input;
    }
    if (text == "output") {
        return PortDirection::Output;
    }
    if (text == "bidirectional") {
        return PortDirection::Bidirectional;
    }
    if (text == "passive") {
        return PortDirection::Passive;
    }
    fail(context + " has unsupported port direction '" + text + "'");
}

SymbolSection read_section(const Json& value, const std::string& context)
{
    if (!value.is_object()) {
        fail(context + " must be an object");
    }

    SymbolSection section;
    section.name = optional_string(value, "name", context);

    const Json& body = optional_array(value, "body", context);
    section.body.reserve(body.size());
    for (std::size_t index = 0; index < body.size(); ++index) {
        const std::string item_context = context + ".body[" + std::to_string(index) + "]";
        StyledShape item = styled_shape_from_json(body[index], item_context, Style{});
        if (!is_valid(item.shape) || !is_valid(item.style)) {
            fail(item_context + " is not a valid shape");
        }
        section.body.push_back(std::move(item));
    }

    const Json& pins = optional_array(value, "pins", context);
    section.pins.reserve(pins.size());
    for (std::size_t index = 0; index < pins.size(); ++index) {
        const std::string pin_context = context + ".pins[" + std::to_string(index) + "]";
        const Pin pin = read_pin_fields(pins[index], pin_context);
        SymbolPin converted;
        converted.position = pin.position;
        converted.number = pin.number;
        converted.name = pin.name;
        converted.electrical_type = pin.electrical_type;
        converted.orientation = pin.orientation;
        converted.length = pin.length;
        section.pins.push_back(std::move(converted));
    }
    return section;
}

SymbolDefinition read_symbol(const Json& value, std::size_t index)
{
    const std::string context = "symbols[" + std::to_string(index) + "]";
    if (!value.is_object()) {
        fail(context + " must be an object");
    }

    SymbolDefinition symbol;
    // class 缺失按 part 容错。
    symbol.symbol_class =
        symbol_class_from_name(read_enum(value, "class", context, "part"));
    symbol.name = trim(read_string(required(value, "name", context), context + ".name"));
    symbol.symbol_id = optional_string(value, "symbol_id", context);
    if (symbol.symbol_id.empty()) {
        symbol.symbol_id = "imported." + symbol.name;
    }
    symbol.category = optional_string(value, "category", context);
    symbol.icon = optional_string(value, "icon", context);
    symbol.reference_prefix = optional_string(value, "reference_prefix", context);
    if (symbol.reference_prefix.empty()) {
        symbol.reference_prefix = "U";
    }
    symbol.value = optional_string(value, "value", context);
    symbol.footprint = optional_string(value, "footprint", context);
    symbol.manufacturer_part_number = optional_string(value, "manufacturer_part_number", context);
    symbol.description = optional_string(value, "description", context);
    symbol.unit_kind =
        unit_kind_from_name(read_enum(value, "unit_kind", context, "heterogeneous"));
    symbol.suffix_style =
        section_suffix_style_from_name(read_enum(value, "suffix_style", context, "letter"));
    symbol.port_direction = port_direction_from_text(
        read_enum(value, "port_direction", context, "input"), context);

    const Json& sections = optional_array(value, "sections", context);
    symbol.sections.reserve(sections.size());
    for (std::size_t section_index = 0; section_index < sections.size(); ++section_index) {
        symbol.sections.push_back(
            read_section(sections[section_index],
                         context + ".sections[" + std::to_string(section_index) + "]"));
    }

    const Json& entries = optional_array(value, "frame_entries", context);
    symbol.frame_entries.reserve(entries.size());
    for (std::size_t entry_index = 0; entry_index < entries.size(); ++entry_index) {
        const Json& entry = entries[entry_index];
        const std::string entry_context =
            context + ".frame_entries[" + std::to_string(entry_index) + "]";
        FrameEntry converted;
        converted.name = read_string(required(entry, "name", entry_context),
                                     entry_context + ".name");
        converted.direction = port_direction_from_text(
            read_enum(entry, "direction", entry_context, "input"), entry_context);
        converted.edge =
            frame_edge_from_name(read_enum(entry, "edge", entry_context, "left"));
        if (const auto iterator = entry.find("offset"); iterator != entry.end()) {
            converted.offset = read_double(*iterator, entry_context + ".offset");
        }
        symbol.frame_entries.push_back(std::move(converted));
    }

    if (const std::string message = validate_symbol(symbol); !message.empty()) {
        fail(context + ": " + message);
    }
    return symbol;
}

Json section_json(const SymbolSection& section)
{
    Json value = Json::object();
    value["name"] = section.name;

    Json body = Json::array();
    for (const StyledShape& item : section.body) {
        body.push_back(styled_shape_json(item));
    }
    value["body"] = std::move(body);

    Json pins = Json::array();
    for (const SymbolPin& pin : section.pins) {
        Pin converted;
        converted.position = pin.position;
        converted.number = pin.number;
        converted.name = pin.name;
        converted.electrical_type = pin.electrical_type;
        converted.orientation = pin.orientation;
        converted.length = pin.length;
        Json pin_value = Json::object();
        write_pin_fields(pin_value, converted);
        pins.push_back(std::move(pin_value));
    }
    value["pins"] = std::move(pins);
    return value;
}

Json symbol_json(const SymbolDefinition& symbol)
{
    Json value = Json::object();
    value["class"] = std::string(symbol_class_name(symbol.symbol_class));
    value["symbol_id"] = symbol.symbol_id;
    value["name"] = symbol.name;
    if (!symbol.category.empty()) {
        value["category"] = symbol.category;
    }
    if (!symbol.icon.empty()) {
        value["icon"] = symbol.icon;
    }
    if (!symbol.description.empty()) {
        value["description"] = symbol.description;
    }

    switch (symbol.symbol_class) {
    case SymbolClass::Part:
        value["reference_prefix"] = symbol.reference_prefix;
        value["unit_kind"] = std::string(unit_kind_name(symbol.unit_kind));
        value["suffix_style"] = std::string(section_suffix_style_name(symbol.suffix_style));
        if (!symbol.value.empty()) {
            value["value"] = symbol.value;
        }
        if (!symbol.footprint.empty()) {
            value["footprint"] = symbol.footprint;
        }
        if (!symbol.manufacturer_part_number.empty()) {
            value["manufacturer_part_number"] = symbol.manufacturer_part_number;
        }
        break;
    case SymbolClass::Power:
        if (!symbol.value.empty()) {
            value["value"] = symbol.value;
        }
        break;
    case SymbolClass::Port:
        value["port_direction"] = std::string(port_direction_name(symbol.port_direction));
        break;
    case SymbolClass::SheetFrame: {
        Json entries = Json::array();
        for (const FrameEntry& entry : symbol.frame_entries) {
            entries.push_back(Json{
                {"name", entry.name},
                {"direction", std::string(port_direction_name(entry.direction))},
                {"edge", std::string(frame_edge_name(entry.edge))},
                {"offset", entry.offset},
            });
        }
        value["frame_entries"] = std::move(entries);
        break;
    }
    }

    Json sections = Json::array();
    for (const SymbolSection& section : symbol.sections) {
        sections.push_back(section_json(section));
    }
    value["sections"] = std::move(sections);
    return value;
}

} // namespace

std::string to_symbol_library_json(const SymbolLibrary& library, int indent)
{
    Json root = {
        {"format", std::string(kFormat)},
        {"format_version", kFormatVersion},
        {"symbols", Json::array()},
    };
    for (const SymbolDefinition& symbol : library.symbols) {
        if (const std::string message = validate_symbol(symbol); !message.empty()) {
            fail(message);
        }
        root["symbols"].push_back(symbol_json(symbol));
    }
    return root.dump(indent);
}

SymbolLibrary from_symbol_library_json(std::string_view text)
{
    try {
        const Json root = Json::parse(text.begin(), text.end());
        if (!root.is_object()) {
            fail("Symbol library root must be an object");
        }
        const std::string format = read_string(required(root, "format", "root"), "format");
        if (format != kFormat) {
            fail("Unsupported symbol library format '" + format + "'");
        }
        const std::uint64_t version =
            read_u64(required(root, "format_version", "root"), "format_version");
        if (version != kFormatVersion) {
            fail("Unsupported symbol library format version " + std::to_string(version) +
                 " (expected " + std::to_string(kFormatVersion) + ")");
        }

        const Json& symbols = required(root, "symbols", "root");
        if (!symbols.is_array()) {
            fail("symbols must be an array");
        }
        if (symbols.empty()) {
            fail("Symbol library contains no symbols");
        }

        SymbolLibrary library;
        library.symbols.reserve(symbols.size());
        for (std::size_t index = 0; index < symbols.size(); ++index) {
            library.symbols.push_back(read_symbol(symbols[index], index));
        }
        return library;
    } catch (const SymbolLibraryJsonError&) {
        throw;
    } catch (const std::exception& error) {
        throw SymbolLibraryJsonError(std::string("Invalid symbol library JSON: ") +
                                     error.what());
    }
}

void save_symbol_library_json(const SymbolLibrary& library, const std::filesystem::path& path,
                              int indent)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        throw SymbolLibraryJsonError("Cannot open symbol library for writing: " + path.string());
    }
    const std::string text = to_symbol_library_json(library, indent);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.flush();
    if (!stream) {
        throw SymbolLibraryJsonError("Cannot write symbol library: " + path.string());
    }
}

SymbolLibrary load_symbol_library_json(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw SymbolLibraryJsonError("Cannot open symbol library: " + path.string());
    }
    const std::string text((std::istreambuf_iterator<char>(stream)),
                           std::istreambuf_iterator<char>());
    return from_symbol_library_json(text);
}

} // namespace eda::core