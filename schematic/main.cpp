/*
 * main.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Main entry point for SimpleEDA application, responsible for
 *              initializing the application, setting up logging, loading
 *              configuration, and creating the main window.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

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
    f.setFamily(u8"Microsoft YaHei");
    a.setFont(f);
    QElapsedTimer cost;

    cost.start();
    MainWindow w;
    // qDebug() << "window build cost:" << cost.elapsed() << " ms";
    LOG_DEBUG("window build cost: {} ms", cost.elapsed());
    w.show();

    return (a.exec());
    
}