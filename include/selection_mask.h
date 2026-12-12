#ifndef SELECTION_MASK_H
#define SELECTION_MASK_H

// 选择筛选：按实体类型限制可选中对象，默认全部允许。
struct SELECTION_MASK {
    bool line = true;
    bool rectangle = true;
    bool point = true;
    bool circle = true;
    bool arc = true;
    bool polyline = true;
    bool spline = true;
    bool component = true;
    bool pin = true;
    bool wire = true;
    bool junction = true;
    bool net_label = true;
    bool port = true;
    bool sheet_symbol = true;
    bool sheet_entry = true;
    bool bus = true;
    bool bus_entry = true;
    bool no_connect = true;
    bool text = true;
};

#endif
