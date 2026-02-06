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