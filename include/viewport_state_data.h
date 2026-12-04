#ifndef VIEWPORT_STATE_DATA_H
#define VIEWPORT_STATE_DATA_H

#include "core/geometry.h"
#include <QString>

struct VIEWPORT_STATE_DATA {
    eda::core::Point2 canvasSize = eda::core::Point2::Zero();
    double scaleFactor = 1.0;
    eda::core::Point2 translateVec = eda::core::Point2::Zero();
    eda::core::Point2 centerPoint = eda::core::Point2::Zero();
    Eigen::Matrix3d viewMatrix = Eigen::Matrix3d::Identity();
    eda::core::Rect2 viewPort;

    std::string getZoomString() const
    {
        return std::to_string(static_cast<int>(scaleFactor * 100)) + "%";
    }

    std::string getMatrixDescription() const
    {
        const auto& m = viewMatrix;
        return QString("[%1, %2, %3]\n[%4, %5, %6]\n[%7, %8, %9]")
            .arg(m(0, 0)).arg(m(0, 1)).arg(m(0, 2))
            .arg(m(1, 0)).arg(m(1, 1)).arg(m(1, 2))
            .arg(m(2, 0)).arg(m(2, 1)).arg(m(2, 2)).toStdString();
    }

    std::string getCenterPointDescription() const
    {
        return QString("(%1, %2) mm").arg(centerPoint.x(), 0, 'f', 2)
            .arg(centerPoint.y(), 0, 'f', 2).toStdString();
    }

    std::string getViewportDescription() const
    {
        return QString("(%1, %2) - (%3, %4) mm")
            .arg(viewPort.min().x(), 0, 'f', 2).arg(viewPort.min().y(), 0, 'f', 2)
            .arg(viewPort.max().x(), 0, 'f', 2).arg(viewPort.max().y(), 0, 'f', 2)
            .toStdString();
    }
};

#endif
