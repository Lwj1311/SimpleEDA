/*
 * actions_manager.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of ACTIONS_MANAGER class for managing QAction objects.
 *              Provides singleton access to all UI actions.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "actions/actions_manager.h"
#include <QAction>

// Initialize the static singleton instance
ACTIONS_MANAGER* ACTIONS_MANAGER::s_instance = nullptr;

ACTIONS_MANAGER::ACTIONS_MANAGER(QObject* parent)
    : QObject(parent)
    , m_action_new(nullptr)
    , m_action_open(nullptr)
    , m_action_save(nullptr)
    , m_action_save_as(nullptr)
    , m_action_undo(nullptr)
    , m_action_redo(nullptr)
    , m_action_zoom_in(nullptr)
    , m_action_zoom_out(nullptr)
    , m_action_center_view(nullptr)
{
    // Create all actions
    m_action_new = new QAction(this);
    m_action_new->setText(tr("New"));
    m_action_new->setObjectName("actionNew");
    m_action_new->setShortcut(QKeySequence::New);

    m_action_open = new QAction(this);
    m_action_open->setText(tr("Open"));
    m_action_open->setObjectName("actionOpen");
    m_action_open->setShortcut(QKeySequence::Open);

    m_action_save = new QAction(this);
    m_action_save->setText(tr("Save"));
    m_action_save->setObjectName("actionSave");
    m_action_save->setShortcut(QKeySequence::Save);

    m_action_save_as = new QAction(this);
    m_action_save_as->setText(tr("Save As"));
    m_action_save_as->setObjectName("actionSaveAs");
    m_action_save_as->setShortcut(QKeySequence::SaveAs);

    m_action_undo = new QAction(this);
    m_action_undo->setText(tr("Undo"));
    m_action_undo->setObjectName("actionUndo");
    m_action_undo->setShortcut(QKeySequence::Undo);

    m_action_redo = new QAction(this);
    m_action_redo->setText(tr("Redo"));
    m_action_redo->setObjectName("actionRedo");
    m_action_redo->setShortcut(QKeySequence::Redo);

    m_action_zoom_in = new QAction(this);
    m_action_zoom_in->setText(tr("Zoom In"));
    m_action_zoom_in->setObjectName("actionZoomIn");
    m_action_zoom_in->setShortcut(QKeySequence::ZoomIn);

    m_action_zoom_out = new QAction(this);
    m_action_zoom_out->setText(tr("Zoom Out"));
    m_action_zoom_out->setObjectName("actionZoomOut");
    m_action_zoom_out->setShortcut(QKeySequence::ZoomOut);

    m_action_center_view = new QAction(this);
    m_action_center_view->setText(tr("Center View"));
    m_action_center_view->setObjectName("actionCenterView");
}

ACTIONS_MANAGER::~ACTIONS_MANAGER()
{
}

ACTIONS_MANAGER* ACTIONS_MANAGER::instance()
{
    if (s_instance == nullptr) {
        s_instance = new ACTIONS_MANAGER();
    }
    return s_instance;
}

QAction* ACTIONS_MANAGER::get_action_new() const
{
    return m_action_new;
}

QAction* ACTIONS_MANAGER::get_action_open() const
{
    return m_action_open;
}

QAction* ACTIONS_MANAGER::get_action_save() const
{
    return m_action_save;
}

QAction* ACTIONS_MANAGER::get_action_save_as() const
{
    return m_action_save_as;
}

QAction* ACTIONS_MANAGER::get_action_undo() const
{
    return m_action_undo;
}

QAction* ACTIONS_MANAGER::get_action_redo() const
{
    return m_action_redo;
}

QAction* ACTIONS_MANAGER::get_action_zoom_in() const
{
    return m_action_zoom_in;
}

QAction* ACTIONS_MANAGER::get_action_zoom_out() const
{
    return m_action_zoom_out;
}

QAction* ACTIONS_MANAGER::get_action_center_view() const
{
    return m_action_center_view;
}
