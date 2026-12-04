---
name: qt-interaction-unit-tests
description: 为 Qt6/C++ 桌面交互层（面板、画布拖放、交互工具）补 gtest 单测并修复可测性缺口。当用户要求给 UI/交互代码补测试、提升覆盖率，或为阻塞式 Qt 调用加测试接缝时使用。不用于通用 TDD 或非 Qt 项目。
---

# Qt 交互层补单测

针对本仓库的 Qt6/C++20 交互层（`dialogs/`、`view/`、`schematic/interactions/`）补充 gtest 用例。目标是覆盖真实的信号连线、事件处理与阻塞调用，而不是重复 core 层已有的逻辑测试。

## 1. 先摸清测试目标边界

| 目标 | Application 类型 | 可覆盖范围 |
|---|---|---|
| `eda_core_tests` | 无 Qt | 纯 `core/`（Document、commands、connectivity、JSON） |
| `eda_editor_tests` | `QGuiApplication` | `EditorController`、`ToolController`、各 action；**不能**实例化 `QWidget` |
| `eda_view_tests` | `QApplication` + offscreen | `QWidget` 面板、`CANVAS_SHOW`、拖放、渲染 |

硬性规则：**一个 target 只能有一个 `main()`**，固定放在该 target 的主测试文件里（如 `qa/view/canvas_drag_test.cpp`）。同 target 新增的测试文件不要写 `main()`，否则链接重复符号。

新增 `QWidget` 相关测试一律进 `eda_view_tests`，并在 `qa/CMakeLists.txt` 的 `add_executable` 里补上被测 `.cpp`（路径用 `../`）和新测试文件。

## 2. 按缺口类型选手法

| 缺口 | 手法 |
|---|---|
| 信号 → 槽连线未测 | `QMetaObject::invokeMethod(obj, "signalName", Q_ARG(T, v))` 直接发射信号 |
| 阻塞调用（`QDrag::exec`、`QColorDialog::getColor`、`QFileDialog`） | 把调用点改成 `protected virtual`，测试子类 override 并记录参数 |
| `protected` 事件处理器（`dragEnterEvent`、`eventFilter`） | 测试子类 `using Base::handler;` 把方法提升为 public 直接调用 |
| 面板内部控件无公开访问器 | `findChild<T*>()`；树形控件用 `QTreeWidget::itemWidget(item, col)` |
| 依赖几何（命中测试、坐标换算） | 先 `resize()` + `show()` + `QCoreApplication::processEvents()`，再用 `visualItemRect()` 取真实坐标 |

已验证的两种接缝写法：

```cpp
// 暴露受保护的事件处理器，绕开 Qt 对未显示窗口不派发 DragMove/Drop 的限制
class TEST_CANVAS : public CANVAS_SHOW {
public:
    using CANVAS_SHOW::CANVAS_SHOW;
    using CANVAS_SHOW::dragEnterEvent;
    using CANVAS_SHOW::dropEvent;
};
```

```cpp
// 通过虚函数接缝拦截阻塞的 QDrag::exec，生产行为保持不变
class TEST_PANEL : public COMPONENT_LIBRARY_PANEL {
public:
    using COMPONENT_LIBRARY_PANEL::COMPONENT_LIBRARY_PANEL;
    using COMPONENT_LIBRARY_PANEL::eventFilter;
    int drag_count = 0;
    QTreeWidgetItem* last_drag_item = nullptr;
protected:
    void start_drag(QTreeWidgetItem* item) override
    {
        ++drag_count;
        last_drag_item = item;
    }
};
```

把方法改为 `virtual` 时，头文件注释要说明"仅作为单测接缝，生产行为不变"。

## 3. 断言原则

- **事务性**：一次用户操作 = `revision()` 加 1、`size()` 按预期变化；撤销一步整体回滚。
- **失败不落库**：非法输入后同时断言 `revision()` 与 `size()` 不变，而不只是"没抛异常"。
- **级联关系**：用 `children_of(id).size()` 验证 Pin 跟随 Component。
- **浮点**：位置比较用 `EXPECT_NEAR(..., 1e-9)`；90° 整数倍旋转应精确回到初值。
- **负例必测**：空字符串、重复位号、越界下标、非数字 MIME 载荷。
- 快照对比优先于逐字段硬编码，尤其验证旋转/镜像前后的引脚集合。

## 4. 构建与验证

调用仓库脚本，或手工执行同等命令：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .trae/skills/qt-interaction-unit-tests/scripts/build-and-test.ps1
```

脚本会先加载 VS DevShell（修补 sandbox 下为空的 `INCLUDE`），再 `cmake --build --preset "Build Debug"` 与 `ctest --preset "Test Debug"`。

只有 ctest 输出 `100% tests passed` 才算完成；编译通过不等于通过。

## 5. 已知陷阱

- 把非虚函数改成虚函数后，旧的 `.obj` 仍按静态绑定，子类 override 会**静默不生效**。必须 `cmake --build --preset "Build Debug" --target <target> --clean-first` 重建。
- 未 `show()` 的 `QWidget` 收不到 DragMove/Drop 派发（DragEnter 可以），不要用 `QCoreApplication::sendEvent` 绕过。
- `QComboBox` 用 `activated(int)`、`QLineEdit` 用 `editingFinished`、`QCheckBox` 用 `toggled(bool)`；用 `QMetaObject::invokeMethod` 发射时注意参数类型完全匹配。
- sandbox 下 `INCLUDE` 常为空导致 `C1083: 无法打开 "cstddef"`；`cmd /c vcvars64.bat` 被拦截，只能用 PowerShell + `Enter-VsDevShell`。
- 根 `CMakeLists.txt` 的 MSVC `/utf-8` 是中文注释必需的，不要移除。
- 测试统一以 `QT_QPA_PLATFORM=offscreen` 运行（`gtest_discover_tests` 的 `ENVIRONMENT` 属性已配置）。
- 含中文的 `.ps1` 必须保存为 UTF-8 **带 BOM**；PowerShell 5.1 会按 ANSI 解析无 BOM 文件并报 `Unexpected token`。

## 6. 代码风格

- 用例名 `TEST(套件名, 完整行为句子)`，如 `DragGestureDetectsThresholdAndStartsDrag`。
- 注释用中文，解释"为什么这样测"，不重复代码字面含义。
- 复用同 target 内的辅助函数（如 `find_component_id`、`sorted_pin_positions`），不要为单个用例造抽象。
