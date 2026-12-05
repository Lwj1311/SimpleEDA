# 配置说明

## 1. 配置文件

配置文件由 `EDA_JSON_SETTINGS` 管理，路径为系统临时目录：

```text
%TEMP%\simple_eda_config.json
```

- 启动时自动读取；文件不存在时写出默认配置。
- 解析失败时回退到默认值，不会导致程序退出。
- 网格显示、吸附开关、网格大小在修改后立即写回。

## 2. 配置结构

```json
{
  "general": {
    "theme": "Dark",
    "language": "en_US",
    "auto_save_intervals": 600,
    "workspace_path": "./projects"
  },
  "render": {
    "background_color": "blue",
    "grid_visible": true,
    "grid_snap": true,
    "grid_size_default": 1.27,
    "grid_size_zoom_in": 0.1,
    "grid_size_zoom_out": 1.0,
    "zoom_threshold_in": 2.0,
    "zoom_threshold_out": 0.5,
    "anti_aliasing": true
  },
  "design_rules": {
    "min_trace_width_mil": 10.0,
    "min_clearance_mil": 10.0,
    "via_diameter_mil": 30.0,
    "via_drill_mil": 15.0
  },
  "short_cuts": {
    "key_map": {
      "draw_track": "W",
      "place_component": "A",
      "delete": "Delete"
    }
  }
}
```

## 3. 字段说明

### general

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `theme` | `Dark` | 主题（预留） |
| `language` | `en_US` | 界面语言（预留） |
| `auto_save_intervals` | 600 | 自动保存间隔，秒（预留） |
| `workspace_path` | `./projects` | 工作区路径（预留） |

> `general` 目前仅持久化，尚未接入界面行为。

### render

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `background_color` | `blue` | 画布背景色（预留） |
| `grid_visible` | `true` | 是否显示网格，**已生效并持久化** |
| `grid_snap` | `true` | 是否启用网格/锚点/引脚吸附，**已生效并持久化** |
| `grid_size_default` | `1.27` | 当前网格大小（mm），**已生效并持久化** |
| `grid_size_zoom_*` / `zoom_threshold_*` | — | 缩放联动网格（预留） |
| `anti_aliasing` | `true` | 抗锯齿（预留） |

网格大小可选值：`0.635`、`1.27`、`2.54`、`5.08` mm。启动时若配置值不在该集合内，会回退到 `1.27`。

吸附半径固定为 `0.6 × 网格大小`，不单独配置。

### design_rules

设计规则字段（最小线宽、最小间距、过孔直径/钻孔）已建模，当前尚未接入 DRC 检查。

### short_cuts

快捷键映射已建模，当前界面快捷键在代码中固定，尚未读取该配置。

## 4. 吸附配置的代码入口

运行时吸附参数由 `SNAP_SETTINGS` 统一管理（`schematic/snap_settings.h`）：

| 字段 | 默认值 | 说明 |
| --- | --- | --- |
| `grid_size_mm` | 1.27 | 网格大小 |
| `grid_visible` | true | 网格显示 |
| `snap_enabled` | true | 吸附总开关 |
| `snap_to_pins` | true | 引脚吸附 |
| `snap_to_anchors` | true | 对象锚点吸附 |
| `pin_radius_ratio` | 0.6 | 吸附半径 = 比例 × 网格 |

其中前三项通过网格工具栏修改并写入配置文件；`snap_to_pins`、`snap_to_anchors`、`pin_radius_ratio` 目前仅代码配置。

## 5. 日志

- 日志目录：`<项目根>/log`，文件：`eda_debug.log`。
- Debug 构建下项目根固定为开发目录（见 `common/utils/app_path.cpp`）；Release 构建取可执行文件所在目录的上一级。
- 日志初始化在 `main()` 最先执行，记录启动、配置加载与关键操作。

## 6. 构建配置

### 6.1 CMake 预设

| 预设 | 生成器 | 用途 |
| --- | --- | --- |
| `VS2022-Debug` | Visual Studio 17 2022 | IDE 调试工程 |
| `VS2022-Release` | Visual Studio 17 2022 | Release 工程 |
| `Ninja-Debug` | Ninja | 命令行快速构建（默认） |
| `Ninja-Release` | Ninja | Release 构建 |

构建/测试预设：

- `Build Debug`、`Build Release`
- `Test Debug`、`Test Release`

### 6.2 关键 CMake 变量

| 变量 | 说明 |
| --- | --- |
| `CMAKE_TOOLCHAIN_FILE` | 指向 `$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake` |
| `BUILD_TESTING` | 预设中默认 `ON`，控制 `qa/` 是否参与构建 |

### 6.3 依赖

`vcpkg.json` 声明的依赖：`magic-enum`、`nlohmann-json`、`eigen3`、`spdlog`、`fmt`、`curl`、`gtest`。Qt Advanced Docking System（ADS）的预编译产物随项目放在 `3rdlib/`，根 `CMakeLists.txt` 将其注入 `CMAKE_PREFIX_PATH`，子目录通过 `find_package(qtadvanceddocking-qt6)` 定位，不经过 vcpkg。

### 6.4 输出目录

- Ninja（单配置）：`build/Ninja-Debug/Debug/bin/SimpleEDAd.exe`
- Visual Studio（多配置）：`build/VS2022-Debug/Debug/bin/SimpleEDAd.exe`

Debug 可执行文件带 `d` 后缀（`CMAKE_DEBUG_POSTFIX`）。

### 6.5 编译选项

- C++20，关闭编译器扩展（`CMAKE_CXX_EXTENSIONS OFF`）。
- MSVC 统一使用 `/utf-8` 解析源码，避免中文注释乱码。
- 定义 `NOMINMAX`，避免 Windows 宏与标准库冲突。
