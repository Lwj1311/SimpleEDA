# SimpleEDA
用qt6搭建一个简单EDA工具

# 1、设置环境变量
Qt6_DIR = D:/Qt/6.10.2/msvc2022_64

# 2、vcpkg设置环境变量
VCPKG_ROOT = D:/Vcpkg/vcpkg

# 3、VS2022需要安装windows 10/11 SDK
必须要装SDK，不然VCPKAG无法编译

# 4、编译googletest
```
# 克隆源码（找个你平时放代码的地方）
git clone https://github.com/google/googletest.git
cd googletest
mkdir build && cd build

# 配置并安装（Windows 建议以管理员权限运行）
cmake .. -DCMAKE_INSTALL_PREFIX="C:/Software/googletest" # 指定安装路径
#Release
cmake --build . --config Release
cmake --install . --config Release

#Debug
cmake --build . --config Debug
cmake --install . --config Debug
```

# 5、enable_testing() 必须放在“最顶层”
这是一个 CMake 的硬性规定：enable_testing()（或者 include(CTest)）必须出现在**最顶层（根目录）**的 CMakeLists.txt 中。

# 6、Vcpkg查看包版本
```
全局安装
vcpkg list eigen3
清单模式
vcpkg help manifest
vcpkg format-manifest --print-json
```

## 7、c++显示异常问题
Trae 默认可能只查找当前文件夹。如果你的变量定义在外部库（如你之前提到的 SARibbonBar）里，你需要告诉 Trae 去哪里找头文件。

解决方法：

按 Ctrl + Shift + P，输入 C/C++: Edit Configurations (UI) 并打开。

找到 包含路径 (Include path) 设置栏。

添加你的头文件路径，例如：${workspaceFolder}/3rdlib/include/**（** 表示递归搜索）。

这会同步更新项目下的 .vscode/c_cpp_properties.json 文件。