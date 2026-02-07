/*
 * mainwindow.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of MainWindow class for SimpleEDA application,
 *              responsible for initializing the main user interface.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "mainwindow.h"
#include "SARibbonBar.h"
#include "SARibbonCategory.h"
#include "SARibbonPanel.h"
#include <QAction>
#include <QWidget>
#include <QDebug>

MainWindow::MainWindow(QWidget* parent)
    : SARibbonMainWindow(parent)
    , m_action_new(nullptr)
    , m_action_open(nullptr)
    , m_action_save(nullptr)
    , m_action_undo(nullptr)
    , m_action_redo(nullptr)
    , m_action_zoom_in(nullptr)
    , m_action_zoom_out(nullptr)
{
    init_ui();
}

MainWindow::~MainWindow()
{
}

void MainWindow::init_ui()
{
    setWindowTitle(tr("SimpleEDA"));
    create_ribbon_tabs();
    showMaximized();  // 最大化主窗口
}

void MainWindow::create_ribbon_tabs()
{
    SARibbonBar* ribbon = ribbonBar();
    if (!ribbon) {
        return;
    }

    // Create File tab
    SARibbonCategory* category_file = ribbon->addCategoryPage(tr("&File"));
    category_file->setObjectName("categoryFile");
    create_file_panel(category_file);

    // Create Edit tab
    SARibbonCategory* category_edit = ribbon->addCategoryPage(tr("&Edit"));
    category_edit->setObjectName("categoryEdit");
    create_edit_panel(category_edit);

    // Create View tab
    SARibbonCategory* category_view = ribbon->addCategoryPage(tr("&View"));
    category_view->setObjectName("categoryView");
    create_view_panel(category_view);
}

void MainWindow::create_file_panel(SARibbonCategory* category)
{
    SARibbonPanel* panel = category->addPanel(tr("File"));

    // New action with large icon
    m_action_new = create_action(tr("New"), ":/icon/new.svg");
    m_action_new->setObjectName("actionNew");
    connect(m_action_new, &QAction::triggered, this, &MainWindow::on_action_new_triggered);
    panel->addLargeAction(m_action_new);

    // Open action with large icon
    m_action_open = create_action(tr("Open"), ":/icon/open.svg");
    m_action_open->setObjectName("actionOpen");
    connect(m_action_open, &QAction::triggered, this, &MainWindow::on_action_open_triggered);
    panel->addLargeAction(m_action_open);

    // Save action with large icon
    m_action_save = create_action(tr("Save"), ":/icon/save.svg");
    m_action_save->setObjectName("actionSave");
    m_action_save->setShortcut(QKeySequence::Save);
    connect(m_action_save, &QAction::triggered, this, &MainWindow::on_action_save_triggered);
    panel->addLargeAction(m_action_save);
    addAction(m_action_save);  // Add to main window for global shortcut
}

void MainWindow::create_edit_panel(SARibbonCategory* category)
{
    SARibbonPanel* panel = category->addPanel(tr("Edit"));

    // Undo action
    m_action_undo = create_action(tr("Undo"), ":/icon/undo.svg");
    m_action_undo->setObjectName("actionUndo");
    m_action_undo->setShortcut(QKeySequence::Undo);
    panel->addLargeAction(m_action_undo);

    // Redo action
    m_action_redo = create_action(tr("Redo"), ":/icon/redo.svg");
    m_action_redo->setObjectName("actionRedo");
    m_action_redo->setShortcut(QKeySequence::Redo);
    panel->addLargeAction(m_action_redo);
}

void MainWindow::create_view_panel(SARibbonCategory* category)
{
    SARibbonPanel* panel = category->addPanel(tr("View"));

    // Zoom in action
    m_action_zoom_in = create_action(tr("Zoom In"), ":/icon/zoom_in.svg");
    m_action_zoom_in->setObjectName("actionZoomIn");
    m_action_zoom_in->setShortcut(QKeySequence::ZoomIn);
    panel->addLargeAction(m_action_zoom_in);

    // Zoom out action
    m_action_zoom_out = create_action(tr("Zoom Out"), ":/icon/zoom_out.svg");
    m_action_zoom_out->setObjectName("actionZoomOut");
    m_action_zoom_out->setShortcut(QKeySequence::ZoomOut);
    panel->addLargeAction(m_action_zoom_out);
}

QAction* MainWindow::create_action(const QString& text, const QString& icon_path)
{
    QAction* action = new QAction(this);
    action->setText(text);
    action->setIcon(QIcon(icon_path));
    return action;
}

// ========== File Panel Slots ==========

void MainWindow::on_action_new_triggered()
{
    qDebug() << "New file action triggered";
    // TODO: Implement new file functionality
}

void MainWindow::on_action_open_triggered()
{
    qDebug() << "Open file action triggered";
    // TODO: Implement open file functionality
}

void MainWindow::on_action_save_triggered()
{
    qDebug() << "Save file action triggered";
    // TODO: Implement save file functionality
}

// ========== Edit Panel Slots ==========

void MainWindow::on_action_undo_triggered()
{
    qDebug() << "Undo action triggered";
    // TODO: Implement undo functionality
}

void MainWindow::on_action_redo_triggered()
{
    qDebug() << "Redo action triggered";
    // TODO: Implement redo functionality
}

// ========== View Panel Slots ==========

void MainWindow::on_action_zoom_in_triggered()
{
    qDebug() << "Zoom in action triggered";
    // TODO: Implement zoom in functionality
}

void MainWindow::on_action_zoom_out_triggered()
{
    qDebug() << "Zoom out action triggered";
    // TODO: Implement zoom out functionality
}

