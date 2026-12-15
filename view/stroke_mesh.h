#ifndef STROKE_MESH_H
#define STROKE_MESH_H

#include "core/geometry.h"
#include <vector>

namespace eda::view {

// 把折线展开成三角网格（世界坐标），每 3 个顶点构成一个三角形。
//
// 背景：OpenGL 的 GL_LINES / GL_LINE_STRIP / GL_LINE_LOOP 只是把每一段单独光栅化，
// 段与段之间不会生成斜接（miter），配合 GL_LINE_SMOOTH 的抗锯齿边缘，折线拐点处
// 会出现可见缺口（典型表现是线宽的一半）。这里改用几何描边：
//   - 每段生成一个矩形条（两个三角形）；
//   - 每个拐点在外侧生成斜接四边形，角度过尖（超过 miter_limit）时退化为斜切（bevel）；
//   - 折返 180° 的退化拐点退化为圆头，保证任何角度都不留缝；
//   - 开口折线两端补圆头端帽：导线是独立对象，端点相接时方头端帽同样会露缝。
// 宽度以世界单位给出（mm），与缩放无关，因此不再依赖 glLineWidth 的实现差异。
//
// points：折线顶点；closed：是否闭合成环；half_width：半线宽（世界单位）；
// miter_limit：斜接长度上限相对半线宽的倍数，常用 4.0；
// round_segments：圆头端帽/圆头拐点的分段数，0 表示不加端帽（细线时省掉开销）。
// out：输出缓冲，函数内部会先清空，复用以避免每帧为每条线分配内存。
void build_stroke_mesh(const std::vector<eda::core::Point2>& points, bool closed,
                       double half_width, double miter_limit, int round_segments,
                       std::vector<eda::core::Point2>& out);

// 便捷重载：返回新网格，供测试与一次性绘制使用。
std::vector<eda::core::Point2> build_stroke_mesh(const std::vector<eda::core::Point2>& points,
                                                 bool closed, double half_width,
                                                 double miter_limit = 4.0,
                                                 int round_segments = 12);

} // namespace eda::view

#endif