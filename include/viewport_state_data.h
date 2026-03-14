#ifndef VIEWPORT_STATE_DATA_H
#define VIEWPORT_STATE_DATA_H

#include "./core/core_basic_types.h"

/**
 * @brief 视图状态数据
 * 使用 Eigen 核心类型描述画布和视口的几何状态
 */
struct VIEWPORT_STATE_DATA
{
    // --- 1. 画布属性 (逻辑空间) ---
    SIZE2D canvasSize; // 画布逻辑尺寸 (Width, Height)

    // --- 2. 变换属性 (用户易读分量) ---
    REAL scaleFactor = 1.0; // 缩放因子 (1.0 = 100%)
    VECTOR2D translateVec;  // 平移向量 (相对于原点的偏移)
    POINT2D centerPoint;    // 当前视口中心在场景中的逻辑坐标

    // --- 3. 仿射变换矩阵 (真理矩阵) ---
    // 使用 Eigen 的 Affine2d，包含旋转、缩放和平移
    MATRIX3D viewMatrix;

    RECT_BOX viewPort;

    /**
     * @brief 获取缩放百分比字符串
     */
    inline std::string getZoomString() const
    {
        return std::to_string(static_cast<int>(scaleFactor * 100)) + "%";
    }

    /**
     * @brief 获取矩阵的详细描述（用于调试或 READ_ONLY 属性）
     */

    inline std::string getMatrixDescription() const
    {
        const auto &m = viewMatrix;
        // 使用颜色或等宽字体突出数值
        return (QString("<code style='color:#2980b9;'>[%1, %2, %3]</code><br>"
                        "<code style='color:#2980b9;'>[%4, %5, %6]</code><br>"
                        "<code style='color:#7f8c8d;'>[%7, %8, %9]</code>")
                    .arg(m(0, 0), 0, 'f', 2)
                    .arg(m(0, 1), 0, 'f', 2)
                    .arg(m(0, 2), 0, 'f', 1)
                    .arg(m(1, 0), 0, 'f', 2)
                    .arg(m(1, 1), 0, 'f', 2)
                    .arg(m(1, 2), 0, 'f', 1)
                    .arg(m(2, 0), 0, 'f', 1)
                    .arg(m(2, 1), 0, 'f', 1)
                    .arg(m(2, 2), 0, 'f', 1))
            .toStdString();
    }

    inline std::string getCenterPointDescription() const
    {
        // 使用 #8e44ad (紫色) 或 #e67e22 (橙色)
        // 同样建议设置最小宽度 (如 8) 以保证数值变动时 UI 不抖动
        return (QString("<code style='color:#8e44ad;'>(%1,</code>"
                        "<code style='color:#8e44ad;'>%2)</code>")
                    .arg(Units::internal_to_mm(centerPoint.x()), 8, 'f', 2)
                    .arg(Units::internal_to_mm(centerPoint.y())))
            .toStdString();
    }

    inline std::string getViewportDescription() const
    {
        const auto &b = viewPort;

        // 使用与矩阵相同的 code 样式
        // #2980b9 (蓝色) 用于 Min 点
        // #27ae60 (绿色) 用于 Max 点
        return (QString("<code style='color:#2980b9;'>[%1, %2]</code><br>"
                        "<code style='color:#27ae60;'>[%3, %4]</code>")
                    .arg(Units::internal_to_mm(b.min().x()), 8, 'f', 2) // 增加字段宽度 8，可以让正负号对齐更美观
                    .arg(Units::internal_to_mm(b.min().y()), 8, 'f', 2)
                    .arg(Units::internal_to_mm(b.max().x()), 8, 'f', 2)
                    .arg(Units::internal_to_mm(b.max().y())))
            .toStdString();
    }
};

#endif // VIEWPORT_STATE_DATA_H