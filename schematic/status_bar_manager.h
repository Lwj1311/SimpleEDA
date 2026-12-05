#ifndef STATUS_BAR_MANAGER_H
#define STATUS_BAR_MANAGER_H

#include <QObject>
#include <QString>
#include "core/geometry.h"

class QWidget;
class QLabel;
class QStatusBar;

class STATUS_BAR_MANAGER : public QObject
{
    Q_OBJECT
public:
    // 构造函数：关联到主窗口的状态栏
    explicit STATUS_BAR_MANAGER(QWidget *parent = nullptr);
    ~STATUS_BAR_MANAGER() override = default;

    // 初始化状态栏控件
    void init();

    // 更新状态提示信息
    void update_status_message(const QString& message);

    // 更新坐标显示
    void update_coordinates(const eda::core::Point2& pos);

    // 更新吸附状态显示（开关与网格间距）
    void update_snap_status(bool enabled, double grid_size_mm);

private:
    // 私有成员：状态栏和标签控件
    QStatusBar* m_statusBar = nullptr;
    QLabel* m_statusMessageLabel = nullptr;
    QLabel* m_coordinatesLabel = nullptr;
    QLabel* m_snapLabel = nullptr;

    // 父窗口指针（用于获取/创建状态栏）
    QWidget* m_parent = nullptr;
};




#endif