#ifndef SELECTION_MASK_H
#define SELECTION_MASK_H


/**
 * @brief SELECTION_MASK 结构体
 * 补全了图片中显示的所有过滤项
 */
struct SELECTION_MASK {
    // 基础状态
    bool all         = true;  // 所有项目
    
    // 具体过滤项
    bool symbol      = true;  // 符号
    bool pin         = true;  // 引脚
    bool wire        = true;  // 连线
    bool label       = true;  // 标签
    bool graphic     = true;  // 图形
    bool image       = true;  // 图片
    bool text        = true;  // 文本
    bool other_items = true;  // 其他项目

    // 辅助函数：将状态转换为位掩码（用于高性能查询）
    uint32_t to_bitmask() const {
        uint32_t mask = 0;
        if (symbol)      mask |= (1 << 0);
        if (pin)         mask |= (1 << 1);
        if (wire)        mask |= (1 << 2);
        if (label)       mask |= (1 << 3);
        if (graphic)     mask |= (1 << 4);
        if (image)       mask |= (1 << 5);
        if (text)        mask |= (1 << 6);
        if (other_items) mask |= (1 << 7);
        return mask;
    }
};


#endif