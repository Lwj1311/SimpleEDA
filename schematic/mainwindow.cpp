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
#include "SARibbonApplicationButton.h"
#include "SARibbonBar.h"
#include "SARibbonCategory.h"
#include "SARibbonPanel.h"
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QMessageBox>
#include <QShortcut>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>
#include <QList>

namespace {

// 网格预设（mm）：View 面板下拉与配置校验共用。
constexpr std::array<double, 4> kGridPresets{0.635, 1.27, 2.54, 5.08};

bool is_grid_preset(double value)
{
    return std::any_of(kGridPresets.begin(), kGridPresets.end(),
                       [value](double preset) { return std::abs(preset - value) < 1e-9; });
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : SARibbonMainWindow(parent)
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
    setCentralWidget(m_canvas);
    create_ribbon_tabs();
    create_dock_panels();

    // 网格/吸附设置变化时同步状态栏与 View 面板控件，并写回配置文件。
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

    const auto make_action = [this](const QString& icon, const QString& text,
                                    const QString& tip) {
        auto* action = new QAction(QIcon(icon), text, this);
        action->setToolTip(tip);
        return action;
    };

    auto* modify = category->addPanel(tr("修改"));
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
        modify->addMediumAction(action);
        m_transform_actions.append(action);
    }

    auto* move = category->addPanel(tr("平移"));
    auto* move_left = make_action(QStringLiteral(":/icon/arrow_left.svg"), tr("左移"),
                                  tr("选中对象向左平移 1.27mm（方向键，Shift 精调）"));
    auto* move_right = make_action(QStringLiteral(":/icon/arrow_right.svg"), tr("右移"),
                                   tr("选中对象向右平移 1.27mm（方向键，Shift 精调）"));
    auto* move_up = make_action(QStringLiteral(":/icon/arrow_up.svg"), tr("上移"),
                                tr("选中对象向上平移 1.27mm（方向键，Shift 精调）"));
    auto* move_down = make_action(QStringLiteral(":/icon/arrow_down.svg"), tr("下移"),
                                  tr("选中对象向下平移 1.27mm（方向键，Shift 精调）"));
    for (auto* action : {move_left, move_right, move_up, move_down}) {
        move->addSmallAction(action);
        m_move_actions.append(action);
    }

    connect(rotate_left, &QAction::triggered, this,
            [this] { m_editor.rotate_selected_component(1); });
    connect(rotate_right, &QAction::triggered, this,
            [this] { m_editor.rotate_selected_component(-1); });
    connect(mirror_horizontal, &QAction::triggered, this,
            [this] { m_editor.mirror_selected_component(true); });
    connect(mirror_vertical, &QAction::triggered, this,
            [this] { m_editor.mirror_selected_component(false); });

    const auto move_by = [this](double dx, double dy) {
        m_editor.move_selected(eda::core::Vector2(dx, dy));
    };
    connect(move_left, &QAction::triggered, this, [move_by] { move_by(-1.27, 0.0); });
    connect(move_right, &QAction::triggered, this, [move_by] { move_by(1.27, 0.0); });
    connect(move_up, &QAction::triggered, this, [move_by] { move_by(0.0, 1.27); });
    connect(move_down, &QAction::triggered, this, [move_by] { move_by(0.0, -1.27); });

    auto* clipboard = category->addPanel(tr("剪贴板"));
    auto* copy_action = make_action(QString(), tr("复制"), tr("复制选中对象（Ctrl+C）"));
    auto* cut_action = make_action(QString(), tr("剪切"), tr("剪切选中对象（Ctrl+X）"));
    auto* paste_action = make_action(QString(), tr("粘贴"), tr("粘贴剪贴板对象（Ctrl+V）"));
    auto* duplicate_action =
        make_action(QString(), tr("重复"), tr("复制并立即粘贴选中对象（Ctrl+D）"));
    for (auto* action : {copy_action, cut_action, paste_action, duplicate_action}) {
        clipboard->addSmallAction(action);
    }
    m_clipboard_actions = {copy_action, cut_action, duplicate_action};
    m_paste_action = paste_action;
    connect(copy_action, &QAction::triggered, this, [this] { m_editor.copy_selection(); });
    connect(cut_action, &QAction::triggered, this, [this] { m_editor.cut_selection(); });
    connect(paste_action, &QAction::triggered, this, [this] { m_editor.paste_clipboard(); });
    connect(duplicate_action, &QAction::triggered, this,
            [this] { m_editor.duplicate_selection(); });

