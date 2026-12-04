/*
 * actions_manager.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Global QAction management class for SimpleEDA application.
 *              Centralizes all ribbon toolbar actions for easy access and management.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef ACTIONS_MANAGER_H
#define ACTIONS_MANAGER_H

#include <QObject>
// #include <memory>
#include "../config/common_export.h"

class QAction;

/**
 * @brief ACTIONS_MANAGER class
 * 
 * Manages all QAction objects used in the application UI.
 * Provides centralized access to file, edit, and view actions.
 */
class COMMON_EXPORT ACTIONS_MANAGER : public QObject
{
    Q_OBJECT

public:
    explicit ACTIONS_MANAGER(QObject* parent = nullptr);
    ~ACTIONS_MANAGER();

    // Singleton instance access
    static ACTIONS_MANAGER* instance();

    // File panel actions
    QAction* get_action_new() const;
    QAction* get_action_open() const;
    QAction* get_action_save() const;
    QAction* get_action_save_as() const;

    // Edit panel actions
    QAction* get_action_undo() const;
    QAction* get_action_redo() const;

    // View panel actions
    QAction* get_action_zoom_in() const;
    QAction* get_action_zoom_out() const;
    QAction* get_action_center_view() const;

private:
    // File panel actions
    QAction* m_action_new;
    QAction* m_action_open;
    QAction* m_action_save;
    QAction* m_action_save_as;

    // Edit panel actions
    QAction* m_action_undo;
    QAction* m_action_redo;

    // View panel actions
    QAction* m_action_zoom_in;
    QAction* m_action_zoom_out;
    QAction* m_action_center_view;

    // Singleton instance
    static ACTIONS_MANAGER* s_instance;
};

#endif  // ACTIONS_MANAGER_H
