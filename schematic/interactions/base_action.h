#ifndef BASE_ACTION_H
#define BASE_ACTION_H

#include "core/object.h"
#include <Qt>
#include <QPoint>
#include <vector>

class QKeyEvent;
class ToolController;

struct PREVIEW_PRIMITIVE {
    eda::core::Entity data;
    eda::core::Style style;
};

class BASE_ACTION {
public:
    explicit BASE_ACTION(ToolController& owner) : m_owner(owner) {}
    virtual ~BASE_ACTION() = default;

    virtual void on_activate() {}
    virtual void on_deactivate() {}
    virtual void on_mouse_press(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                                Qt::KeyboardModifiers) = 0;
    virtual void on_mouse_move(const QPoint&, const eda::core::Point2&, Qt::KeyboardModifiers) = 0;
    virtual void on_mouse_release(const QPoint&, const eda::core::Point2&, Qt::MouseButton,
                                  Qt::KeyboardModifiers) = 0;
    virtual void on_key_press(QKeyEvent&) {}
    virtual std::vector<PREVIEW_PRIMITIVE> preview() const { return {}; }
    // 预览替代原对象期间需要隐藏的 ID（如拖动中的选中对象），避免重影。
    virtual std::vector<eda::core::ObjectId> hidden_ids() const { return {}; }
    // 当前是否允许引脚吸附高亮（仅真正会吸附到引脚的交互返回 true）。
    virtual bool pin_snap_highlight() const { return false; }

protected:
    ToolController& m_owner;
};

#endif
