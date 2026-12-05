#ifndef SNAP_SETTINGS_H
#define SNAP_SETTINGS_H

// 网格与吸附的全局设置；P0 由 ToolController 持有，后续由 UI 修改并持久化。
struct SNAP_SETTINGS {
    double grid_size_mm = 1.27;   // 50 mil
    bool grid_visible = true;
    bool snap_enabled = true;
    bool snap_to_pins = true;
    bool snap_to_anchors = true;    // 吸附到已有对象的端点/角点/圆心等锚点
    double pin_radius_ratio = 0.6;  // 引脚吸附半径 = ratio × grid_size_mm
};

#endif // SNAP_SETTINGS_H
