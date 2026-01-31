#ifndef GEOMETRY_H
#define GEOMETRY_H

// Your geometry-related code goes here

#include <Eigen/Dense>
#include <Eigen/Core>
#include <cmath>

namespace EdaGeom {
using GEOMPOINT2D = Eigen::Vector2d;
using GEOMVECTOR2D = Eigen::Vector2d;
const double PI = std::acos(-1.0);

struct GEOMLINE2D {
    GEOMPOINT2D p1;
    GEOMPOINT2D p2;

    double length() const {
        return (p2 - p1).norm();
    }
};

struct GEOMRECT2D {
    GEOMPOINT2D     origin;
    int             width;
    int             height;

    double area() const {
        return width * height;
    }
};

struct GEOMCIRCLE2D {
    GEOMPOINT2D center;
    double radius;

    double area() const {
        return PI * radius * radius;
    }
};

struct GEOMARC {
    GEOMPOINT2D center;
    double radius;
    double startAngle; // 弧度
    double spanAngle;  // 跨度弧度
};

struct GEOMPLOY2D {
    std::vector<GEOMPOINT2D> points;
    bool isClosed = true;
};

struct GEOMSPLINE2D {
    std::vector<GEOMPOINT2D> controlPoints;
    int degree = 3; // 阶数
};

} // namespace EdaGeom

#endif // GEOMETRY_H