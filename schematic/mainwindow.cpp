#include "mainwindow.h"

#include "actions/actions_manager.h"
#include "../common/config/general_property.h"
#include "../common/settings/eda_json_settings.h"
#include "dialogs/component_library_panel.h"
#include "dialogs/netlist_panel.h"
#include "dialogs/general_property_panel.h"
#include "dialogs/select_filter_panel.h"
#include "dialogs/viewport_property_panel.h"
#include "status_bar_manager.h"
#include "view/canvas.h"
#include "AutoHideDockContainer.h"
#include "DockAreaWidget.h"
#include "DockManager.h"
#include "DockWidget.h"
#include <QAction>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QShortcut>
#include <QSignalBlocker>
#include <QToolBar>
#include <algorithm>
#include <array>
#include <cmath>
#include <QList>

namespace {

// Auto-Hide 侧栏面板展开时的默认宽度（仅初始值，用户仍可拖动边缘调整）。
constexpr int kAutoHidePanelWidth = 320;
constexpr int kAutoHideLibraryWidth = 340;

// 网格预设（mm）：工具栏下拉与配置校验共用。
constexpr std::array<double, 4> kGridPresets{0.635, 1.27, 2.54, 5.08};

bool is_grid_preset(double value)
{
    return std::any_of(kGridPresets.begin(), kGridPresets.end(),
                       [value](double preset) { return std::abs(preset - value) < 1e-9; });
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , m_tools(m_editor)
{
    init_ui();
}

void MainWindow::init_ui()
{
    // 恢复持久化的网格/吸附设置；旧配置中的非预设网格回退到 1.27mm。
    if (const EDA_CONFIG* config = EDA_JSON_SETTINGS::get_eda_config()) {
        SNAP_SETTINGS settings = m_tools.snap_settings();
        settings.grid_visible = config->render.grid_visible;
        settings.snap_enabled = config->render.grid_snap;
        const double grid = config->render.grid_size_default;
        settings.grid_size_mm = is_grid_preset(grid) ? grid : 1.27;
        m_tools.set_snap_settings(settings);
    }

    update_window_title();
    m_status_bar = new STATUS_BAR_MANAGER(this);
    m_canvas = new CANVAS_SHOW(m_editor, m_tools, this);
    create_dock_panels();
    create_menus();
    create_tool_bars();

    // 网格/吸附设置变化时同步状态栏与工具栏控件，并写回配置文件。
    connect(&m_tools, &ToolController::snap_settings_changed, this, [this] {
        const SNAP_SETTINGS& settings = m_tools.snap_settings();
        m_status_bar->update_snap_status(settings.snap_enabled, settings.grid_size_mm);
        if (EDA_CONFIG* config = EDA_JSON_SETTINGS::get_eda_config()) {
            config->render.grid_visible = settings.grid_visible;
            config->render.grid_snap = settings.snap_enabled;
            config->render.grid_size_default = settings.grid_size_mm;
            EDA_JSON_SETTINGS::save();
        }
        if (m_grid_size_combo) {
            const QSignalBlocker comboBlocker(m_grid_size_combo);
            const int index = m_grid_size_combo->findData(settings.grid_size_mm);
            if (index >= 0) {
                m_grid_size_combo->setCurrentIndex(index);
            }
        }
        if (m_grid_visible_check) {
            const QSignalBlocker visibleBlocker(m_grid_visible_check);
            m_grid_visible_check->setChecked(settings.grid_visible);
        }
        if (m_snap_enabled_check) {
            const QSignalBlocker snapBlocker(m_snap_enabled_check);
            m_snap_enabled_check->setChecked(settings.snap_enabled);
        }
    });
    m_status_bar->update_snap_status(m_tools.snap_settings().snap_enabled,
                                     m_tools.snap_settings().grid_size_mm);

    // W 快捷键限定在画布上下文，避免在属性面板输入框内误触发。
    auto* wireShortcut = new QShortcut(QKeySequence(Qt::Key_W), m_canvas);
    wireShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(wireShortcut, &QShortcut::activated, this, [this] { m_tools.activate_wire(); });

    // 旋转 / 镜像快捷键同样限定在画布上下文。
    const auto add_canvas_shortcut = [this](Qt::Key key, auto handler) {
        auto* shortcut = new QShortcut(QKeySequence(key), m_canvas);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, handler);
    };
    add_canvas_shortcut(Qt::Key_Q, [this] { m_editor.rotate_selected_component(1); });
    add_canvas_shortcut(Qt::Key_E, [this] { m_editor.rotate_selected_component(-1); });
    add_canvas_shortcut(Qt::Key_H, [this] { m_editor.mirror_selected_component(true); });
    add_canvas_shortcut(Qt::Key_V, [this] { m_editor.mirror_selected_component(false); });
    add_canvas_shortcut(Qt::Key_O, [this] {
        auto* action = m_tools.orthogonal_action();
        action->setChecked(!action->isChecked());
    });

    // 剪贴板快捷键限定画布上下文，避免抢占属性面板输入框的文本复制/粘贴。
    const auto add_canvas_sequence = [this](const QKeySequence& sequence, auto handler) {
        auto* shortcut = new QShortcut(sequence, m_canvas);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, handler);
    };
    add_canvas_sequence(QKeySequence::Copy, [this] { m_editor.copy_selection(); });
    add_canvas_sequence(QKeySequence::Cut, [this] { m_editor.cut_selection(); });
    add_canvas_sequence(QKeySequence::Paste, [this] { m_editor.paste_clipboard(); });
    add_canvas_sequence(QKeySequence(QStringLiteral("Ctrl+D")),
                        [this] { m_editor.duplicate_selection(); });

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

void MainWindow::create_dock_panels()
{
    // 高亮当前获得焦点的停靠面板，接近现代 IDE 的视觉反馈。
    ads::CDockManager::setConfigFlag(ads::CDockManager::FocusHighlighting, true);
    // 启用 Auto-Hide 侧栏标签：左右面板默认折叠为边缘标签，点击标签展开/收起，
    // 点击面板外部自动收起（DefaultAutoHideConfig 已含 AutoHideCloseOnOutsideMouseClick）。
    ads::CDockManager::setAutoHideConfigFlags(ads::CDockManager::DefaultAutoHideConfig);
    m_dock_manager = new ads::CDockManager(this);
    m_dock_manager->setObjectName(QStringLiteral("DockManager"));
    setCentralWidget(m_dock_manager);

    // 画布固定在中央停靠区：QOpenGLWidget 浮动/重建会导致渲染上下文丢失。
    // 关键：setWidget 默认会把内容包进 QScrollArea，QOpenGLWidget 嵌在其 viewport 内
    // 会破坏 FBO 到屏幕的合成（表现为黑屏）；ForceNoScrollArea 使其直接作为 dock 内容。
    m_canvas_dock = new ads::CDockWidget(m_dock_manager, tr("画布"));
    m_canvas_dock->setObjectName(QStringLiteral("CanvasDock"));
    m_canvas_dock->setWidget(m_canvas, ads::CDockWidget::ForceNoScrollArea);
    m_dock_manager->setCentralWidget(m_canvas_dock);

    // 右侧：常规属性 / 选择筛选器 / 网表 均作为右侧 Auto-Hide 侧栏标签，
    // 默认折叠为边缘标签，点击标签展开面板。
    m_property_dock = new ads::CDockWidget(m_dock_manager, tr("常规属性"));
    m_property_dock->setObjectName(QStringLiteral("GeneralPropertyDock"));
    m_general_property_panel = new GENERAL_PROPERTY_PANEL(m_editor, m_property_dock);
    m_property_dock->setWidget(m_general_property_panel);
    m_dock_manager->addAutoHideDockWidget(ads::SideBarRight, m_property_dock)
        ->setSize(kAutoHidePanelWidth);

    m_filter_dock = new ads::CDockWidget(tr("选择筛选器"), m_dock_manager);
    m_filter_dock->setObjectName(QStringLiteral("SelectionFilterDock"));
    m_selection_filter_panel = new SELECTION_FILTER_PANEL(m_filter_dock);
    m_filter_dock->setWidget(m_selection_filter_panel);
    m_dock_manager->addAutoHideDockWidget(ads::SideBarRight, m_filter_dock)
        ->setSize(kAutoHidePanelWidth);

    m_netlist_dock = new ads::CDockWidget(tr("网表"), m_dock_manager);
    m_netlist_dock->setObjectName(QStringLiteral("NetlistDock"));
    m_netlist_panel = new NETLIST_PANEL(m_editor, m_netlist_dock);
    m_netlist_dock->setWidget(m_netlist_panel);
    connect(m_netlist_panel, &NETLIST_PANEL::objects_activated, this,
            &MainWindow::activate_objects);
    m_dock_manager->addAutoHideDockWidget(ads::SideBarRight, m_netlist_dock)
        ->setSize(kAutoHidePanelWidth);

    m_netlist_action = new QAction(QIcon(":/icon/netlist.svg"), tr("网表"), this);
    m_netlist_action->setCheckable(true);
    m_netlist_action->setToolTip(tr("显示/隐藏网表（实时推导）"));
    connect(m_netlist_action, &QAction::toggled, m_netlist_dock, &ads::CDockWidget::toggleView);
    connect(m_netlist_dock, &ads::CDockWidget::viewToggled, this, [this](bool visible) {
        const QSignalBlocker blocker(m_netlist_action);
        m_netlist_action->setChecked(visible);
    });

    // 左侧：元器件库 / 视图属性 均作为左侧 Auto-Hide 侧栏标签，默认折叠。
    m_library_dock = new ads::CDockWidget(tr("元器件库"), m_dock_manager);
    m_library_dock->setObjectName(QStringLiteral("ComponentLibraryDock"));
    m_library_dock->setMinimumWidth(220);
    m_component_library_panel = new COMPONENT_LIBRARY_PANEL(m_tools, m_library_dock);
    m_library_dock->setWidget(m_component_library_panel);
    m_dock_manager->addAutoHideDockWidget(ads::SideBarLeft, m_library_dock)
        ->setSize(kAutoHideLibraryWidth);

    m_viewport_dock = new ads::CDockWidget(tr("视图属性"), m_dock_manager);
    m_viewport_dock->setObjectName(QStringLiteral("ViewPortPanel"));
    m_view_port_panel = new VIEWPORT_PROPERTY_PANEL(m_viewport_dock);
    m_viewport_dock->setWidget(m_view_port_panel);
    m_dock_manager->addAutoHideDockWidget(ads::SideBarLeft, m_viewport_dock)
        ->setSize(kAutoHidePanelWidth);

    connect(&m_editor, &EditorController::document_changed, m_general_property_panel,
            &GENERAL_PROPERTY_PANEL::refresh, Qt::QueuedConnection);
    connect(&m_editor, &EditorController::selection_changed, m_general_property_panel,
            &GENERAL_PROPERTY_PANEL::refresh, Qt::QueuedConnection);
    connect(m_selection_filter_panel, &SELECTION_FILTER_PANEL::filter_changed,
            &m_editor, &EditorController::set_filter);
}

void MainWindow::create_menus()
{
    auto* actions = ACTIONS_MANAGER::instance();

    auto* fileMenu = menuBar()->addMenu(tr("&File"));
    auto* newAction = actions->get_action_new();
    auto* openAction = actions->get_action_open();
    auto* saveAction = actions->get_action_save();
    auto* saveAsAction = actions->get_action_save_as();
    newAction->setIcon(QIcon(":/icon/new.svg"));
    openAction->setIcon(QIcon(":/icon/open.svg"));
    saveAction->setIcon(QIcon(":/icon/save.svg"));
    saveAsAction->setIcon(QIcon(":/icon/save.svg"));
    fileMenu->addAction(newAction);
    fileMenu->addAction(openAction);
    fileMenu->addAction(saveAction);
    fileMenu->addAction(saveAsAction);
    fileMenu->addSeparator();
    auto* exitAction = fileMenu->addAction(tr("Exit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &MainWindow::close);
    connect(newAction, &QAction::triggered, this, &MainWindow::on_action_new_triggered);
    connect(openAction, &QAction::triggered, this, &MainWindow::on_action_open_triggered);
    connect(saveAction, &QAction::triggered, this, &MainWindow::on_action_save_triggered);
    connect(saveAsAction, &QAction::triggered, this, &MainWindow::on_action_save_as_triggered);

    auto* editMenu = menuBar()->addMenu(tr("&Edit"));
    auto* undo = actions->get_action_undo();
    auto* redo = actions->get_action_redo();
    undo->setIcon(QIcon(":/icon/undo.svg"));
    redo->setIcon(QIcon(":/icon/redo.svg"));
    editMenu->addAction(undo);
    editMenu->addAction(redo);
    connect(undo, &QAction::triggered, this, &MainWindow::on_action_undo_triggered);
    connect(redo, &QAction::triggered, this, &MainWindow::on_action_redo_triggered);
    editMenu->addSeparator();
    create_edit_actions(editMenu);

    auto* viewMenu = menuBar()->addMenu(tr("&View"));
    populate_view_menu(viewMenu);

    auto* drawMenu = menuBar()->addMenu(tr("&Draw"));
    const QList<QAction*> drawActions = {
        m_tools.select_action(),     m_tools.wire_action(),      m_tools.net_label_action(),
        m_tools.port_action(),       m_tools.bus_action(),       m_tools.bus_entry_action(),
        m_tools.no_connect_action(), m_tools.text_action(),      m_tools.orthogonal_action(),
        m_tools.line_action(),       m_tools.circle_action(),    m_tools.arc_action(),
        m_tools.polyline_action(),   m_tools.spline_action(),     m_tools.point_action(),
        m_tools.rectangle_action()};
    for (auto* action : drawActions) {
        drawMenu->addAction(action);
    }

    auto* placeMenu = menuBar()->addMenu(tr("&Place"));
    for (auto* action : m_tools.place_actions()) {
        placeMenu->addAction(action);
    }

    // 注册带快捷键的动作，确保在任意停靠面板获得焦点时仍可触发。
    for (auto* action : {saveAction, saveAsAction, undo, redo, actions->get_action_zoom_in(),
                         actions->get_action_zoom_out()}) {
        addAction(action);
    }
}

void MainWindow::create_edit_actions(QMenu* edit_menu)
{
    const auto make_action = [this](const QString& icon, const QString& text,
                                    const QString& tip) {
        auto* action = new QAction(QIcon(icon), text, this);
        action->setToolTip(tip);
        return action;
    };

    // 修改：旋转与镜像。
    auto* modifyMenu = edit_menu->addMenu(tr("修改"));
    auto* rotate_left =
        make_action(QStringLiteral(":/icon/rotate_left.svg"), tr("逆时针"),
                    tr("选中器件逆时针旋转 90°（Q）"));
    auto* rotate_right =
        make_action(QStringLiteral(":/icon/rotate_right.svg"), tr("顺时针"),
                    tr("选中器件顺时针旋转 90°（E）"));
    auto* mirror_horizontal =
        make_action(QStringLiteral(":/icon/mirror_horizontal.svg"), tr("水平镜像"),
                    tr("选中器件左右翻转（H）"));
    auto* mirror_vertical =
        make_action(QStringLiteral(":/icon/mirror_vertical.svg"), tr("垂直镜像"),
                    tr("选中器件上下翻转（V）"));
    for (auto* action : {rotate_left, rotate_right, mirror_horizontal, mirror_vertical}) {
        modifyMenu->addAction(action);
        m_transform_actions.append(action);
    }
    connect(rotate_left, &QAction::triggered, this,
            [this] { m_editor.rotate_selected_component(1); });
    connect(rotate_right, &QAction::triggered, this,
            [this] { m_editor.rotate_selected_component(-1); });
    connect(mirror_horizontal, &QAction::triggered, this,
            [this] { m_editor.mirror_selected_component(true); });
    connect(mirror_vertical, &QAction::triggered, this,
            [this] { m_editor.mirror_selected_component(false); });

    // 平移：方向键的小步移动。
    auto* moveMenu = edit_menu->addMenu(tr("平移"));
    auto* move_left = make_action(QStringLiteral(":/icon/arrow_left.svg"), tr("左移"),
                                  tr("选中对象向左平移 1.27mm（方向键，Shift 精调）"));
    auto* move_right = make_action(QStringLiteral(":/icon/arrow_right.svg"), tr("右移"),
                                   tr("选中对象向右平移 1.27mm（方向键，Shift 精调）"));
    auto* move_up = make_action(QStringLiteral(":/icon/arrow_up.svg"), tr("上移"),
                                tr("选中对象向上平移 1.27mm（方向键，Shift 精调）"));
    auto* move_down = make_action(QStringLiteral(":/icon/arrow_down.svg"), tr("下移"),
                                  tr("选中对象向下平移 1.27mm（方向键，Shift 精调）"));
    for (auto* action : {move_left, move_right, move_up, move_down}) {
        moveMenu->addAction(action);
        m_move_actions.append(action);
    }
    const auto move_by = [this](double dx, double dy) {
        m_editor.move_selected(eda::core::Vector2(dx, dy));
    };
    connect(move_left, &QAction::triggered, this, [move_by] { move_by(-1.27, 0.0); });
    connect(move_right, &QAction::triggered, this, [move_by] { move_by(1.27, 0.0); });
    connect(move_up, &QAction::triggered, this, [move_by] { move_by(0.0, 1.27); });
    connect(move_down, &QAction::triggered, this, [move_by] { move_by(0.0, -1.27); });

    // 剪贴板。
    auto* clipboardMenu = edit_menu->addMenu(tr("剪贴板"));
    auto* copy_action = make_action(QString(), tr("复制"), tr("复制选中对象（Ctrl+C）"));
    auto* cut_action = make_action(QString(), tr("剪切"), tr("剪切选中对象（Ctrl+X）"));
    auto* paste_action = make_action(QString(), tr("粘贴"), tr("粘贴剪贴板对象（Ctrl+V）"));
    auto* duplicate_action =
        make_action(QString(), tr("重复"), tr("复制并立即粘贴选中对象（Ctrl+D）"));
    for (auto* action : {copy_action, cut_action, paste_action, duplicate_action}) {
        clipboardMenu->addAction(action);
    }
    m_clipboard_actions = {copy_action, cut_action, duplicate_action};
    m_paste_action = paste_action;
    connect(copy_action, &QAction::triggered, this, [this] { m_editor.copy_selection(); });
    connect(cut_action, &QAction::triggered, this, [this] { m_editor.cut_selection(); });
    connect(paste_action, &QAction::triggered, this, [this] { m_editor.paste_clipboard(); });
    connect(duplicate_action, &QAction::triggered, this,
            [this] { m_editor.duplicate_selection(); });

    // 对齐。
    auto* alignMenu = edit_menu->addMenu(tr("对齐"));
    const std::array<std::pair<QString, AlignMode>, 6> align_modes = {{
        {tr("左对齐"), AlignMode::Left},
        {tr("水平居中"), AlignMode::HorizontalCenter},
        {tr("右对齐"), AlignMode::Right},
        {tr("顶对齐"), AlignMode::Top},
        {tr("垂直居中"), AlignMode::VerticalCenter},
        {tr("底对齐"), AlignMode::Bottom},
    }};
    for (const auto& [text, mode] : align_modes) {
        auto* action = make_action(QString(), text, tr("将选中对象按包围盒%1").arg(text));
        alignMenu->addAction(action);
        m_align_actions.append(action);
        connect(action, &QAction::triggered, this,
                [this, mode] { m_editor.align_selected(mode); });
    }

    // 层级。
    auto* z_order_menu = edit_menu->addMenu(tr("层级"));
    auto* bring_front = make_action(QString(), tr("置于顶层"), tr("将选中对象移到最上层"));
    auto* send_back = make_action(QString(), tr("置于底层"), tr("将选中对象移到最底层"));
    auto* raise = make_action(QString(), tr("上移一层"), tr("将选中对象向上移动一层"));
    auto* lower = make_action(QString(), tr("下移一层"), tr("将选中对象向下移动一层"));
    for (auto* action : {bring_front, send_back, raise, lower}) {
        z_order_menu->addAction(action);
        m_z_order_actions.append(action);
    }
    connect(bring_front, &QAction::triggered, this,
            [this] { m_editor.bring_selected_to_front(); });
    connect(send_back, &QAction::triggered, this, [this] { m_editor.send_selected_to_back(); });
    connect(raise, &QAction::triggered, this, [this] { m_editor.raise_selected(); });
    connect(lower, &QAction::triggered, this, [this] { m_editor.lower_selected(); });

    connect(&m_editor, &EditorController::clipboard_changed, this,
            &MainWindow::update_modify_actions);
    connect(&m_editor, &EditorController::selection_changed, this,
            &MainWindow::update_modify_actions);
    connect(&m_editor, &EditorController::document_changed, this,
            &MainWindow::update_modify_actions);
    update_modify_actions();
}

void MainWindow::populate_view_menu(QMenu* view_menu)
{
    auto* actions = ACTIONS_MANAGER::instance();
    auto* zoomIn = actions->get_action_zoom_in();
    auto* zoomOut = actions->get_action_zoom_out();
    auto* center = actions->get_action_center_view();
    zoomIn->setIcon(QIcon(":/icon/zoom_in.svg"));
    zoomOut->setIcon(QIcon(":/icon/zoom_out.svg"));
    center->setIcon(QIcon(":/icon/center_view.svg"));
    view_menu->addAction(zoomIn);
    view_menu->addAction(zoomOut);
    view_menu->addAction(center);
    connect(zoomIn, &QAction::triggered, this, &MainWindow::on_action_zoom_in_triggered);
    connect(zoomOut, &QAction::triggered, this, &MainWindow::on_action_zoom_out_triggered);
    connect(center, &QAction::triggered, this, &MainWindow::on_action_center_view_triggered);

    view_menu->addSeparator();
    auto* showAll = view_menu->addAction(tr("显示全部隐藏对象"));
    showAll->setStatusTip(tr("将所有隐藏对象恢复为可见"));
    connect(showAll, &QAction::triggered, this, [this] { m_editor.show_all_objects(); });
    view_menu->addAction(m_netlist_action);
    view_menu->addSeparator();

    // 各停靠面板的显隐由 ADS 提供的 toggleViewAction 统一管理。
    for (auto* dock : {m_library_dock, m_viewport_dock, m_property_dock, m_filter_dock}) {
        view_menu->addAction(dock->toggleViewAction());
    }
}

void MainWindow::create_tool_bars()
{
    auto* actions = ACTIONS_MANAGER::instance();

    auto* mainToolBar = addToolBar(tr("主工具栏"));
    mainToolBar->setObjectName(QStringLiteral("MainToolBar"));
    mainToolBar->setMovable(false);
    mainToolBar->addAction(actions->get_action_new());
    mainToolBar->addAction(actions->get_action_open());
    mainToolBar->addAction(actions->get_action_save());
    mainToolBar->addSeparator();
    mainToolBar->addAction(actions->get_action_undo());
    mainToolBar->addAction(actions->get_action_redo());
    mainToolBar->addSeparator();
    mainToolBar->addAction(actions->get_action_zoom_in());
    mainToolBar->addAction(actions->get_action_zoom_out());
    mainToolBar->addAction(actions->get_action_center_view());
    mainToolBar->addSeparator();

    // 绘图与放置工具按钮与菜单共用同一批 QAction，状态自动同步。
    for (auto* action : {m_tools.select_action(), m_tools.wire_action(),
                         m_tools.net_label_action(), m_tools.port_action(),
                         m_tools.bus_action(), m_tools.bus_entry_action(),
                         m_tools.no_connect_action(), m_tools.text_action(),
                         m_tools.orthogonal_action()}) {
        mainToolBar->addAction(action);
    }
    mainToolBar->addSeparator();
    for (auto* action : {m_tools.line_action(), m_tools.circle_action(), m_tools.arc_action(),
                         m_tools.polyline_action(), m_tools.spline_action(),
                         m_tools.point_action(), m_tools.rectangle_action()}) {
        mainToolBar->addAction(action);
    }

    // 网格工具栏：网格间距、网格显示与吸附开关，统一写回 SNAP_SETTINGS。
    auto* gridToolBar = addToolBar(tr("网格"));
    gridToolBar->setObjectName(QStringLiteral("GridToolBar"));
    gridToolBar->setMovable(false);

    m_grid_size_combo = new QComboBox(gridToolBar);
    for (const double size : kGridPresets) {
        m_grid_size_combo->addItem(tr("%1 mm").arg(size, 0, 'f', 3), size);
    }
    const int gridIndex = m_grid_size_combo->findData(m_tools.snap_settings().grid_size_mm);
    m_grid_size_combo->setCurrentIndex(gridIndex >= 0 ? gridIndex : 1);
    m_grid_size_combo->setToolTip(tr("网格间距，同时用于吸附与网格显示"));
    gridToolBar->addWidget(m_grid_size_combo);

    m_grid_visible_check = new QCheckBox(tr("显示"), gridToolBar);
    m_grid_visible_check->setToolTip(tr("显示/隐藏网格"));
    m_grid_visible_check->setChecked(m_tools.snap_settings().grid_visible);
    m_snap_enabled_check = new QCheckBox(tr("吸附"), gridToolBar);
    m_snap_enabled_check->setToolTip(tr("开启/关闭网格吸附（拖动时按住 Alt 临时自由）"));
    m_snap_enabled_check->setChecked(m_tools.snap_settings().snap_enabled);
    gridToolBar->addWidget(m_grid_visible_check);
    gridToolBar->addWidget(m_snap_enabled_check);

    connect(m_grid_size_combo, &QComboBox::currentIndexChanged, this, [this](int) {
        SNAP_SETTINGS settings = m_tools.snap_settings();
        settings.grid_size_mm = m_grid_size_combo->currentData().toDouble();
        m_tools.set_snap_settings(settings);
    });
    connect(m_grid_visible_check, &QCheckBox::toggled, this, [this](bool checked) {
        SNAP_SETTINGS settings = m_tools.snap_settings();
        settings.grid_visible = checked;
        m_tools.set_snap_settings(settings);
    });
    connect(m_snap_enabled_check, &QCheckBox::toggled, this, [this](bool checked) {
        SNAP_SETTINGS settings = m_tools.snap_settings();
        settings.snap_enabled = checked;
        m_tools.set_snap_settings(settings);
    });
}

void MainWindow::update_modify_actions()
{
    bool has_selection = false;
    bool has_component = false;
    for (const auto id : m_editor.selection().ids()) {
        const auto* object = m_editor.document().find(id);
        if (!object || object->locked) {
            continue;
        }
        has_selection = true;
        if (std::get_if<eda::core::Component>(&object->entity) ||
            std::get_if<eda::core::Pin>(&object->entity)) {
            has_component = true;
        }
    }
    for (auto* action : m_transform_actions) {
        action->setEnabled(has_component);
    }
    for (auto* action : m_move_actions) {
        action->setEnabled(has_selection);
    }
    const auto targets = m_editor.selected_top_level_ids();
    for (auto* action : m_clipboard_actions) {
        action->setEnabled(!targets.empty());
    }
    for (auto* action : m_align_actions) {
        action->setEnabled(targets.size() >= 2);
    }
    for (auto* action : m_z_order_actions) {
        action->setEnabled(!targets.empty());
    }
    if (m_paste_action) {
        m_paste_action->setEnabled(m_editor.can_paste());
    }
}

void MainWindow::activate_objects(const QList<qulonglong>& ids)
{
    if (ids.isEmpty()) {
        return;
    }
    m_editor.clear_selection();
    eda::core::Rect2 bounds;
    bool has_bounds = false;
    for (const qulonglong value : ids) {
        const eda::core::ObjectId id{value};
        const auto* object = m_editor.document().find(id);
        if (object == nullptr) {
            continue;
        }
        m_editor.toggle_selection(id);
        const eda::core::Rect2 object_bounds = eda::core::bounds(*object);
        if (object_bounds.isEmpty()) {
            continue;
        }
        if (!has_bounds) {
            bounds = object_bounds;
            has_bounds = true;
        } else {
            bounds.extend(object_bounds);
        }
    }
    if (has_bounds) {
        m_canvas->center_on(bounds);
    }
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
