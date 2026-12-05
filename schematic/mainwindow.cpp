#include "mainwindow.h"

#include "actions/actions_manager.h"
#include "dialogs/component_library_panel.h"
#include "dialogs/general_property_panel.h"
#include "dialogs/select_filter_panel.h"
#include "dialogs/viewport_property_panel.h"
#include "status_bar_manager.h"
#include "view/canvas.h"
#include "SARibbonApplicationButton.h"
#include "SARibbonBar.h"
#include "SARibbonCategory.h"
#include "SARibbonPanel.h"
#include <QCloseEvent>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMessageBox>
#include <QShortcut>
#include <QList>

MainWindow::MainWindow(QWidget* parent)
    : SARibbonMainWindow(parent)
    , m_tools(m_editor)
{
    init_ui();
}

void MainWindow::init_ui()
{
    update_window_title();
    m_status_bar = new STATUS_BAR_MANAGER(this);
    m_canvas = new CANVAS_SHOW(m_editor, m_tools, this);
    setCentralWidget(m_canvas);
    create_ribbon_tabs();
    create_dock_panels();

    // W 快捷键限定在画布上下文，避免在属性面板输入框内误触发。
    auto* wireShortcut = new QShortcut(QKeySequence(Qt::Key_W), m_canvas);
    wireShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(wireShortcut, &QShortcut::activated, this, [this] { m_tools.activate_wire(); });

    connect(&m_tools, &ToolController::status_message, m_status_bar,
            &STATUS_BAR_MANAGER::update_status_message);
    connect(m_canvas, &CANVAS_SHOW::coordinates_changed, this, [this](double x, double y) {
        m_status_bar->update_coordinates({x, y});
    });
    connect(m_canvas, &CANVAS_SHOW::view_changed, this, [this] {
        if (m_view_port_panel) {
            m_view_port_panel->setData(m_canvas->viewport_state());
        }
    });
    connect(&m_editor, &EditorController::file_changed, this, &MainWindow::update_window_title);
    connect(&m_editor, &EditorController::dirty_changed, this, &MainWindow::update_window_title);
    connect(&m_editor, &EditorController::history_changed, this, [this] {
        auto* actions = ACTIONS_MANAGER::instance();
        actions->get_action_undo()->setEnabled(m_editor.can_undo());
        actions->get_action_redo()->setEnabled(m_editor.can_redo());
    });
    ACTIONS_MANAGER::instance()->get_action_undo()->setEnabled(false);
    ACTIONS_MANAGER::instance()->get_action_redo()->setEnabled(false);
    showMaximized();
}

void MainWindow::create_ribbon_tabs()
{
    auto* ribbon = ribbonBar();
    if (!ribbon) {
        return;
    }
    setRibbonTheme(SARibbonTheme::RibbonThemeOffice2016Blue);
    create_ribbon_application_button();

    auto* file = ribbon->addCategoryPage(tr("&File"));
    file->setObjectName("categoryFile");
    create_file_panel(file);
    auto* edit = ribbon->addCategoryPage(tr("&Edit"));
    edit->setObjectName("categoryEdit");
    create_edit_panel(edit);
    auto* view = ribbon->addCategoryPage(tr("&View"));
    view->setObjectName("categoryView");
    create_view_panel(view);
    auto* draw = ribbon->addCategoryPage(tr("&Draw"));
    draw->setObjectName("categoryDraw");
    create_draw_panel(draw);
    auto* place = ribbon->addCategoryPage(tr("&Place"));
    place->setObjectName("categoryPlace");
    create_place_panel(place);
}

void MainWindow::create_ribbon_application_button()
{
    if (auto* button = ribbonBar()->applicationButton()) {
        button->setText(tr("&Home"));
    }
}

