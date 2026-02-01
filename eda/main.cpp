#include "mainwindow.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QDebug>
#include "SARibbonBar.h"
#include "../common/common.h"
#include <QStandardPaths>
#include <QString>
#include <QDir>


int main(int argc, char *argv[])
{
    //初始化日志系统
    APP_PATH::setup_log();
    LOG_INFO("SimpleEDA Application Start");

    // 加载配置文件
    EDA_JSON_SETTINGS::load();
    LOG_INFO("Load configuration file complete");


    // 以下是针对高分屏的设置，有高分屏需求都需要按照下面进行设置
    SARibbonBar::initHighDpi();

    QApplication a(argc, argv);
    // qInstallMessageHandler(log_out_put);
#ifdef SA_RIBBON_BAR_NO_EXPORT
    Q_INIT_RESOURCE(SARibbonResource);  // 针对静态库的资源加载
#endif
    QFont f = a.font();
    f.setFamily(u8"微软雅黑");
    a.setFont(f);
    QElapsedTimer cost;

    cost.start();
    MainWindow w;
    qDebug() << "window build cost:" << cost.elapsed() << " ms";
    w.show();

    return (a.exec());
    
}