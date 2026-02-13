#include <iostream>
// #include <Eigen/Core>
// #include <Eigen/Geometry>
#include <windows.h>
#include <core/core_basic_types.h>



int main()
{

    SetConsoleOutputCP(CP_UTF8); // 输出编码设为UTF-8
    SetConsoleCP(CP_UTF8);       // 输入编码也设为UTF-8（可选）

    //创建一个二维平移变换，平移向量为(1, 2)
    TRANSLATION2D translate(1.0, 2.0);

    std::cout << "-----------------------------" << std::endl;
    std::cout << "二维变换：   " << translate.vector().transpose() << std::endl;

    return 0;
}