void MainWindow::create_file_panel(SARibbonCategory* category)
{
    auto* panel = category->addPanel(tr("File"));
    auto* actions = ACTIONS_MANAGER::instance();
    const QList<QAction*> fileActions = {actions->get_action_new(), actions->get_action_open(),
                                         actions->get_action_save(), actions->get_action_save_as()};
    fileActions[0]->setIcon(QIcon(":/icon/new.svg"));
    fileActions[1]->setIcon(QIcon(":/icon/open.svg"));
    fileActions[2]->setIcon(QIcon(":/icon/save.svg"));
    fileActions[3]->setIcon(QIcon(":/icon/save.svg"));
    for (auto* action : fileActions) {
        panel->addLargeAction(action);
        addAction(action);
    }
    connect(fileActions[0], &QAction::triggered, this, &MainWindow::on_action_new_triggered);
    connect(fileActions[1], &QAction::triggered, this, &MainWindow::on_action_open_triggered);
    connect(fileActions[2], &QAction::triggered, this, &MainWindow::on_action_save_triggered);
    connect(fileActions[3], &QAction::triggered, this, &MainWindow::on_action_save_as_triggered);
}

void MainWindow::create_edit_panel(SARibbonCategory* category)
{
    auto* panel = category->addPanel(tr("Edit"));
    auto* actions = ACTIONS_MANAGER::instance();
    auto* undo = actions->get_action_undo();
    auto* redo = actions->get_action_redo();
    undo->setIcon(QIcon(":/icon/undo.svg"));
    redo->setIcon(QIcon(":/icon/redo.svg"));
    panel->addLargeAction(undo);
    panel->addLargeAction(redo);
    addAction(undo);
    addAction(redo);
    connect(undo, &QAction::triggered, this, &MainWindow::on_action_undo_triggered);
    connect(redo, &QAction::triggered, this, &MainWindow::on_action_redo_triggered);
}

void MainWindow::create_view_panel(SARibbonCategory* category)
{
    auto* panel = category->addPanel(tr("View"));
    auto* actions = ACTIONS_MANAGER::instance();
    auto* zoomIn = actions->get_action_zoom_in();
    auto* zoomOut = actions->get_action_zoom_out();
    auto* center = actions->get_action_center_view();
    zoomIn->setIcon(QIcon(":/icon/zoom_in.svg"));
    zoomOut->setIcon(QIcon(":/icon/zoom_out.svg"));
    center->setIcon(QIcon(":/icon/center_view.svg"));
    panel->addLargeAction(zoomIn);
    panel->addLargeAction(zoomOut);
    panel->addLargeAction(center);
    addAction(zoomIn);
    addAction(zoomOut);
    connect(zoomIn, &QAction::triggered, this, &MainWindow::on_action_zoom_in_triggered);
    connect(zoomOut, &QAction::triggered, this, &MainWindow::on_action_zoom_out_triggered);
    connect(center, &QAction::triggered, this, &MainWindow::on_action_center_view_triggered);
}

void MainWindow::create_draw_panel(SARibbonCategory* category)
{
    auto* panel = category->addPanel(tr("Draw"));
    panel->addLargeAction(m_tools.select_action());
    panel->addLargeAction(m_tools.wire_action());
    panel->addLargeAction(m_tools.line_action());
    panel->addLargeAction(m_tools.circle_action());
    panel->addLargeAction(m_tools.arc_action());
    panel->addLargeAction(m_tools.polyline_action());
    panel->addLargeAction(m_tools.spline_action());
    panel->addLargeAction(m_tools.point_action());
    panel->addLargeAction(m_tools.rectangle_action());
}

void MainWindow::create_place_panel(SARibbonCategory* category)
{
    auto* panel = category->addPanel(tr("元器件"));
    for (auto* action : m_tools.place_actions()) {
        panel->addLargeAction(action);
    }
}

