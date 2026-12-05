# SimpleEDA

基于 Qt 6 / C++20 的轻量级原理图编辑器原型，覆盖元器件放置与连线、几何图元绘制、网络标签、网表推导与导出、吸附网格与撤销重做，数据以 JSON v2 持久化。

> 项目定位：以「可运行、可测试、可扩展」为目标的桌面 EDA 原型，而不是完整的 PCB 设计套件。

## 目录

- [功能特性](#功能特性)
- [技术栈](#技术栈)
- [环境要求](#环境要求)
- [快速开始](#快速开始)
- [测试](#测试)
- [目录结构](#目录结构)
- [文档索引](#文档索引)
- [当前限制](#当前限制)
- [许可证](#许可证)

## 功能特性

### 文件与编辑

- 新建 / 打开 / 保存 / 另存为，JSON v2 格式，加载失败不破坏当前文档。
- 基于 `ChangeSet` 的事务式编辑：一次用户操作对应一步撤销/重做，支持组合命令与导线端点移动命令。
- 框选、Ctrl 加选、全选、删除、方向键平移（Shift 精调）。
- 复制 / 剪切 / 粘贴 / 重复（Ctrl+C / X / V / D）：粘贴自动重分配对象 ID 与器件位号，连续粘贴逐步偏移，整份副本一步撤销。
- 对齐：左 / 右 / 顶 / 底 / 水平居中 / 垂直居中，按包围盒对齐，器件引脚随本体平移。
- 层级：置于顶层 / 底层、上移 / 下移一层；绘制、文字叠加与命中测试共用 `(z_order, ObjectId)` 顺序，多对象一步撤销。
- 元器件旋转（Q / E）与镜像（H / V），支持菜单 / 工具栏与快捷键。
- 选择筛选器：按实体类型限制可选中对象。

### 绘制工具

| 工具 | 说明 |
| --- | --- |
| Select | 选择、框选、拖动对象、拖拽导线端点 |
| Wire | 连续布线，自动规划连接点（Junction），支持正交 / 45° 约束 |
| NetLabel | 放置网络标签，按标签名参与网络推导 |
| Port | 放置端口，命名所在网络（端口名优先于标签名），支持输入 / 输出 / 双向 / 无源方向 |
| Bus | 两点式总线线段，可命名如 `A[7:0]`，展开成员网络清单 |
| Bus Entry | 从总线侧到导线侧放置入口，按真实连接核对总线成员，支持落在导线中段 |
| Text | 放置装饰文字，支持多行、左 / 中 / 右对齐、粗体、斜体、颜色、字高与旋转 |
| Line / Rectangle / Circle / Arc | 基础几何图元，多段式交互预览 |
| Polyline / Spline | 折线与样条，逐点添加、右键或 Enter 完成 |
| Point | 放置参考点 |

### 元器件与电气

- 元器件库 Dock：内置 R / C / U 模板，支持搜索、单击装载、拖拽到画布放置。
- 元器件库 JSON 导入 / 导出。
- 元器件属性编辑（位号、值、封装、制造商料号）与引脚属性编辑（电气类型、方向、可见性）。
- 实时网表推导：网络、引脚、导线、连接点统计，标签冲突提示，单点网络提示；总线按 Bus Entry 显示真实成员连接。
- 网表导出为 CSV。
- BOM 导出为 CSV：按值 + 封装 + 制造商料号分组，统计数量与位号列表（自然排序）。
- 基础 ERC 检查：重复 / 缺失位号、未连接引脚、网络标签冲突、多输出驱动与 Bus Entry 拓扑 / 成员错误，按错误 / 警告分级展示。

### 视图与吸附

- OpenGL 画布：缩放、平移、居中。
- 统一吸附体系 `SNAP_SETTINGS`：引脚端点 → 对象锚点 → 网格 → 自由坐标。
- 默认网格 1.27 mm，可在网格工具栏切换 0.635 / 1.27 / 2.54 / 5.08 mm。
- 按住 `Alt` 临时自由定位；`Shift` 或 `O` 切换正交 / 45° 约束。
- 引脚吸附高亮（橙色圆环）、状态栏坐标与 Snap 状态显示。
- 网格显示与吸附设置持久化到配置文件，启动时恢复。

## 技术栈

| 类别 | 选型 |
| --- | --- |
| 语言标准 | C++20 |
| UI 框架 | Qt 6（Core / Gui / Widgets / OpenGLWidgets） |
| 停靠布局 | Qt Advanced Docking System（ADS，预编译产物随项目分发于 `3rdlib/`） |
| 数学库 | Eigen3 |
| JSON | nlohmann_json |
| 日志 | spdlog / fmt |
| 测试 | GoogleTest + CTest |
| 构建 | CMake 3.16+，Ninja 或 Visual Studio 2022 |
| 包管理 | vcpkg（manifest 模式） |

## 环境要求

- Windows 10 / 11（x64）
- Visual Studio 2022，安装「使用 C++ 的桌面开发」与 Windows 10/11 SDK
- CMake 3.16 及以上
- Qt 6（建议 6.10.x msvc2022_64）
- vcpkg

推荐设置以下环境变量：

```powershell
# Qt 安装目录（CMake 也可通过 CMAKE_PREFIX_PATH 指定）
$env:Qt6_DIR = "D:/Qt/6.10.2/msvc2022_64"

# vcpkg 根目录，CMakePresets.json 通过该变量定位工具链
$env:VCPKG_ROOT = "D:/Vcpkg/vcpkg"
```

> 未安装 Windows SDK 时 vcpkg 无法编译依赖，请先补齐。

## 快速开始

在「x64 Native Tools Command Prompt for VS 2022」或已加载 VS 开发环境的 PowerShell 中执行：

```powershell
# 配置（Ninja Debug，自动启用测试）
cmake --preset Ninja-Debug

# 构建
cmake --build --preset "Build Debug"

# 运行
.\build\Ninja-Debug\Debug\bin\SimpleEDAd.exe
```

如需 Visual Studio 工程：

```powershell
cmake --preset VS2022-Debug
cmake --build --preset "Build Debug"
# 产物：build/VS2022-Debug/Debug/bin/SimpleEDAd.exe
```

首次配置会由 vcpkg 安装 `vcpkg.json` 中的依赖（eigen3、nlohmann-json、spdlog、fmt、magic-enum、curl、gtest）。ADS 预编译产物已随项目放在 `3rdlib/`，CMake 自动定位，无需额外操作；如需升级 ADS 版本，再用同一套 Qt6 重新编译并替换 `3rdlib/` 下的产物即可。

## 测试

```powershell
ctest --preset "Test Debug" --output-on-failure
```

当前共 **119 项** gtest 用例，覆盖文档模型、场景索引、命令历史、JSON v1/v2 兼容、Port / Bus Entry / Text、Z-order、编辑器控制器、交互工具、画布拖放、属性面板与元器件库面板。

## 目录结构

```text
SimpleEDA/
├─ core/            无 Qt 依赖的核心层：几何、对象模型、文档、场景索引、命令、JSON IO
├─ common/          通用层：配置、日志、动作管理、SVG 图标等 Qt 组件
├─ schematic/       应用层：MainWindow、ToolController、交互工具、状态栏、主入口
├─ view/            OpenGL 画布、渲染器、网格、视图变换
├─ dialogs/         属性面板、网表面板、元器件库面板、选择筛选器
├─ qa/              GoogleTest 测试与测试辅助
├─ docs/            项目文档（架构、使用、配置）
└─ .trae/           规格（specs）与设计记录
```

## 文档索引

| 文档 | 内容 |
| --- | --- |
| [docs/architecture.md](docs/architecture.md) | 分层架构、数据模型、事务语义、渲染与交互框架 |
| [docs/user-guide.md](docs/user-guide.md) | 界面布局、工具操作、快捷键、吸附规则 |
| [docs/configuration.md](docs/configuration.md) | 配置文件格式、网格/吸附持久化、日志与构建配置 |
| [.trae/specs/](.trae/specs/) | 各功能增量的规格、任务与验收记录 |
| [.trae/documents/](.trae/documents/) | 重构方案与变更摘要 |

## 当前限制

- 单文档编辑，无多标签页。
- 未实现符号编辑器与自动布线。
- 总线仅支持末尾单个数字区间（如 `A[7:0]`），最多展开 64 个成员；尚无复杂总线别名与层次总线。
- 剪贴板为应用内实现，不支持跨进程复制粘贴。
- 渲染使用 OpenGL 固定管线，尚未迁移到 Shader / VBO。
- 场景索引在文档变更后重建，未做增量空间索引。

## 许可证

本项目基于 GNU General Public License v3.0 发布，详见 [LICENSE](LICENSE)。
