#include "status_bar_manager.h"
#include <QLabel>
#include <QStatusBar>
#include "mainwindow.h"

STATUS_BAR_MANAGER::STATUS_BAR_MANAGER(QWidget *parent)
                                        : QObject(parent)
                                        , m_parent(parent)
{
    init();
}



void STATUS_BAR_MANAGER::init()
{
    // 1. 获取或创建状态栏
    if (m_parent) {
        MainWindow* ptr_win = static_cast<MainWindow*>(m_parent);
        m_statusBar = ptr_win->statusBar();
        if (!m_statusBar) {
            m_statusBar = new QStatusBar(ptr_win);
            ptr_win->setStatusBar(m_statusBar);
        }
    }

    if (!m_statusBar) {
        return; // 无状态栏则直接返回，避免空指针
    }

    // 2. 创建状态信息标签
    m_statusMessageLabel = new QLabel(QObject::tr("Ready"), m_statusBar);
    m_statusMessageLabel->setAlignment(Qt::AlignLeft);
    m_statusMessageLabel->setMinimumWidth(200);

    // 3. 创建坐标标签
    m_coordinatesLabel = new QLabel(QObject::tr("X: 0.00 mm, Y: 0.00 mm"), m_statusBar);
    m_coordinatesLabel->setAlignment(Qt::AlignRight);
    m_coordinatesLabel->setMinimumWidth(200);

    // 4. 创建吸附状态标签
    m_snapLabel = new QLabel(QObject::tr("吸附: 1.27 mm"), m_statusBar);
    m_snapLabel->setAlignment(Qt::AlignRight);
    m_snapLabel->setMinimumWidth(110);

    // 5. 添加标签到状态栏
    m_statusBar->addWidget(m_statusMessageLabel, 1);
    m_statusBar->addWidget(m_coordinatesLabel);
    m_statusBar->addPermanentWidget(m_snapLabel);
}

void STATUS_BAR_MANAGER::update_status_message(const QString& message)
{
    if (m_statusMessageLabel) {
        m_statusMessageLabel->setText(message);
    }
}

void STATUS_BAR_MANAGER::update_coordinates(const eda::core::Point2& pos)
{
    if (m_coordinatesLabel) {
        // 格式化坐标显示，保留2位小数
        QString coordinatesText = QObject::tr("X: %1 mm, Y: %2 mm")
                                     .arg(pos.x(), 0, 'f', 2)
                                     .arg(pos.y(), 0, 'f', 2);
        m_coordinatesLabel->setText(coordinatesText);
    }
}

void STATUS_BAR_MANAGER::update_snap_status(bool enabled, double grid_size_mm)
{
    if (m_snapLabel) {
        m_snapLabel->setText(enabled ? QObject::tr("吸附: %1 mm").arg(grid_size_mm, 0, 'f', 2)
                                     : QObject::tr("吸附: 关"));
    }
}