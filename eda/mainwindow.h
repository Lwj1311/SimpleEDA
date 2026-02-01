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