void MainWindow::create_dock_panels()
{
    auto* propertyDock = new QDockWidget(tr("常规属性"), this);
    propertyDock->setObjectName("GeneralPropertyDock");
    m_general_property_panel = new GENERAL_PROPERTY_PANEL(m_editor, propertyDock);
    propertyDock->setWidget(m_general_property_panel);
    addDockWidget(Qt::RightDockWidgetArea, propertyDock);

    auto* filterDock = new QDockWidget(tr("选择筛选器"), this);
    filterDock->setObjectName("SelectionFilterDock");
    m_selection_filter_panel = new SELECTION_FILTER_PANEL(filterDock);
    filterDock->setWidget(m_selection_filter_panel);
    addDockWidget(Qt::RightDockWidgetArea, filterDock);

    auto* viewportDock = new QDockWidget(tr("视图属性"), this);
    viewportDock->setObjectName("ViewPortPanel");
    m_view_port_panel = new VIEWPORT_PROPERTY_PANEL(viewportDock);
    viewportDock->setWidget(m_view_port_panel);
    addDockWidget(Qt::LeftDockWidgetArea, viewportDock);

    auto* libraryDock = new QDockWidget(tr("元器件库"), this);
    libraryDock->setObjectName("ComponentLibraryDock");
    libraryDock->setMinimumWidth(220);
    m_component_library_panel = new COMPONENT_LIBRARY_PANEL(m_tools, libraryDock);
    libraryDock->setWidget(m_component_library_panel);
    addDockWidget(Qt::LeftDockWidgetArea, libraryDock);
    splitDockWidget(libraryDock, viewportDock, Qt::Vertical);

    connect(&m_editor, &EditorController::document_changed, m_general_property_panel,
            &GENERAL_PROPERTY_PANEL::refresh, Qt::QueuedConnection);
    connect(&m_editor, &EditorController::selection_changed, m_general_property_panel,
            &GENERAL_PROPERTY_PANEL::refresh, Qt::QueuedConnection);
    connect(m_selection_filter_panel, &SELECTION_FILTER_PANEL::filter_changed,
            &m_editor, &EditorController::set_filter);
}

void MainWindow::on_action_new_triggered()
{
    if (!confirm_discard_changes()) {
        return;
    }
    m_editor.new_file();
    m_tools.activate_select();
    m_canvas->reset_view();
}

void MainWindow::on_action_open_triggered()
{
    if (!confirm_discard_changes()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this, tr("Open Schematic"), QString(),
                                                      tr("SimpleEDA (*.json);;All Files (*)"));
    if (path.isEmpty()) {
        return;
    }
    QString error;
    if (!m_editor.open_file(path, &error)) {
        QMessageBox::critical(this, tr("Open Failed"), error);
        return;
    }
    m_tools.activate_select();
    m_canvas->reset_view();
}

void MainWindow::on_action_save_triggered()
{
    if (m_editor.file_path().isEmpty()) {
        save_as();
        return;
    }
    QString error;
    if (!m_editor.save_file(&error)) {
        QMessageBox::critical(this, tr("Save Failed"), error);
    }
}

void MainWindow::on_action_save_as_triggered()
{
    save_as();
}

bool MainWindow::save_as()
{
    QString path = QFileDialog::getSaveFileName(this, tr("Save Schematic"), m_editor.file_path(),
                                                tr("SimpleEDA (*.json);;All Files (*)"));
    if (path.isEmpty()) {
        return false;
    }
    if (QFileInfo(path).suffix().isEmpty()) {
        path += ".json";
    }
    QString error;
    if (!m_editor.save_file_as(path, &error)) {
        QMessageBox::critical(this, tr("Save Failed"), error);
        return false;
    }
    return true;
}

void MainWindow::on_action_undo_triggered()
{
    m_editor.undo();
}

void MainWindow::on_action_redo_triggered()
{
    m_editor.redo();
}

void MainWindow::on_action_zoom_in_triggered()
{
    m_canvas->zoom_in();
}

void MainWindow::on_action_zoom_out_triggered()
{
    m_canvas->zoom_out();
}

void MainWindow::on_action_center_view_triggered()
{
    m_canvas->reset_view();
}

bool MainWindow::confirm_discard_changes()
{
    if (!m_editor.is_dirty()) {
        return true;
    }
    const auto choice = QMessageBox::warning(
        this, tr("Unsaved Changes"), tr("Save changes to the current schematic?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (choice == QMessageBox::Cancel) {
        return false;
    }
    if (choice == QMessageBox::Discard) {
        return true;
    }
    if (m_editor.file_path().isEmpty()) {
        return save_as();
    }
    QString error;
    if (!m_editor.save_file(&error)) {
        QMessageBox::critical(this, tr("Save Failed"), error);
        return false;
    }
    return true;
}

void MainWindow::update_window_title()
{
    const QString name = m_editor.file_path().isEmpty()
                             ? tr("Untitled")
                             : QFileInfo(m_editor.file_path()).fileName();
    setWindowTitle(name + "[*] - SimpleEDA");
    setWindowModified(m_editor.is_dirty());
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (confirm_discard_changes()) {
        event->accept();
    } else {
        event->ignore();
    }
}