    auto* align = category->addPanel(tr("对齐"));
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
        align->addSmallAction(action);
        m_align_actions.append(action);
        connect(action, &QAction::triggered, this,
                [this, mode] { m_editor.align_selected(mode); });
    }

    auto* z_order = category->addPanel(tr("层级"));
    auto* bring_front = make_action(QString(), tr("置于顶层"), tr("将选中对象移到最上层"));
    auto* send_back = make_action(QString(), tr("置于底层"), tr("将选中对象移到最底层"));
    auto* raise = make_action(QString(), tr("上移一层"), tr("将选中对象向上移动一层"));
    auto* lower = make_action(QString(), tr("下移一层"), tr("将选中对象向下移动一层"));
    for (auto* action : {bring_front, send_back, raise, lower}) {
        z_order->addSmallAction(action);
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

    auto* netlist = new QAction(QIcon(":/icon/netlist.svg"), tr("网表"), this);
    netlist->setCheckable(true);
    netlist->setToolTip(tr("显示/隐藏网表（实时推导）"));
    panel->addMediumAction(netlist);
    m_netlist_action = netlist;
    connect(netlist, &QAction::toggled, this, [this](bool checked) {
        if (m_netlist_dock) {
            m_netlist_dock->setVisible(checked);
        }
    });

    // 网格面板：网格间距、网格显示与吸附开关，统一写回 SNAP_SETTINGS。
    auto* gridPanel = category->addPanel(tr("网格"));
    auto* gridWidget = new QWidget(gridPanel);
    auto* gridLayout = new QVBoxLayout(gridWidget);
    gridLayout->setContentsMargins(4, 2, 4, 2);
    gridLayout->setSpacing(2);

    m_grid_size_combo = new QComboBox(gridWidget);
    for (const double size : kGridPresets) {
        m_grid_size_combo->addItem(tr("%1 mm").arg(size, 0, 'f', 3), size);
    }
    const int gridIndex = m_grid_size_combo->findData(m_tools.snap_settings().grid_size_mm);
    m_grid_size_combo->setCurrentIndex(gridIndex >= 0 ? gridIndex : 1);
    m_grid_size_combo->setToolTip(tr("网格间距，同时用于吸附与网格显示"));

    auto* toggleLayout = new QHBoxLayout();
    toggleLayout->setContentsMargins(0, 0, 0, 0);
    toggleLayout->setSpacing(6);
    m_grid_visible_check = new QCheckBox(tr("显示"), gridWidget);
    m_grid_visible_check->setToolTip(tr("显示/隐藏网格"));
    m_grid_visible_check->setChecked(m_tools.snap_settings().grid_visible);
    m_snap_enabled_check = new QCheckBox(tr("吸附"), gridWidget);
    m_snap_enabled_check->setToolTip(tr("开启/关闭网格吸附（拖动时按住 Alt 临时自由）"));
    m_snap_enabled_check->setChecked(m_tools.snap_settings().snap_enabled);
    toggleLayout->addWidget(m_grid_visible_check);
    toggleLayout->addWidget(m_snap_enabled_check);

    gridLayout->addWidget(m_grid_size_combo);
    gridLayout->addLayout(toggleLayout);
    gridPanel->addLargeWidget(gridWidget);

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

void MainWindow::create_draw_panel(SARibbonCategory* category)
{
    auto* panel = category->addPanel(tr("Draw"));
    panel->addLargeAction(m_tools.select_action());
    panel->addLargeAction(m_tools.wire_action());
    panel->addLargeAction(m_tools.net_label_action());
    panel->addLargeAction(m_tools.port_action());
    panel->addLargeAction(m_tools.bus_action());
    panel->addLargeAction(m_tools.bus_entry_action());
    panel->addLargeAction(m_tools.text_action());
    panel->addMediumAction(m_tools.orthogonal_action());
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

    m_netlist_dock = new QDockWidget(tr("网表"), this);
    m_netlist_dock->setObjectName("NetlistDock");
    m_netlist_panel = new NETLIST_PANEL(m_editor, m_netlist_dock);
    m_netlist_dock->setWidget(m_netlist_panel);
    addDockWidget(Qt::RightDockWidgetArea, m_netlist_dock);
    tabifyDockWidget(propertyDock, m_netlist_dock);
    m_netlist_dock->hide();
    connect(m_netlist_dock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (m_netlist_action) {
            m_netlist_action->setChecked(visible);
        }
    });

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
