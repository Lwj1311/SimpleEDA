/*
 * mainwindow.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-01
 * Email: lweijian210@gmail.com
 *
 * Description: Main window class for SimpleEDA application, providing
 *              the main user interface with ribbon bar functionality.
 *
 * Last Modified: 2026-02-01
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "SARibbonBar.h"
#include "SARibbonMainWindow.h"

class MainWindow : public SARibbonMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    void init_ui();
};


#endif