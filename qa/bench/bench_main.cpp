// 规模基线：生成合成原理图，量核心路径耗时（构建/存取/场景/选择/网表/移动/位号）。
// 只用于 P9 触发判断，不参与产品构建。

#include "core/commands.h"
#include "core/connectivity.h"
#include "core/document.h"
#include "core/io/schematic_json.h"
#include "core/scene.h"
#include "core/selection.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#endif

using namespace eda::core;
using Clock = std::chrono::steady_clock;

namespace {

double elapsed_ms(Clock::time_point start)
{
    const auto delta = Clock::now() - start;
    return std::chrono::duration<double, std::milli>(delta).count();
}

double working_set_mb()
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                             sizeof(counters))) {
        return static_cast<double>(counters.WorkingSetSize) / (1024.0 * 1024.0);
    }
#endif
    return 0.0;
}

Pin make_pin(const char* number, double x, double y, PinOrientation orientation)
{
    Pin pin;
    pin.number = number;
    pin.position = Point2(x, y);
    pin.orientation = orientation;
    pin.length = 2.54;
    return pin;
}

// 每格 = 电阻 + 2 引脚 + 2 导线（+ 每 4 格一个网络标签）。
Document generate(std::size_t target_objects, std::size_t* object_count)
{
    Document document;
    constexpr std::size_t kPerCell = 6;
    const std::size_t cells = target_objects / kPerCell + 1;
    const std::size_t columns = 50;
    std::vector<ObjectId> first_components;
    first_components.reserve(cells);

    for (std::size_t index = 0; index < cells; ++index) {
        const double x = static_cast<double>(index % columns) * 25.4;
        const double y = static_cast<double>(index / columns) * 20.0;

        Component resistor;
        resistor.reference = "R" + std::to_string(index + 1);
        resistor.value = "10k";
        resistor.footprint = "0603";
        resistor.position = Point2(x, y);
        resistor.set_shapes({eda::core::Rectangle{Point2(-2.54, -1.27), Vector2(5.08, 2.54)}});
        const ChangeSet change = document.add_component(
            resistor, {make_pin("1", x - 5.08, y, PinOrientation::Right),
                       make_pin("2", x + 5.08, y, PinOrientation::Left)});
        if (!change.added.empty()) {
            first_components.push_back(change.added.front());
        }

        document.add(Entity{Wire{Point2(x + 5.08, y), Point2(x + 20.32, y)}});
        document.add(Entity{Wire{Point2(x + 20.32, y), Point2(x + 20.32, y + 10.0)}});
        if (index % 4 == 0) {
            document.add(Entity{NetLabel{Point2(x + 20.32, y), "N" + std::to_string(index), 0.0}});
        }
    }
    *object_count = document.size();
    return document;
}

struct Row {
    std::size_t objects = 0;
    double build_ms = 0.0;
    double save_ms = 0.0;
    double load_ms = 0.0;
    double scene_ms = 0.0;
    double select_ms = 0.0;
    double netlist_ms = 0.0;
    double move_ms = 0.0;
    double ref_ms = 0.0;
    double memory_mb = 0.0;
    std::size_t nets = 0;
};

Row measure(std::size_t target_objects)
{
    Row row;
    const double before = working_set_mb();

    auto start = Clock::now();
    Document document = generate(target_objects, &row.objects);
    row.build_ms = elapsed_ms(start);

    const auto path = std::filesystem::temp_directory_path() / "simpleeda_bench.json";
    start = Clock::now();
    save_json(document, path);
    row.save_ms = elapsed_ms(start);

    start = Clock::now();
    Document loaded = load_json(path);
    row.load_ms = elapsed_ms(start);

    Scene scene;
    start = Clock::now();
    scene.rebuild(loaded);
    row.scene_ms = elapsed_ms(start);

    Selection selection;
    start = Clock::now();
    selection.select_all(loaded);
    row.select_ms = elapsed_ms(start);

    start = Clock::now();
    const Netlist netlist = derive_netlist(loaded);
    row.netlist_ms = elapsed_ms(start);
    row.nets = netlist.nets.size();

    // 交互路径：移动第一个器件（含 Scene 增量更新）。
    std::vector<ObjectId> components;
    for (const auto& [id, object] : loaded.objects()) {
        if (std::holds_alternative<Component>(object.entity)) {
            components.push_back(id);
            if (components.size() == 20) {
                break;
            }
        }
    }
    CommandHistory history;
    if (!components.empty()) {
        start = Clock::now();
        constexpr int kMoves = 10;
        for (int index = 0; index < kMoves; ++index) {
            const ChangeSet change =
                history.move(loaded, components.front(), Vector2(1.27, 0.0));
            scene.apply_change(loaded, change);
        }
        row.move_ms = elapsed_ms(start) / kMoves;
    }

    // 位号分配：位号表随放置增长，量 200 次的平均。
    start = Clock::now();
    constexpr int kAlloc = 200;
    for (int index = 0; index < kAlloc; ++index) {
        (void)loaded.next_reference("R");
    }
    row.ref_ms = elapsed_ms(start) / kAlloc;

    row.memory_mb = working_set_mb() - before;
    std::error_code error;
    std::filesystem::remove(path, error);
    return row;
}

} // namespace

int main(int argc, char** argv)
{
    std::vector<std::size_t> targets;
    if (argc > 1) {
        for (int index = 1; index < argc; ++index) {
            targets.push_back(static_cast<std::size_t>(std::stoull(argv[index])));
        }
    } else {
        targets = {5000, 25000, 50000};
    }

    std::printf("%-9s %9s %9s %9s %9s %9s %9s %9s %9s %8s %7s\n", "objects", "build",
                "save", "load", "scene", "select", "netlist", "move", "ref", "memMB",
                "nets");
    for (const std::size_t target : targets) {
        const Row row = measure(target);
        std::printf("%-9zu %9.1f %9.1f %9.1f %9.1f %9.1f %9.1f %9.3f %9.4f %8.1f %7zu\n",
                    row.objects, row.build_ms, row.save_ms, row.load_ms, row.scene_ms,
                    row.select_ms, row.netlist_ms, row.move_ms, row.ref_ms, row.memory_mb,
                    row.nets);
    }
    return 0;
}