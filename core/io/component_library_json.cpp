#include "core/io/component_library_json.h"

#include "core/io/json_fields.h"

#include "core/symbol_library.h"

#include <fstream>
#include <iterator>
#include <utility>

namespace eda::core {
namespace {

constexpr std::string_view kFormat = "simpleeda-component-library";
// v2：点改成 {"x", "y"} 对象，与原理图文件统一；不支持读取 v1 的 [x, y] 数组。
constexpr std::uint64_t kFormatVersion = 2;

[[noreturn]] void fail(const std::string& message)
{
    throw ComponentLibraryJsonError(message);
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

LibrarySymbol read_symbol(const Json& value, std::size_t index)
{
    const std::string context = "symbols[" + std::to_string(index) + "]";
    if (!value.is_object()) {
        fail(context + " must be an object");
    }

    LibrarySymbol symbol;
    symbol.name = trim(read_string(required(value, "name", context), context + ".name"));
    if (symbol.name.empty()) {
        fail(context + ".name must not be empty");
    }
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
    // 多单元字段可选：旧文件缺省即单单元。
    if (const auto iterator = value.find("section"); iterator != value.end()) {
        symbol.section = static_cast<std::uint32_t>(read_u64(*iterator, context + ".section"));
    }
    if (const auto iterator = value.find("section_count"); iterator != value.end()) {
        symbol.section_count =
            static_cast<std::uint32_t>(read_u64(*iterator, context + ".section_count"));
        if (symbol.section_count == 0) {
            fail(context + ".section_count must be at least 1");
        }
    }
    if (const auto iterator = value.find("section_suffix"); iterator != value.end()) {
        symbol.section_suffix = section_suffix_style_from_name(
            read_string(*iterator, context + ".section_suffix"));
    }
    if (symbol.section >= symbol.section_count) {
        fail(context + ".section must be less than section_count");
    }

    const Json& body = optional_array(value, "body", context);
    symbol.body.reserve(body.size());
    for (std::size_t shape_index = 0; shape_index < body.size(); ++shape_index) {
        StyledShape styled = styled_shape_from_json(
            body[shape_index], context + ".body[" + std::to_string(shape_index) + "]",
            Style{});
        if (!is_valid(styled.shape) || !is_valid(styled.style)) {
            fail(context + ".body[" + std::to_string(shape_index) + "] is not a valid shape");
        }
        symbol.body.push_back(std::move(styled));
    }

    const Json& pins = optional_array(value, "pins", context);
    symbol.pins.reserve(pins.size());
    for (std::size_t pin_index = 0; pin_index < pins.size(); ++pin_index) {
        const Json& pin_value = pins[pin_index];
        if (!pin_value.is_object()) {
            fail(context + ".pins[" + std::to_string(pin_index) + "] must be an object");
        }
        Pin pin = read_pin_fields(pin_value,
                                  context + ".pins[" + std::to_string(pin_index) + "]");
        symbol.pins.push_back(std::move(pin));
    }
    return symbol;
}

Json symbol_json(const LibrarySymbol& symbol)
{
    Json value = Json::object();
    value["symbol_id"] = symbol.symbol_id;
    value["name"] = symbol.name;
    value["category"] = symbol.category;
    value["icon"] = symbol.icon;
    value["reference_prefix"] = symbol.reference_prefix;
    value["value"] = symbol.value;
    value["footprint"] = symbol.footprint;
    value["manufacturer_part_number"] = symbol.manufacturer_part_number;
    // 只在多单元时写出，保持单单元文件与旧版本一致。
    if (symbol.section_count > 1) {
        value["section"] = static_cast<std::uint64_t>(symbol.section);
        value["section_count"] = static_cast<std::uint64_t>(symbol.section_count);
        value["section_suffix"] = std::string(section_suffix_style_name(symbol.section_suffix));
    }

    Json body = Json::array();
    for (const StyledShape& shape : symbol.body) {
        body.push_back(styled_shape_json(shape));
    }
    value["body"] = std::move(body);

    Json pins = Json::array();
    for (const Pin& pin : symbol.pins) {
        Json pin_value = Json::object();
        write_pin_fields(pin_value, pin);
        pins.push_back(std::move(pin_value));
    }
    value["pins"] = std::move(pins);
    return value;
}

} // namespace

std::string to_library_json(const std::vector<LibrarySymbol>& symbols, int indent)
{
    Json root = {
        {"format", std::string(kFormat)},
        {"format_version", kFormatVersion},
        {"symbols", Json::array()},
    };
    for (const LibrarySymbol& symbol : symbols) {
        root["symbols"].push_back(symbol_json(symbol));
    }
    return root.dump(indent);
}

std::vector<LibrarySymbol> from_library_json(std::string_view text)
{
    try {
        const Json root = Json::parse(text.begin(), text.end());
        if (!root.is_object()) {
            fail("Component library root must be an object");
        }
        const std::string format = read_string(required(root, "format", "root"), "format");
        if (format != kFormat) {
            fail("Unsupported component library format '" + format + "'");
        }
        const std::uint64_t version = read_u64(required(root, "format_version", "root"),
                                               "format_version");
        if (version != kFormatVersion) {
            fail("Unsupported component library format version " + std::to_string(version) +
                 " (expected " + std::to_string(kFormatVersion) + ")");
        }
        const Json& symbols = required(root, "symbols", "root");
        if (!symbols.is_array()) {
            fail("symbols must be an array");
        }

        std::vector<LibrarySymbol> result;
        result.reserve(symbols.size());
        for (std::size_t index = 0; index < symbols.size(); ++index) {
            result.push_back(read_symbol(symbols[index], index));
        }
        if (result.empty()) {
            fail("Component library contains no symbols");
        }
        return result;
    } catch (const ComponentLibraryJsonError&) {
        throw;
    } catch (const std::exception& error) {
        throw ComponentLibraryJsonError(std::string("Invalid component library JSON: ") +
                                        error.what());
    }
}

void save_library_json(const std::vector<LibrarySymbol>& symbols,
                       const std::filesystem::path& path,
                       int indent)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        throw ComponentLibraryJsonError("Cannot open component library for writing: " +
                                        path.string());
    }
    const std::string text = to_library_json(symbols, indent);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.flush();
    if (!stream) {
        throw ComponentLibraryJsonError("Cannot write component library: " + path.string());
    }
}

std::vector<LibrarySymbol> load_library_json(const std::filesystem::path& path)
{
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw ComponentLibraryJsonError("Cannot open component library for reading: " +
                                        path.string());
    }
    const std::string text{std::istreambuf_iterator<char>(stream),
                           std::istreambuf_iterator<char>()};
    if (stream.bad()) {
        throw ComponentLibraryJsonError("Cannot read component library: " + path.string());
    }
    return from_library_json(text);
}

} // namespace eda::core
