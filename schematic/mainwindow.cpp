#include "mainwindow.h"

#include "actions/actions_manager.h"
#include "../common/config/general_property.h"
#include "../common/settings/eda_json_settings.h"
#include "core/io/project_json.h"
#include "core/io/schematic_json.h"
#include "dialogs/component_library_panel.h"
#include "dialogs/general_property_panel.h"
#include "dialogs/netlist_panel.h"
#include "dialogs/project_tree_panel.h"
#include "dialogs/select_filter_panel.h"
#include "dialogs/viewport_property_panel.h"
#include "document_manager.h"
#include "panel_toggle_ball.h"
#include "core/hierarchy.h"
#include "interactions/sheet_symbol_place_action.h"
#include "status_bar_manager.h"
#include "symbol_editor_window.h"
#include "view/canvas.h"
#include "AutoHideDockContainer.h"
#include "DockAreaWidget.h"
#include "DockManager.h"
#include "DockWidget.h"

#include <QAction>
#include <QActionGroup>
#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStringList>
#include <QTabWidget>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <functional>
#include <map>
#include <set>

namespace {

// 停靠面板的最小宽度：保证右侧属性区有稳定、可读的固定宽度。
constexpr int kPanelMinimumWidth = 320;

// 网格预设（mm）：工具栏下拉与配置校验共用。
constexpr std::array<double, 4> kGridPresets{0.635, 1.27, 2.54, 5.08};

bool is_grid_preset(double value)
{
    return std::any_of(kGridPresets.begin(), kGridPresets.end(),
                       [value](double preset) { return std::abs(preset - value) < 1e-9; });
}

std::filesystem::path to_path(const QString& path)
{
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(path.toUtf8().constData());
#endif
}

QString from_path(const std::filesystem::path& path)
{
#ifdef _WIN32
    return QString::fromStdWString(path.wstring());
#else
    return QString::fromStdString(path.string());
#endif
}

// 父节点为 0 时返回项目根列表；找不到父节点时同样退回项目根。
std::vector<eda::core::ProjectNode>& siblings_of(eda::core::Project& project,
                                                 std::uint64_t parent_id)
{
    if (parent_id != 0) {
        if (auto* parent = eda::core::find_node(project, parent_id)) {
            return parent->children;
        }
    }
    return project.roots;
}

const eda::core::ProjectNode* first_schematic(const std::vector<eda::core::ProjectNode>& nodes)
{
    for (const auto& node : nodes) {
        if (node.type == eda::core::ProjectNodeType::Schematic) {
            return &node;
        }
        if (const auto* nested = first_schematic(node.children)) {
            return nested;
        }
    }
    return nullptr;
}

void reveal_in_file_manager(QWidget* parent, const QString& path, bool select_file)
{
    if (path.isEmpty()) {
        return;
    }
    const QFileInfo info(path);
#ifdef Q_OS_WIN
    if (select_file && info.exists()) {
        QProcess::startDetached(QStringLiteral("explorer.exe"),
                                {QStringLiteral("/select,"), QDir::toNativeSeparators(path)});
        return;
    }
#endif
    const QString dir = select_file ? info.absolutePath() : path;
    if (dir.isEmpty() || !QDir(dir).exists()) {
        QMessageBox::warning(parent, QObject::tr("路径不存在"), dir);
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    init_ui();
}

MainWindow::~MainWindow()
{
    // 显式先销毁多文档管理器：上下文析构会删除各自画布，
    // 必须发生在 QTabWidget 被父对象销毁之前，避免重复释放。
    delete m_documents;
    m_documents = nullptr;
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

    m_status_bar = new STATUS_BAR_MANAGER(this);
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
    connect(&m_tools, &ToolController::status_message, m_status_bar,
            &STATUS_BAR_MANAGER::update_status_message);

    // 画布快捷键统一挂到文档标签页：焦点在任一画布内时生效，
    // 焦点在属性面板等标签页外控件时不会误触发。
    const auto add_canvas_shortcut = [this](Qt::Key key, auto handler) {
        auto* shortcut = new QShortcut(QKeySequence(key), m_document_tabs);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, handler);
    };
    add_canvas_shortcut(Qt::Key_W, [this] { m_tools.activate_wire(); });
    add_canvas_shortcut(Qt::Key_Q, [this] {
        if (auto* editor = active_editor()) {
            editor->rotate_selected_component(1);
        }
    });
    add_canvas_shortcut(Qt::Key_E, [this] {
        if (auto* editor = active_editor()) {
            editor->rotate_selected_component(-1);
        }
    });
    add_canvas_shortcut(Qt::Key_H, [this] {
        if (auto* editor = active_editor()) {
            editor->mirror_selected_component(true);
        }
    });
    add_canvas_shortcut(Qt::Key_V, [this] {
        if (auto* editor = active_editor()) {
            editor->mirror_selected_component(false);
        }
    });
    add_canvas_shortcut(Qt::Key_O, [this] {
        auto* action = m_tools.orthogonal_action();
        action->setChecked(!action->isChecked());
    });

    const auto add_canvas_sequence = [this](const QKeySequence& sequence, auto handler) {
        auto* shortcut = new QShortcut(sequence, m_document_tabs);
        shortcut->setContext(Qt::WidgetWithChildrenShortcut);
        connect(shortcut, &QShortcut::activated, this, handler);
    };
    add_canvas_sequence(QKeySequence::Copy, [this] {
        if (auto* editor = active_editor()) {
            editor->copy_selection();
        }
    });
    add_canvas_sequence(QKeySequence::Cut, [this] {
        if (auto* editor = active_editor()) {
            editor->cut_selection();
        }
    });
    add_canvas_sequence(QKeySequence::Paste, [this] {
        if (auto* editor = active_editor()) {
            editor->paste_clipboard();
        }
    });
    add_canvas_sequence(QKeySequence(QStringLiteral("Ctrl+D")), [this] {
        if (auto* editor = active_editor()) {
            editor->duplicate_selection();
        }
    });

    update_window_title();
    start_untitled_project();
    showMaximized();
}

void MainWindow::create_document_area()
{
    // 中央区用 QStackedWidget 承载“文档标签页”与“空白占位页”：
    // 没有打开图纸时切换到占位页，避免中央区一片空白。
    m_document_stack = new QStackedWidget(this);
    m_document_stack->setObjectName(QStringLiteral("DocumentStack"));

    m_document_tabs = new QTabWidget(m_document_stack);
    m_document_tabs->setObjectName(QStringLiteral("DocumentTabs"));
    m_document_tabs->setDocumentMode(true);
    m_document_tabs->setTabsClosable(true);
    m_document_tabs->setMovable(true);

    // 空白占位页：居中显示图标、提示文案与两个快捷按钮。
    m_placeholder_page = new QWidget(m_document_stack);
    m_placeholder_page->setObjectName(QStringLiteral("PlaceholderPage"));
    auto* outer_layout = new QVBoxLayout(m_placeholder_page);
    outer_layout->setContentsMargins(48, 48, 48, 48);
    outer_layout->addStretch(1);

    auto* center = new QWidget(m_placeholder_page);
    auto* center_layout = new QVBoxLayout(center);
    center_layout->setAlignment(Qt::AlignCenter);
    center_layout->setSpacing(12);

    auto* icon_label = new QLabel(center);
    icon_label->setPixmap(QIcon(QStringLiteral(":/icon/project.svg")).pixmap(64, 64));
    icon_label->setAlignment(Qt::AlignCenter);

    auto* title_label = new QLabel(tr("没有打开的图纸"), center);
    title_label->setAlignment(Qt::AlignCenter);
    QFont title_font = title_label->font();
    title_font.setPointSize(title_font.pointSize() + 4);
    title_font.setBold(true);
    title_label->setFont(title_font);

    auto* hint_label =
        new QLabel(tr("双击左侧项目树中的图纸节点，或点击下方按钮开始绘制原理图。"), center);
    hint_label->setAlignment(Qt::AlignCenter);
    hint_label->setStyleSheet(QStringLiteral("color: palette(mid);"));

    auto* buttons_layout = new QHBoxLayout();
    buttons_layout->setAlignment(Qt::AlignCenter);
    buttons_layout->setSpacing(8);
    auto* new_button =
        new QPushButton(QIcon(QStringLiteral(":/icon/new.svg")), tr("新建原理图"), center);
    auto* open_button =
        new QPushButton(QIcon(QStringLiteral(":/icon/open.svg")), tr("打开项目…"), center);
    buttons_layout->addWidget(new_button);
    buttons_layout->addWidget(open_button);

    center_layout->addWidget(icon_label);
    center_layout->addWidget(title_label);
    center_layout->addWidget(hint_label);
    center_layout->addLayout(buttons_layout);

    outer_layout->addWidget(center, 0, Qt::AlignCenter);
    outer_layout->addStretch(1);

    connect(new_button, &QPushButton::clicked, this, &MainWindow::on_action_new_triggered);
    connect(open_button, &QPushButton::clicked, this, [this] { open_project(); });

    m_document_stack->addWidget(m_document_tabs);
    m_document_stack->addWidget(m_placeholder_page);

    // 画布固定在中央停靠区：QOpenGLWidget 浮动/重建会导致渲染上下文丢失。
    // 关键：setWidget 默认会把内容包进 QScrollArea，QOpenGLWidget 嵌在其 viewport 内
    // 会破坏 FBO 到屏幕的合成（表现为黑屏）；ForceNoScrollArea 使其直接作为 dock 内容。
    m_canvas_dock = new ads::CDockWidget(m_dock_manager, tr("画布"));
    m_canvas_dock->setObjectName(QStringLiteral("CanvasDock"));
    m_canvas_dock->setWidget(m_document_stack, ads::CDockWidget::ForceNoScrollArea);
    m_dock_manager->setCentralWidget(m_canvas_dock);

    m_documents = new DOCUMENT_MANAGER(m_tools, m_document_tabs, this);
    connect(m_documents, &DOCUMENT_MANAGER::context_opened, this,
            &MainWindow::on_context_opened);
    connect(m_documents, &DOCUMENT_MANAGER::context_activated, this,
            &MainWindow::on_context_activated);
    connect(m_documents, &DOCUMENT_MANAGER::context_closed, this, &MainWindow::on_context_closed);
    connect(m_documents, &DOCUMENT_MANAGER::context_dirty_changed, this,
            &MainWindow::on_context_dirty_changed);
    connect(m_documents, &DOCUMENT_MANAGER::context_saved, this, &MainWindow::on_context_saved);

    update_document_placeholder();
    create_panel_toggle_balls();
}

void MainWindow::update_document_placeholder()
{
    if (m_document_stack == nullptr) {
        return;
    }
    // 没有打开的上下文时显示空白占位页，否则显示文档标签页。
    const bool empty = m_documents == nullptr || m_documents->contexts().empty();
    m_document_stack->setCurrentWidget(empty ? m_placeholder_page : m_document_tabs);
}

void MainWindow::create_panel_toggle_balls()
{
    if (m_document_stack == nullptr) {
        return;
    }
    m_left_toggle_ball = new PANEL_TOGGLE_BALL(PANEL_TOGGLE_BALL::Side::Left, m_document_stack);
    m_right_toggle_ball = new PANEL_TOGGLE_BALL(PANEL_TOGGLE_BALL::Side::Right, m_document_stack);
    connect(m_left_toggle_ball, &QAbstractButton::clicked, this,
            [this] { toggle_panel_side(true); });
    connect(m_right_toggle_ball, &QAbstractButton::clicked, this,
            [this] { toggle_panel_side(false); });
    m_document_stack->installEventFilter(this);
    position_panel_toggle_balls();
    update_panel_toggle_state(true);
    update_panel_toggle_state(false);
}

void MainWindow::position_panel_toggle_balls()
{
    if (m_document_stack == nullptr) {
        return;
    }
    // 贴画布左右边缘垂直居中，留出少量边距避免压住内容。
    constexpr int kEdgeMargin = 6;
    if (m_left_toggle_ball != nullptr) {
        const QSize hint = m_left_toggle_ball->sizeHint();
        m_left_toggle_ball->resize(hint);
        m_left_toggle_ball->move(kEdgeMargin, (m_document_stack->height() - hint.height()) / 2);
        m_left_toggle_ball->raise();
    }
    if (m_right_toggle_ball != nullptr) {
        const QSize hint = m_right_toggle_ball->sizeHint();
        m_right_toggle_ball->resize(hint);
        m_right_toggle_ball->move(m_document_stack->width() - hint.width() - kEdgeMargin,
                                  (m_document_stack->height() - hint.height()) / 2);
        m_right_toggle_ball->raise();
    }
}

void MainWindow::register_panel_dock(bool left_side, ads::CDockWidget* dock)
{
    if (dock == nullptr) {
        return;
    }
    auto& docks = left_side ? m_left_panel_docks : m_right_panel_docks;
    if (!docks.contains(dock)) {
        docks.append(dock);
    }
    // 任意面板被单独关闭/打开时同步悬浮球箭头状态。
    connect(dock, &ads::CDockWidget::viewToggled, this,
            [this, left_side](bool) { update_panel_toggle_state(left_side); });
}

void MainWindow::toggle_panel_side(bool left_side)
{
    const auto& docks = left_side ? m_left_panel_docks : m_right_panel_docks;
    auto& hidden = left_side ? m_left_hidden_docks : m_right_hidden_docks;
    if (docks.isEmpty()) {
        return;
    }

    const bool any_open = std::any_of(docks.cbegin(), docks.cend(),
                                      [](ads::CDockWidget* dock) { return !dock->isClosed(); });
    if (any_open) {
        // 记录隐藏前打开的面板，恢复时保持原有标签集合。
        hidden.clear();
        for (ads::CDockWidget* dock : docks) {
            if (dock->isClosed()) {
                continue;
            }
            hidden.append(dock);
            dock->toggleView(false);
        }
    } else {
        QList<ads::CDockWidget*> restore = hidden;
        if (restore.isEmpty()) {
            // 用户此前已手动关闭全部面板时，至少恢复该侧的默认主面板。
            restore.append(docks.first());
        }
        for (ads::CDockWidget* dock : restore) {
            if (dock != nullptr && dock->isClosed()) {
                dock->toggleView(true);
            }
        }
        hidden.clear();
    }
    update_panel_toggle_state(left_side);
}

void MainWindow::update_panel_toggle_state(bool left_side)
{
    PANEL_TOGGLE_BALL* ball = left_side ? m_left_toggle_ball : m_right_toggle_ball;
    if (ball == nullptr) {
        return;
    }
    const auto& docks = left_side ? m_left_panel_docks : m_right_panel_docks;
    const bool expanded = std::any_of(docks.cbegin(), docks.cend(),
                                      [](ads::CDockWidget* dock) { return !dock->isClosed(); });
    ball->set_expanded(expanded);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_document_stack
        && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        position_panel_toggle_balls();
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::create_dock_panels()
{
    // 高亮当前获得焦点的停靠面板，接近现代 IDE 的视觉反馈。
    ads::CDockManager::setConfigFlag(ads::CDockManager::FocusHighlighting, true);
    m_dock_manager = new ads::CDockManager(this);
    m_dock_manager->setObjectName(QStringLiteral("DockManager"));
    setCentralWidget(m_dock_manager);

    create_document_area();

    // 左侧：项目 / 元器件库 / 视图属性 固定在同一个左侧停靠区，以标签页切换。
    m_project_dock = new ads::CDockWidget(m_dock_manager, tr("项目"));
    m_project_dock->setObjectName(QStringLiteral("ProjectDock"));
    m_project_dock->setMinimumWidth(220);
    m_project_tree_panel = new PROJECT_TREE_PANEL(m_project_dock);
    m_project_dock->setWidget(m_project_tree_panel);
    ads::CDockAreaWidget* left_area =
        m_dock_manager->addDockWidget(ads::LeftDockWidgetArea, m_project_dock);
    connect(m_project_tree_panel, &PROJECT_TREE_PANEL::command_requested, this,
            &MainWindow::on_project_command);
    connect(m_project_tree_panel, &PROJECT_TREE_PANEL::new_project_requested, this,
            &MainWindow::new_project);
    connect(m_project_tree_panel, &PROJECT_TREE_PANEL::open_project_requested, this,
            &MainWindow::open_project);

    m_library_dock = new ads::CDockWidget(tr("元器件库"), m_dock_manager);
    m_library_dock->setObjectName(QStringLiteral("ComponentLibraryDock"));
    m_library_dock->setMinimumWidth(220);
    m_component_library_panel = new COMPONENT_LIBRARY_PANEL(m_tools, m_library_dock);
    m_library_dock->setWidget(m_component_library_panel);
    m_dock_manager->addDockWidgetTabToArea(m_library_dock, left_area);

    m_viewport_dock = new ads::CDockWidget(tr("视图属性"), m_dock_manager);
    m_viewport_dock->setObjectName(QStringLiteral("ViewPortPanel"));
    m_viewport_dock->setMinimumWidth(kPanelMinimumWidth);
    m_view_port_panel = new VIEWPORT_PROPERTY_PANEL(m_viewport_dock);
    m_viewport_dock->setWidget(m_view_port_panel);
    m_dock_manager->addDockWidgetTabToArea(m_viewport_dock, left_area);

    // 层次结构：按实例展示图纸引用关系，双击打开对应图纸。
    m_hierarchy_dock = new ads::CDockWidget(tr("层次结构"), m_dock_manager);
    m_hierarchy_dock->setObjectName(QStringLiteral("HierarchyDock"));
    m_hierarchy_dock->setMinimumWidth(220);
    m_hierarchy_panel = new HIERARCHY_TREE_PANEL(m_hierarchy_dock);
    m_hierarchy_dock->setWidget(m_hierarchy_panel);
    m_dock_manager->addDockWidgetTabToArea(m_hierarchy_dock, left_area);
    m_hierarchy_panel->set_source([this] { return build_hierarchy_tree_entries(); });
    connect(m_hierarchy_panel, &HIERARCHY_TREE_PANEL::sheet_activated, this,
            [this](qulonglong sheet_id) {
                open_child_sheet(static_cast<std::uint64_t>(sheet_id));
            });

    m_project_dock->setAsCurrentTab();
    // 左侧面板登记到悬浮球，球可整组收起/展开。
    register_panel_dock(true, m_project_dock);
    register_panel_dock(true, m_library_dock);
    register_panel_dock(true, m_viewport_dock);
    register_panel_dock(true, m_hierarchy_dock);
    update_panel_toggle_state(true);

    // 右侧：常规属性 / 选择筛选器 / 网表 固定在同一个右侧停靠区，
    // 以标签页切换，不再使用点击外部就收起的 Auto-Hide 侧栏。
    m_property_dock = new ads::CDockWidget(m_dock_manager, tr("常规属性"));
    m_property_dock->setObjectName(QStringLiteral("GeneralPropertyDock"));
    m_property_dock->setMinimumWidth(kPanelMinimumWidth);
    m_general_property_panel = new GENERAL_PROPERTY_PANEL(nullptr, m_property_dock);
    m_property_dock->setWidget(m_general_property_panel);
    ads::CDockAreaWidget* right_area =
        m_dock_manager->addDockWidget(ads::RightDockWidgetArea, m_property_dock);

    m_filter_dock = new ads::CDockWidget(tr("选择筛选器"), m_dock_manager);
    m_filter_dock->setObjectName(QStringLiteral("SelectionFilterDock"));
    m_filter_dock->setMinimumWidth(kPanelMinimumWidth);
    m_selection_filter_panel = new SELECTION_FILTER_PANEL(m_filter_dock);
    m_filter_dock->setWidget(m_selection_filter_panel);
    m_dock_manager->addDockWidgetTabToArea(m_filter_dock, right_area);

    m_netlist_dock = new ads::CDockWidget(tr("网表"), m_dock_manager);
    m_netlist_dock->setObjectName(QStringLiteral("NetlistDock"));
    m_netlist_dock->setMinimumWidth(kPanelMinimumWidth);
    m_netlist_panel = new NETLIST_PANEL(nullptr, m_netlist_dock);
    m_netlist_dock->setWidget(m_netlist_panel);
    connect(m_netlist_panel, &NETLIST_PANEL::objects_activated, this, &MainWindow::activate_objects);
    // 项目层次数据源：网表 / BOM / ERC 均按当前项目与已打开文档重新展开。
    NETLIST_PANEL::PROJECT_SOURCE source;
    source.netlist = [this] { return build_hierarchical_netlist(); };
    source.bom = [this] { return build_hierarchical_bom(); };
    source.erc = [this] { return build_hierarchical_erc(); };
    m_netlist_panel->set_project_source(std::move(source));
    m_dock_manager->addDockWidgetTabToArea(m_netlist_dock, right_area);
    register_panel_dock(false, m_property_dock);
    register_panel_dock(false, m_filter_dock);
    register_panel_dock(false, m_netlist_dock);
    update_panel_toggle_state(false);

    m_netlist_action = new QAction(QIcon(":/icon/netlist.svg"), tr("网表"), this);
    m_netlist_action->setCheckable(true);
    m_netlist_action->setToolTip(tr("显示/隐藏网表（实时推导）"));
    connect(m_netlist_action, &QAction::toggled, m_netlist_dock, &ads::CDockWidget::toggleView);
    connect(m_netlist_dock, &ads::CDockWidget::viewToggled, this, [this](bool visible) {
        const QSignalBlocker blocker(m_netlist_action);
        m_netlist_action->setChecked(visible);
    });

    // 筛选器面板始终把掩码转发给当前活动文档。
    connect(m_selection_filter_panel, &SELECTION_FILTER_PANEL::filter_changed, this,
            [this](const SELECTION_MASK& mask) {
                if (auto* editor = active_editor()) {
                    editor->set_filter(mask);
                }
            });
}

void MainWindow::create_menus()
{
    auto* actions = ACTIONS_MANAGER::instance();

    // 符号库编辑器入口：项目菜单与文件菜单共用同一个 action，任一处都能打开。
    auto* symbolEditorAction = new QAction(tr("符号库编辑器…"), this);
    symbolEditorAction->setToolTip(tr("打开符号库编辑器，创作普通/电源/端口/图框符号"));
    connect(symbolEditorAction, &QAction::triggered, this, &MainWindow::open_symbol_editor);

    auto* projectMenu = menuBar()->addMenu(tr("&项目"));
    auto* newProjectAction = projectMenu->addAction(tr("新建项目…"));
    connect(newProjectAction, &QAction::triggered, this, &MainWindow::new_project);
    auto* openProjectAction = projectMenu->addAction(tr("打开项目…"));
    connect(openProjectAction, &QAction::triggered, this, &MainWindow::open_project);
    projectMenu->addSeparator();
    auto* newSheetAction = projectMenu->addAction(tr("新建原理图…"));
    connect(newSheetAction, &QAction::triggered, this, &MainWindow::on_action_new_triggered);
    auto* newFolderAction = projectMenu->addAction(tr("新建文件夹…"));
    connect(newFolderAction, &QAction::triggered, this, [this] { new_folder(0); });
    projectMenu->addSeparator();
    // 图纸幅面：每张图纸独立保存，切换后画布显示对应图框。
    auto* pageMenu = projectMenu->addMenu(tr("图纸设置"));
    pageMenu->setToolTip(tr("选择当前图纸的幅面（A0–A4），每张图纸独立保存"));
    m_page_size_group = new QActionGroup(this);
    m_page_size_group->setExclusive(true);
    const std::array<eda::core::PageSize, 5> page_sizes = {
        eda::core::PageSize::A0, eda::core::PageSize::A1, eda::core::PageSize::A2,
        eda::core::PageSize::A3, eda::core::PageSize::A4};
    for (const eda::core::PageSize size : page_sizes) {
        auto* action = pageMenu->addAction(
            QString::fromLatin1(eda::core::page_size_name(size).data()));
        action->setCheckable(true);
        action->setData(static_cast<int>(size));
        m_page_size_group->addAction(action);
        m_page_size_actions.append(action);
        connect(action, &QAction::triggered, this, [this, size] { apply_page_size(size); });
    }
    update_page_actions();
    projectMenu->addSeparator();
    // 层次图：在当前图纸放置引用其它图纸的图纸符号。
    auto* placeSymbolAction = projectMenu->addAction(tr("放置图纸符号…"));
    placeSymbolAction->setToolTip(tr("在当前图纸放置层次符号，引用项目中的另一张图纸"));
    connect(placeSymbolAction, &QAction::triggered, this, &MainWindow::place_sheet_symbol);
    auto* syncSymbolAction = projectMenu->addAction(tr("同步图纸符号入口"));
    syncSymbolAction->setToolTip(tr("按子图纸端口补齐或清理选中图纸符号的入口"));
    connect(syncSymbolAction, &QAction::triggered, this, &MainWindow::sync_sheet_symbol_entries);
    auto* validateAction = projectMenu->addAction(tr("校验层次结构"));
    validateAction->setToolTip(tr("检查入口与端口匹配、方向冲突、重复实例名与循环引用"));
    connect(validateAction, &QAction::triggered, this, &MainWindow::validate_hierarchy);
    auto* annotateAction = projectMenu->addAction(tr("自动编号位号（当前图纸）"));
    annotateAction->setToolTip(tr("按位号前缀分组，自上而下、自左向右重新编号"));
    connect(annotateAction, &QAction::triggered, this, [this] {
        EditorController* editor = active_editor();
        if (editor == nullptr) {
            return;
        }
        editor->annotate_references();
        m_status_bar->update_status_message(tr("已按位置自动编号当前图纸的器件位号"));
    });
    auto* backAction = projectMenu->addAction(tr("返回上层图纸"));
    backAction->setShortcut(QKeySequence(QStringLiteral("Alt+Up")));
    connect(backAction, &QAction::triggered, this, &MainWindow::go_back_to_parent_sheet);
    projectMenu->addSeparator();
    auto* saveProjectAction = projectMenu->addAction(tr("保存项目"));
    connect(saveProjectAction, &QAction::triggered, this, [this] { save_project(); });
    auto* saveAllAction = projectMenu->addAction(tr("全部保存"));
    saveAllAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")));
    connect(saveAllAction, &QAction::triggered, this, [this] {
        if (!m_documents->save_all(this)) {
            return;
        }
        if (m_project_dirty) {
            save_project();
        }
    });
    addAction(saveAllAction);
    projectMenu->addSeparator();
    auto* propertiesAction = projectMenu->addAction(tr("项目属性…"));
    connect(propertiesAction, &QAction::triggered, this, &MainWindow::show_project_properties);
    projectMenu->addSeparator();
    projectMenu->addAction(symbolEditorAction);
    projectMenu->addSeparator();
    auto* closeProjectAction = projectMenu->addAction(tr("关闭项目"));
    connect(closeProjectAction, &QAction::triggered, this, [this] { close_project(); });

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
    fileMenu->addAction(symbolEditorAction);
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

    refresh_undo_redo_actions();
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
    connect(rotate_left, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->rotate_selected_component(1);
        }
    });
    connect(rotate_right, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->rotate_selected_component(-1);
        }
    });
    connect(mirror_horizontal, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->mirror_selected_component(true);
        }
    });
    connect(mirror_vertical, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->mirror_selected_component(false);
        }
    });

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
        if (auto* editor = active_editor()) {
            editor->move_selected(eda::core::Vector2(dx, dy));
        }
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
    connect(copy_action, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->copy_selection();
        }
    });
    connect(cut_action, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->cut_selection();
        }
    });
    connect(paste_action, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->paste_clipboard();
        }
    });
    connect(duplicate_action, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->duplicate_selection();
        }
    });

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
        connect(action, &QAction::triggered, this, [this, mode] {
            if (auto* editor = active_editor()) {
                editor->align_selected(mode);
            }
        });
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
    connect(bring_front, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->bring_selected_to_front();
        }
    });
    connect(send_back, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->send_selected_to_back();
        }
    });
    connect(raise, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->raise_selected();
        }
    });
    connect(lower, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->lower_selected();
        }
    });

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
    connect(showAll, &QAction::triggered, this, [this] {
        if (auto* editor = active_editor()) {
            editor->show_all_objects();
        }
    });
    view_menu->addAction(m_netlist_action);
    view_menu->addSeparator();

    // 各停靠面板的显隐由 ADS 提供的 toggleViewAction 统一管理。
    for (auto* dock :
         {m_project_dock, m_library_dock, m_viewport_dock, m_property_dock, m_filter_dock}) {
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

EditorController* MainWindow::active_editor() const
{
    DOCUMENT_CONTEXT* context = active_context();
    return context != nullptr ? &context->editor() : nullptr;
}

DOCUMENT_CONTEXT* MainWindow::active_context() const
{
    return m_documents != nullptr ? m_documents->active() : nullptr;
}

CANVAS_SHOW* MainWindow::active_canvas() const
{
    DOCUMENT_CONTEXT* context = active_context();
    return context != nullptr ? context->canvas() : nullptr;
}

void MainWindow::on_context_opened(DOCUMENT_CONTEXT* context)
{
    if (context == nullptr) {
        return;
    }
    CANVAS_SHOW* canvas = context->canvas();
    if (canvas != nullptr) {
        connect(canvas, &CANVAS_SHOW::coordinates_changed, this,
                [this, context](double x, double y) {
                    if (m_documents->active() != context) {
                        return;
                    }
                    m_status_bar->update_coordinates({x, y});
                });
        connect(canvas, &CANVAS_SHOW::view_changed, this, [this, context] {
            if (m_documents->active() != context || context->canvas() == nullptr) {
                return;
            }
            if (m_view_port_panel) {
                m_view_port_panel->setData(context->canvas()->viewport_state());
            }
        });
        // 双击图纸符号下钻到其引用的子图纸。
        connect(canvas, &CANVAS_SHOW::sheet_symbol_activated, this,
                [this, context](qulonglong sheet_id) {
                    if (m_documents->active() != context) {
                        return;
                    }
                    open_child_sheet(static_cast<std::uint64_t>(sheet_id));
                });
    }

    EditorController& editor = context->editor();
    connect(&editor, &EditorController::file_changed, this, [this, context] {
        if (m_documents->active() == context) {
            update_window_title();
        }
    });
    connect(&editor, &EditorController::dirty_changed, this, [this, context] {
        sync_tree_state(context);
        if (m_documents->active() == context) {
            update_window_title();
        }
    });
    connect(&editor, &EditorController::history_changed, this, [this, context] {
        if (m_documents->active() == context) {
            refresh_undo_redo_actions();
        }
    });
    connect(&editor, &EditorController::selection_changed, this, [this, context] {
        if (m_documents->active() == context) {
            update_modify_actions();
        }
    });
    connect(&editor, &EditorController::document_changed, this, [this, context] {
        if (m_documents->active() == context) {
            update_modify_actions();
        }
    });
    connect(&editor, &EditorController::clipboard_changed, this, [this, context] {
        if (m_documents->active() == context) {
            update_modify_actions();
        }
    });

    sync_tree_state(context);
    // 首张图纸打开后，中央区从空白占位页切回文档标签页。
    update_document_placeholder();
}

void MainWindow::on_context_activated(DOCUMENT_CONTEXT* context)
{
    activate_context(context);
}

void MainWindow::on_context_closed(DOCUMENT_CONTEXT* context)
{
    if (context == nullptr) {
        return;
    }
    m_project_tree_panel->set_node_state(context->sheet_id(), false, false);
    if (m_documents->active() == nullptr) {
        m_active_sheet_id = 0;
        m_tools.set_editor(nullptr);
        m_general_property_panel->bind_editor(nullptr);
        m_netlist_panel->bind_editor(nullptr);
        update_window_title();
        refresh_undo_redo_actions();
        update_modify_actions();
        update_page_actions();
    }
    // 最后一张图纸关闭后，中央区切到空白占位页。
    update_document_placeholder();
}

void MainWindow::on_context_dirty_changed(DOCUMENT_CONTEXT* context)
{
    sync_tree_state(context);
    if (m_documents->active() == context) {
        update_window_title();
    }
}

void MainWindow::on_context_saved(DOCUMENT_CONTEXT* context)
{
    sync_node_path(context);
    m_project_tree_panel->model()->reload();
    sync_tree_state(context);
}

void MainWindow::activate_context(DOCUMENT_CONTEXT* context)
{
    if (context == nullptr) {
        return;
    }
    // 1. 先取消进行中的工具动作并切回选择工具。
    m_tools.activate_select();
    // 2. 工具重定向到活动文档。
    m_tools.set_editor(&context->editor());
    m_active_sheet_id = context->sheet_id();
    if (m_project && context->sheet_id() != 0) {
        m_project->active_sheet_id = context->sheet_id();
    }
    // 3-5. 属性/网表/筛选器面板重绑定。
    m_general_property_panel->bind_editor(&context->editor());
    m_netlist_panel->bind_editor(&context->editor());
    m_selection_filter_panel->set_filter(context->editor().filter());
    // 6. 视图属性跟随活动画布。
    if (context->canvas() != nullptr) {
        m_view_port_panel->setData(context->canvas()->viewport_state());
        context->canvas()->setFocus();
        context->canvas()->update();
    }
    // 7-8. 窗口标题、撤销状态。
    update_window_title();
    refresh_undo_redo_actions();
    update_modify_actions();
    update_page_actions();
    // 9. 层次结构随活动图纸高亮刷新。
    if (m_hierarchy_panel != nullptr) {
        m_hierarchy_panel->refresh();
    }
}

void MainWindow::sync_tree_state(DOCUMENT_CONTEXT* context)
{
    if (context == nullptr) {
        return;
    }
    m_project_tree_panel->set_node_state(context->sheet_id(), true, context->is_dirty());
}

void MainWindow::sync_all_tree_states()
{
    for (DOCUMENT_CONTEXT* context : m_documents->contexts()) {
        sync_tree_state(context);
    }
}

void MainWindow::update_modify_actions()
{
    EditorController* editor = active_editor();
    if (editor == nullptr) {
        for (auto* action : m_transform_actions) {
            action->setEnabled(false);
        }
        for (auto* action : m_move_actions) {
            action->setEnabled(false);
        }
        for (auto* action : m_clipboard_actions) {
            action->setEnabled(false);
        }
        for (auto* action : m_align_actions) {
            action->setEnabled(false);
        }
        for (auto* action : m_z_order_actions) {
            action->setEnabled(false);
        }
        if (m_paste_action) {
            m_paste_action->setEnabled(false);
        }
        return;
    }

    bool has_selection = false;
    bool has_component = false;
    for (const auto id : editor->selection().ids()) {
        const auto* object = editor->document().find(id);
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
    const auto targets = editor->selected_top_level_ids();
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
        m_paste_action->setEnabled(editor->can_paste());
    }
}

void MainWindow::update_page_actions()
{
    const EditorController* editor = active_editor();
    const bool has_editor = editor != nullptr;
    const eda::core::PageSize current =
        has_editor ? editor->page().size : eda::core::PageSize::A4;
    for (QAction* action : m_page_size_actions) {
        action->setEnabled(has_editor);
        const QSignalBlocker blocker(action);
        action->setChecked(has_editor && action->data().toInt() == static_cast<int>(current));
    }
}

void MainWindow::apply_page_size(eda::core::PageSize size)
{
    EditorController* editor = active_editor();
    if (editor == nullptr) {
        return;
    }
    eda::core::PageSettings page = editor->page();
    if (page.size == size) {
        update_page_actions();
        return;
    }
    page.size = size;
    editor->set_page(page);
    if (CANVAS_SHOW* canvas = active_canvas()) {
        canvas->fit_page();
    }
    update_page_actions();
    m_status_bar->update_status_message(
        tr("图纸幅面已切换为 %1")
            .arg(QString::fromLatin1(eda::core::page_size_name(size).data())));
}

void MainWindow::refresh_undo_redo_actions()
{
    auto* actions = ACTIONS_MANAGER::instance();
    EditorController* editor = active_editor();
    actions->get_action_undo()->setEnabled(editor != nullptr && editor->can_undo());
    actions->get_action_redo()->setEnabled(editor != nullptr && editor->can_redo());
}

void MainWindow::activate_objects(const QList<qulonglong>& ids)
{
    EditorController* editor = active_editor();
    CANVAS_SHOW* canvas = active_canvas();
    if (editor == nullptr || canvas == nullptr || ids.isEmpty()) {
        return;
    }
    editor->clear_selection();
    eda::core::Rect2 bounds;
    bool has_bounds = false;
    for (const qulonglong value : ids) {
        const eda::core::ObjectId id{value};
        const auto* object = editor->document().find(id);
        if (object == nullptr) {
            continue;
        }
        editor->toggle_selection(id);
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
        canvas->center_on(bounds);
    }
}

void MainWindow::on_action_new_triggered()
{
    if (!m_project) {
        start_untitled_project();
    }
    std::uint64_t parent_id = 0;
    const QModelIndex index = m_project_tree_panel->current_index();
    if (index.isValid() && m_project) {
        const auto* node = m_project_tree_panel->model()->node_for_index(index);
        if (node != nullptr) {
            if (node->type == eda::core::ProjectNodeType::Folder) {
                parent_id = node->id;
            } else if (const auto* parent = eda::core::find_parent(*m_project, node->id)) {
                parent_id = parent->id;
            }
        }
    }
    new_schematic(parent_id);
}

void MainWindow::on_action_open_triggered()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Open Schematic"), QString(),
                                                      tr("SimpleEDA (*.json);;All Files (*)"));
    if (path.isEmpty()) {
        return;
    }
    open_external_schematic(path);
}

void MainWindow::on_action_save_triggered()
{
    if (DOCUMENT_CONTEXT* context = active_context()) {
        save_schematic(context, false);
    }
}

void MainWindow::on_action_save_as_triggered()
{
    if (DOCUMENT_CONTEXT* context = active_context()) {
        save_schematic(context, true);
    }
}

void MainWindow::on_action_undo_triggered()
{
    if (auto* editor = active_editor()) {
        editor->undo();
    }
}

void MainWindow::on_action_redo_triggered()
{
    if (auto* editor = active_editor()) {
        editor->redo();
    }
}

void MainWindow::on_action_zoom_in_triggered()
{
    if (auto* canvas = active_canvas()) {
        canvas->zoom_in();
    }
}

void MainWindow::on_action_zoom_out_triggered()
{
    if (auto* canvas = active_canvas()) {
        canvas->zoom_out();
    }
}

void MainWindow::on_action_center_view_triggered()
{
    if (auto* canvas = active_canvas()) {
        canvas->fit_page();
    }
}

void MainWindow::open_symbol_editor()
{
    if (m_symbol_editor == nullptr) {
        m_symbol_editor = new SYMBOL_EDITOR_WINDOW(this);
        m_symbol_editor->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_symbol_editor, &QObject::destroyed, this,
                [this] { m_symbol_editor = nullptr; });
    }
    m_symbol_editor->show();
    m_symbol_editor->raise();
    m_symbol_editor->activateWindow();
}

void MainWindow::update_window_title()
{
    if (!m_project) {
        setWindowTitle(QStringLiteral("SimpleEDA"));
        setWindowModified(false);
        return;
    }
    QString project_name = QString::fromStdString(m_project->name);
    if (project_name.isEmpty()) {
        project_name = tr("未命名项目");
    }
    DOCUMENT_CONTEXT* context = active_context();
    if (context == nullptr) {
        setWindowTitle(tr("%1 - SimpleEDA").arg(project_name));
        setWindowModified(false);
        return;
    }
    setWindowTitle(
        tr("%1 - %2[*] - SimpleEDA").arg(project_name, context->display_name()));
    setWindowModified(context->is_dirty());
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (m_project && m_project_dirty) {
        const auto choice = QMessageBox::warning(
            this, tr("保存项目"), tr("项目结构已修改，是否保存项目？"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel) {
            event->ignore();
            return;
        }
        if (choice == QMessageBox::Save && !save_project()) {
            event->ignore();
            return;
        }
    }
    if (!m_documents->close_all(this)) {
        event->ignore();
        return;
    }
    event->accept();
}

void MainWindow::start_untitled_project()
{
    m_project.emplace();
    m_project->name = tr("未命名项目").toStdString();
    m_sheet_nav_stack.clear();

    eda::core::ProjectNode sheet;
    sheet.id = eda::core::allocate_node_id(*m_project);
    sheet.type = eda::core::ProjectNodeType::Schematic;
    sheet.name = tr("未命名图纸").toStdString();
    sheet.path = "sheets/sheet1.json";
    m_project->roots.push_back(sheet);
    m_project->active_sheet_id = sheet.id;
    m_project_dirty = true;

    m_project_tree_panel->set_project(&*m_project, QString());
    m_documents->create_sheet(sheet.id, QString::fromStdString(sheet.name), QString());
    select_project_node(sheet.id);
}

void MainWindow::new_project()
{
    if (!m_documents->close_all(this)) {
        return;
    }
    if (m_project && m_project_dirty) {
        const auto choice = QMessageBox::warning(
            this, tr("保存项目"), tr("当前项目结构已修改，是否保存？"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel) {
            return;
        }
        if (choice == QMessageBox::Save && !save_project()) {
            return;
        }
    }
    m_project.reset();
    m_project_dirty = false;
    m_project_tree_panel->clear_project();
    start_untitled_project();
}

void MainWindow::open_project()
{
    if (!m_documents->close_all(this)) {
        return;
    }
    if (m_project && m_project_dirty) {
        const auto choice = QMessageBox::warning(
            this, tr("保存项目"), tr("当前项目结构已修改，是否保存？"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel) {
            return;
        }
        if (choice == QMessageBox::Save && !save_project()) {
            return;
        }
    }
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开项目"), QString(), tr("SimpleEDA Project (*.sedaproj);;All Files (*)"));
    if (path.isEmpty()) {
        return;
    }
    eda::core::Project loaded;
    try {
        loaded = eda::core::load_project_json(to_path(path));
    } catch (const std::exception& exception) {
        QMessageBox::critical(this, tr("打开项目失败"), QString::fromUtf8(exception.what()));
        return;
    }
    m_project = std::move(loaded);
    m_project_dirty = false;
    m_project_tree_panel->set_project(&*m_project, project_dir());
    m_sheet_nav_stack.clear();
    if (m_hierarchy_panel != nullptr) {
        m_hierarchy_panel->refresh();
    }
    update_window_title();

    std::uint64_t active_id = m_project->active_sheet_id;
    if (active_id == 0) {
        if (const auto* first = first_schematic(m_project->roots)) {
            active_id = first->id;
        }
    }
    if (active_id != 0) {
        open_sheet_node(active_id);
        select_project_node(active_id);
    }
    m_status_bar->update_status_message(tr("已打开项目：%1").arg(from_path(m_project->file_path)));
}

bool MainWindow::save_project()
{
    if (!m_project) {
        return false;
    }
    if (m_project->file_path.empty()) {
        return save_project_as();
    }
    try {
        eda::core::save_project_json(*m_project, m_project->file_path);
    } catch (const std::exception& exception) {
        QMessageBox::critical(this, tr("保存项目失败"), QString::fromUtf8(exception.what()));
        return false;
    }
    m_project_dirty = false;
    m_project_tree_panel->refresh_project_header();
    update_window_title();
    m_status_bar->update_status_message(
        tr("项目已保存：%1").arg(from_path(m_project->file_path)));
    return true;
}

bool MainWindow::save_project_as()
{
    if (!m_project) {
        return false;
    }
    QString path = QFileDialog::getSaveFileName(
        this, tr("保存项目"), QString(), tr("SimpleEDA Project (*.sedaproj);;All Files (*)"));
    if (path.isEmpty()) {
        return false;
    }
    if (QFileInfo(path).suffix().compare(QStringLiteral("sedaproj"), Qt::CaseInsensitive) != 0) {
        path += QStringLiteral(".sedaproj");
    }
    const QFileInfo info(path);
    QDir dir = info.absoluteDir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        QMessageBox::critical(this, tr("保存项目失败"), tr("无法创建目录：%1").arg(dir.path()));
        return false;
    }
    m_project->file_path = to_path(path);
    m_project_tree_panel->model()->set_project_dir(project_dir());
    m_project_tree_panel->refresh_project_header();
    return save_project();
}

bool MainWindow::close_project()
{
    if (!m_project) {
        return true;
    }
    if (!m_documents->close_all(this)) {
        return false;
    }
    if (m_project_dirty) {
        const auto choice = QMessageBox::warning(
            this, tr("保存项目"), tr("项目结构已修改，是否保存？"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (choice == QMessageBox::Cancel) {
            return false;
        }
        if (choice == QMessageBox::Save && !save_project()) {
            return false;
        }
    }
    m_project.reset();
    m_project_dirty = false;
    m_active_sheet_id = 0;
    m_sheet_nav_stack.clear();
    m_project_tree_panel->clear_project();
    if (m_hierarchy_panel != nullptr) {
        m_hierarchy_panel->refresh();
    }
    update_window_title();
    return true;
}

bool MainWindow::ensure_project_saved()
{
    if (!m_project) {
        return false;
    }
    return m_project->file_path.empty() ? save_project_as() : true;
}

void MainWindow::mark_project_dirty()
{
    if (!m_project) {
        return;
    }
    m_project_dirty = true;
    m_project_tree_panel->refresh_project_header();
}

void MainWindow::on_project_command(PROJECT_TREE_COMMAND command, std::uint64_t node_id)
{
    switch (command) {
    case PROJECT_TREE_COMMAND::Open:
        open_sheet_node(node_id);
        break;
    case PROJECT_TREE_COMMAND::Activate:
        if (DOCUMENT_CONTEXT* context = m_documents->find_by_sheet(node_id)) {
            m_documents->activate(context);
        }
        break;
    case PROJECT_TREE_COMMAND::Close:
        if (DOCUMENT_CONTEXT* context = m_documents->find_by_sheet(node_id)) {
            m_documents->close(context, this);
        }
        break;
    case PROJECT_TREE_COMMAND::Save:
        if (DOCUMENT_CONTEXT* context = m_documents->find_by_sheet(node_id)) {
            save_schematic(context, false);
        }
        break;
    case PROJECT_TREE_COMMAND::SaveAs:
        if (DOCUMENT_CONTEXT* context = m_documents->find_by_sheet(node_id)) {
            save_schematic(context, true);
        }
        break;
    case PROJECT_TREE_COMMAND::NewSchematic:
        new_schematic(node_id);
        break;
    case PROJECT_TREE_COMMAND::NewFolder:
        new_folder(node_id);
        break;
    case PROJECT_TREE_COMMAND::Rename:
        rename_node(node_id);
        break;
    case PROJECT_TREE_COMMAND::RemoveFromProject:
        remove_from_project(node_id, false);
        break;
    case PROJECT_TREE_COMMAND::DeleteFile:
        remove_from_project(node_id, true);
        break;
    case PROJECT_TREE_COMMAND::RevealInExplorer:
        reveal_node(node_id);
        break;
    case PROJECT_TREE_COMMAND::CopyPath:
        copy_node_path(node_id);
        break;
    case PROJECT_TREE_COMMAND::Relocate:
        relocate_sheet(node_id);
        break;
    case PROJECT_TREE_COMMAND::CreateBlank:
        create_blank_sheet(node_id);
        break;
    case PROJECT_TREE_COMMAND::ProjectProperties:
        show_project_properties();
        break;
    case PROJECT_TREE_COMMAND::SaveProject:
        save_project();
        break;
    case PROJECT_TREE_COMMAND::SaveAll:
        if (m_documents->save_all(this) && m_project_dirty) {
            save_project();
        }
        break;
    case PROJECT_TREE_COMMAND::CloseProject:
        close_project();
        break;
    case PROJECT_TREE_COMMAND::Refresh:
        refresh_project_tree();
        break;
    case PROJECT_TREE_COMMAND::ExpandAll:
        m_project_tree_panel->expand_all();
        break;
    case PROJECT_TREE_COMMAND::CollapseAll:
        m_project_tree_panel->collapse_all();
        break;
    }
}

void MainWindow::report_open_warnings(DOCUMENT_CONTEXT* context)
{
    if (context == nullptr || context->open_warnings().isEmpty()) {
        return;
    }
    QStringList warnings = context->open_warnings();
    context->set_open_warnings({});
    constexpr int kMaxShown = 8;
    QString text = tr("图纸 %1 有 %2 处位号/单元问题：")
                       .arg(context->display_name())
                       .arg(warnings.size());
    const int shown = std::min<int>(kMaxShown, static_cast<int>(warnings.size()));
    for (int index = 0; index < shown; ++index) {
        text += QStringLiteral("\n• ") + warnings.at(index);
    }
    if (warnings.size() > shown) {
        text += tr("\n… 另有 %1 处未显示").arg(warnings.size() - shown);
    }
    text += tr("\n\n可在图纸中手动调整位号或单元，或从符号库重新放置。");
    QMessageBox::warning(this, tr("位号一致性告警"), text);
}

void MainWindow::open_sheet_node(std::uint64_t node_id)
{
    if (!m_project) {
        return;
    }
    eda::core::ProjectNode* node = find_node(node_id);
    if (node == nullptr || node->type != eda::core::ProjectNodeType::Schematic) {
        return;
    }
    if (DOCUMENT_CONTEXT* existing = m_documents->find_by_sheet(node_id)) {
        m_documents->activate(existing);
        return;
    }
    const QString absolute = m_project_tree_panel->model()->absolute_path(*node);
    if (absolute.isEmpty()) {
        QMessageBox::warning(this, tr("打开图纸失败"), tr("该节点没有文件路径。"));
        return;
    }
    if (!QFileInfo::exists(absolute)) {
        QMessageBox box(QMessageBox::Warning, tr("文件缺失"),
                        tr("图纸文件不存在：\n%1").arg(absolute), QMessageBox::NoButton, this);
        QAbstractButton* create = box.addButton(tr("创建空白图纸"), QMessageBox::AcceptRole);
        QAbstractButton* relocate = box.addButton(tr("重新定位文件…"), QMessageBox::ActionRole);
        box.addButton(tr("取消"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == create) {
            create_blank_sheet(node_id);
        } else if (box.clickedButton() == relocate) {
            relocate_sheet(node_id);
        }
        return;
    }
    QString error;
    DOCUMENT_CONTEXT* context =
        m_documents->open_sheet(node_id, QString::fromStdString(node->name), absolute, &error);
    if (context == nullptr) {
        QMessageBox::critical(this, tr("打开图纸失败"), error);
        return;
    }
    m_project->active_sheet_id = node_id;
    report_open_warnings(context);
}

void MainWindow::place_sheet_symbol()
{
    if (!m_project || m_active_sheet_id == 0) {
        QMessageBox::information(this, tr("放置图纸符号"),
                                 tr("请先打开一个项目并在其中选中一张图纸。"));
        return;
    }
    if (!active_editor()) {
        return;
    }

    // 收集候选子图纸：项目内所有非当前图纸的 Schematic 节点。
    struct CANDIDATE {
        std::uint64_t id = 0;
        QString label;
        QString name;
        QString path;
    };
    std::vector<CANDIDATE> candidates;
    const std::function<void(const std::vector<eda::core::ProjectNode>&, const QString&)> walk =
        [&](const std::vector<eda::core::ProjectNode>& nodes, const QString& prefix) {
            for (const auto& node : nodes) {
                const QString label = prefix + QString::fromStdString(node.name);
                if (node.type == eda::core::ProjectNodeType::Folder) {
                    walk(node.children, label + QStringLiteral(" / "));
                    continue;
                }
                if (node.id == m_active_sheet_id) {
                    continue;
                }
                candidates.push_back(CANDIDATE{node.id, label,
                                               QString::fromStdString(node.name),
                                               QString::fromStdString(node.path)});
            }
        };
    walk(m_project->roots, QString());

    if (candidates.empty()) {
        QMessageBox::information(this, tr("放置图纸符号"),
                                 tr("项目中没有其它图纸可供引用，请先新建图纸。"));
        return;
    }

    QStringList labels;
    for (const CANDIDATE& candidate : candidates) {
        labels << candidate.label;
    }
    bool accepted = false;
    const QString choice = QInputDialog::getItem(this, tr("放置图纸符号"), tr("引用图纸："),
                                                 labels, 0, false, &accepted);
    if (!accepted || choice.isEmpty()) {
        return;
    }
    const int index = labels.indexOf(choice);
    if (index < 0) {
        return;
    }
    const CANDIDATE& target = candidates[static_cast<std::size_t>(index)];

    // 收集子图纸对外端口：已打开的文档优先，否则从磁盘只读加载。
    std::vector<std::pair<QString, eda::core::PortDirection>> entries;
    eda::core::Document loaded_document;
    const eda::core::Document* document = nullptr;
    if (DOCUMENT_CONTEXT* open_context = m_documents->find_by_sheet(target.id)) {
        document = &open_context->editor().document();
    } else {
        // 项目尚未保存时没有磁盘路径，跳过端口自动收集（符号仍可放置）。
        const QString base_dir = project_dir();
        if (!base_dir.isEmpty() && !target.path.isEmpty()) {
            const QString absolute = base_dir + QStringLiteral("/") + target.path;
            try {
                loaded_document = eda::core::load_json(to_path(absolute));
                document = &loaded_document;
            } catch (const std::exception&) {
                document = nullptr;
            }
        }
    }
    if (document != nullptr) {
        for (const auto& [id, object] : document->objects()) {
            (void)id;
            if (const auto* port = std::get_if<eda::core::Port>(&object.entity)) {
                entries.emplace_back(QString::fromStdString(port->name), port->direction);
            }
        }
    }

    SHEET_SYMBOL_SPEC spec;
    spec.sheet_id = target.id;
    spec.name = target.name;
    spec.sheet_path = target.path;
    spec.entries = std::move(entries);
    m_tools.activate_place_sheet_symbol(spec);
}

void MainWindow::go_back_to_parent_sheet()
{
    if (m_sheet_nav_stack.empty()) {
        m_status_bar->update_status_message(tr("已位于顶层图纸"));
        return;
    }
    const std::uint64_t parent_id = m_sheet_nav_stack.back();
    m_sheet_nav_stack.pop_back();
    open_sheet_node(parent_id);
}

void MainWindow::open_child_sheet(std::uint64_t sheet_id)
{
    if (sheet_id == 0) {
        return;
    }
    if (m_active_sheet_id == sheet_id) {
        return;
    }
    if (m_active_sheet_id != 0) {
        m_sheet_nav_stack.push_back(m_active_sheet_id);
    }
    open_sheet_node(sheet_id);
}

namespace {

// 层次校验用的图纸提供者：已打开文档优先，未打开的按项目路径只读加载并缓存。
class PROJECT_SHEET_PROVIDER : public eda::core::SHEET_PROVIDER {
public:
    PROJECT_SHEET_PROVIDER(eda::core::Project& project, DOCUMENT_MANAGER& documents,
                           const QString& base_dir)
        : m_project(project)
        , m_documents(documents)
        , m_base_dir(base_dir)
    {
        collect_ids(m_project.roots);
    }

    const eda::core::Document* sheet_document(std::uint64_t sheet_id) override
    {
        if (DOCUMENT_CONTEXT* context = m_documents.find_by_sheet(sheet_id)) {
            return &context->editor().document();
        }
        const auto cached = m_cache.find(sheet_id);
        if (cached != m_cache.end()) {
            return &cached->second;
        }
        const eda::core::ProjectNode* node = find_node(m_project, sheet_id);
        if (node == nullptr || node->type != eda::core::ProjectNodeType::Schematic ||
            node->path.empty() || m_base_dir.isEmpty()) {
            return nullptr;
        }
        const QString absolute = m_base_dir + QStringLiteral("/") +
                                 QString::fromStdString(node->path);
        try {
            eda::core::Document document = eda::core::load_json(to_path(absolute));
            return &m_cache.emplace(sheet_id, std::move(document)).first->second;
        } catch (const std::exception&) {
            return nullptr;
        }
    }

    const eda::core::ProjectNode* sheet_node(std::uint64_t sheet_id) const override
    {
        const eda::core::ProjectNode* node = find_node(m_project, sheet_id);
        if (node == nullptr || node->type != eda::core::ProjectNodeType::Schematic) {
            return nullptr;
        }
        return node;
    }

    std::vector<std::uint64_t> sheet_ids() const override { return m_sheet_ids; }

private:
    void collect_ids(const std::vector<eda::core::ProjectNode>& nodes)
    {
        for (const auto& node : nodes) {
            if (node.type == eda::core::ProjectNodeType::Schematic) {
                m_sheet_ids.push_back(node.id);
            } else {
                collect_ids(node.children);
            }
        }
    }

    eda::core::Project& m_project;
    DOCUMENT_MANAGER& m_documents;
    QString m_base_dir;
    std::vector<std::uint64_t> m_sheet_ids;
    std::map<std::uint64_t, eda::core::Document> m_cache;
};

// 顶层图纸 = 未被任何图纸符号引用的图纸；全被引用（存在环）时退回活动图纸。
std::vector<std::uint64_t> hierarchy_roots(PROJECT_SHEET_PROVIDER& provider,
                                           std::uint64_t active_sheet_id)
{
    const std::vector<std::uint64_t> all_sheets = provider.sheet_ids();
    std::set<std::uint64_t> referenced;
    for (const std::uint64_t sheet_id : all_sheets) {
        const eda::core::Document* document = provider.sheet_document(sheet_id);
        if (document == nullptr) {
            continue;
        }
        for (const auto& [object_id, object] : document->objects()) {
            (void)object_id;
            if (const auto* symbol = std::get_if<eda::core::SheetSymbol>(&object.entity)) {
                referenced.insert(symbol->sheet_id);
            }
        }
    }
    std::vector<std::uint64_t> roots;
    for (const std::uint64_t sheet_id : all_sheets) {
        if (referenced.count(sheet_id) == 0) {
            roots.push_back(sheet_id);
        }
    }
    if (roots.empty() && !all_sheets.empty()) {
        roots.push_back(active_sheet_id != 0 ? active_sheet_id : all_sheets.front());
    }
    return roots;
}

} // namespace

void MainWindow::sync_sheet_symbol_entries()
{
    EditorController* editor = active_editor();
    if (!m_project || editor == nullptr) {
        QMessageBox::information(this, tr("同步图纸符号入口"), tr("请先打开项目中的图纸。"));
        return;
    }

    // 目标：选中项中的图纸符号；未选中时对当前图纸全部符号执行。
    const eda::core::Document& document = editor->document();
    std::vector<eda::core::ObjectId> targets;
    for (const eda::core::ObjectId id : editor->selected_top_level_ids()) {
        const eda::core::Object* object = document.find(id);
        if (object != nullptr &&
            std::get_if<eda::core::SheetSymbol>(&object->entity) != nullptr) {
            targets.push_back(id);
        }
    }
    if (targets.empty()) {
        for (const auto& [id, object] : document.objects()) {
            if (std::get_if<eda::core::SheetSymbol>(&object.entity) != nullptr) {
                targets.push_back(id);
            }
        }
    }
    if (targets.empty()) {
        m_status_bar->update_status_message(tr("当前图纸没有可同步的图纸符号"));
        return;
    }

    PROJECT_SHEET_PROVIDER provider(*m_project, *m_documents, project_dir());
    std::size_t added = 0;
    std::size_t removed = 0;
    std::size_t skipped = 0;
    for (const eda::core::ObjectId id : targets) {
        const eda::core::Object* object = editor->document().find(id);
        if (object == nullptr) {
            continue;
        }
        const auto* symbol = std::get_if<eda::core::SheetSymbol>(&object->entity);
        if (symbol == nullptr) {
            continue;
        }
        const eda::core::Document* child = provider.sheet_document(symbol->sheet_id);
        if (child == nullptr) {
            ++skipped;
            continue;
        }
        const eda::core::ENTRY_SYNC_PLAN plan =
            eda::core::plan_entry_sync(*symbol, id, editor->document(), *child);
        if (plan.empty()) {
            continue;
        }
        added += plan.add.size();
        removed += plan.remove.size();
        editor->sync_sheet_entries(id, plan.add, plan.remove);
    }

    QString message = tr("入口同步完成：新增 %1，移除 %2").arg(added).arg(removed);
    if (skipped != 0) {
        message += tr("；%1 个符号的子图纸无法读取").arg(skipped);
    }
    m_status_bar->update_status_message(message);
}

void MainWindow::validate_hierarchy()
{
    if (!m_project) {
        QMessageBox::information(this, tr("校验层次结构"), tr("请先打开一个项目。"));
        return;
    }

    PROJECT_SHEET_PROVIDER provider(*m_project, *m_documents, project_dir());
    const std::vector<eda::core::HIERARCHY_ISSUE> issues =
        eda::core::validate_hierarchy(provider);
    if (issues.empty()) {
        QMessageBox::information(this, tr("校验层次结构"), tr("层次结构检查通过，未发现问题。"));
        m_status_bar->update_status_message(tr("层次结构检查通过"));
        return;
    }

    std::size_t errors = 0;
    QStringList lines;
    constexpr std::size_t kMaxLines = 20;
    for (const auto& issue : issues) {
        if (issue.severity == eda::core::HIERARCHY_SEVERITY::Error) {
            ++errors;
        }
        if (lines.size() >= kMaxLines) {
            continue;
        }
        const eda::core::ProjectNode* node = provider.sheet_node(issue.sheet_id);
        const QString sheet_name =
            node != nullptr ? QString::fromStdString(node->name) : QString::number(issue.sheet_id);
        lines << tr("[%1] %2：%3")
                     .arg(issue.severity == eda::core::HIERARCHY_SEVERITY::Error ? tr("错误")
                                                                                 : tr("警告"))
                     .arg(sheet_name)
                     .arg(QString::fromStdString(issue.message));
    }
    if (issues.size() > kMaxLines) {
        lines << tr("……另有 %1 条问题未显示").arg(issues.size() - kMaxLines);
    }

    QMessageBox box(this);
    box.setWindowTitle(tr("层次结构校验"));
    box.setIcon(errors != 0 ? QMessageBox::Warning : QMessageBox::Information);
    box.setText(tr("共发现 %1 个错误、%2 个警告").arg(errors).arg(issues.size() - errors));
    box.setDetailedText(lines.join(QLatin1Char('\n')));
    box.exec();
    m_status_bar->update_status_message(
        tr("层次结构校验：%1 个错误、%2 个警告").arg(errors).arg(issues.size() - errors));
}

eda::core::HierarchicalNetlist MainWindow::build_hierarchical_netlist()
{
    eda::core::HierarchicalNetlist result;
    if (!m_project || m_documents == nullptr) {
        result.errors.push_back("未打开项目，无法生成层次网表");
        return result;
    }
    PROJECT_SHEET_PROVIDER provider(*m_project, *m_documents, project_dir());
    if (provider.sheet_ids().empty()) {
        result.errors.push_back("项目中没有图纸");
        return result;
    }
    return eda::core::derive_hierarchical_netlist(provider,
                                                  hierarchy_roots(provider, m_active_sheet_id));
}

std::vector<eda::core::HIER_BOM_ROW> MainWindow::build_hierarchical_bom()
{
    if (!m_project || m_documents == nullptr) {
        return {};
    }
    PROJECT_SHEET_PROVIDER provider(*m_project, *m_documents, project_dir());
    if (provider.sheet_ids().empty()) {
        return {};
    }
    return eda::core::derive_hierarchical_bom(provider,
                                              hierarchy_roots(provider, m_active_sheet_id));
}

std::vector<eda::core::HIER_ERC_VIOLATION> MainWindow::build_hierarchical_erc()
{
    if (!m_project || m_documents == nullptr) {
        return {};
    }
    PROJECT_SHEET_PROVIDER provider(*m_project, *m_documents, project_dir());
    if (provider.sheet_ids().empty()) {
        return {};
    }
    return eda::core::run_hierarchical_erc(provider,
                                           hierarchy_roots(provider, m_active_sheet_id));
}

std::vector<HIERARCHY_TREE_ENTRY> MainWindow::build_hierarchy_tree_entries()
{
    std::vector<HIERARCHY_TREE_ENTRY> entries;
    if (!m_project || m_documents == nullptr) {
        return entries;
    }
    PROJECT_SHEET_PROVIDER provider(*m_project, *m_documents, project_dir());
    if (provider.sheet_ids().empty()) {
        return entries;
    }

    const eda::core::SHEET_INSTANCE_TREE tree = eda::core::collect_sheet_instances(
        provider, hierarchy_roots(provider, m_active_sheet_id));
    bool active_marked = false;
    for (const eda::core::SHEET_INSTANCE& instance : tree.instances) {
        HIERARCHY_TREE_ENTRY entry;
        entry.sheet_id = instance.sheet_id;
        entry.instance = QString::fromStdString(instance.instance);
        entry.depth = static_cast<int>(instance.depth);
        entry.missing = instance.document == nullptr;

        const eda::core::ProjectNode* node = provider.sheet_node(instance.sheet_id);
        if (node != nullptr) {
            entry.name = QString::fromStdString(node->name);
            entry.sheet_path = QString::fromStdString(node->path);
        }
        // 子层显示实例名（实例路径最后一段），顶层显示图纸名。
        if (instance.depth > 0) {
            QString path = entry.instance;
            while (path.endsWith(QLatin1Char('/'))) {
                path.chop(1);
            }
            const int slash = path.lastIndexOf(QLatin1Char('/'));
            entry.name = slash >= 0 ? path.mid(slash + 1) : path;
        }
        // 只加粗第一个与活动图纸匹配的实例，避免多实例同名时全部高亮。
        if (!active_marked && instance.sheet_id == m_active_sheet_id) {
            entry.active = true;
            active_marked = true;
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

void MainWindow::open_external_schematic(const QString& path)
{
    if (!m_project) {
        start_untitled_project();
    }
    const QString absolute = QFileInfo(path).absoluteFilePath();
    if (DOCUMENT_CONTEXT* existing = m_documents->find_by_path(absolute)) {
        m_documents->activate(existing);
        return;
    }
    const QString name = QFileInfo(absolute).completeBaseName();

    // 只有位于项目目录内的图纸才作为项目节点管理；项目外文件以独立标签页打开。
    std::uint64_t sheet_id = 0;
    if (m_project && !m_project->file_path.empty()) {
        const std::string relative =
            eda::core::schematic_relative_path(*m_project, to_path(absolute));
        if (!relative.empty()) {
            std::uint64_t existing_id = 0;
            const std::function<void(const std::vector<eda::core::ProjectNode>&)> find_existing =
                [&](const std::vector<eda::core::ProjectNode>& nodes) {
                    for (const auto& node : nodes) {
                        if (node.type == eda::core::ProjectNodeType::Schematic &&
                            node.path == relative) {
                            existing_id = node.id;
                        }
                        find_existing(node.children);
                    }
                };
            find_existing(m_project->roots);
            if (existing_id != 0) {
                sheet_id = existing_id;
            } else {
                eda::core::ProjectNode node;
                node.id = eda::core::allocate_node_id(*m_project);
                node.type = eda::core::ProjectNodeType::Schematic;
                node.name = name.toStdString();
                node.path = relative;
                m_project->roots.push_back(node);
                sheet_id = node.id;
                mark_project_dirty();
                m_project_tree_panel->model()->reload();
            }
        }
    }

    QString error;
    DOCUMENT_CONTEXT* context = m_documents->open_sheet(sheet_id, name, absolute, &error);
    if (context == nullptr) {
        QMessageBox::critical(this, tr("打开图纸失败"), error);
        return;
    }
    if (sheet_id != 0) {
        m_project->active_sheet_id = sheet_id;
        select_project_node(sheet_id);
    }
    report_open_warnings(context);
}

void MainWindow::new_schematic(std::uint64_t parent_id)
{
    if (!m_project) {
        return;
    }
    if (!ensure_project_saved()) {
        return;
    }
    if (eda::core::ProjectNode* parent = parent_id != 0 ? find_node(parent_id) : nullptr) {
        if (parent->type != eda::core::ProjectNodeType::Folder) {
            parent_id = 0;
        }
    } else {
        parent_id = 0;
    }

    QString name = default_sheet_name(parent_id);
    while (true) {
        bool ok = false;
        name = QInputDialog::getText(this, tr("新建原理图"), tr("名称："), QLineEdit::Normal, name,
                                     &ok);
        if (!ok) {
            return;
        }
        name = name.trimmed();
        QString error;
        if (!validate_node_name(name, parent_id, 0, &error)) {
            QMessageBox::warning(this, tr("名称无效"), error);
            continue;
        }
        break;
    }

    const QString relative = folder_relative_dir(parent_id) + QStringLiteral("/") +
                             sanitize_file_name(name) + QStringLiteral(".json");
    const QString absolute = QDir(project_dir()).filePath(relative);
    if (QFileInfo::exists(absolute) || path_used_by_other_sheet(relative.toStdString(), 0)) {
        QMessageBox box(QMessageBox::Warning, tr("文件已存在"),
                        tr("目标文件已存在：\n%1").arg(relative), QMessageBox::NoButton, this);
        QAbstractButton* rename = box.addButton(tr("改名"), QMessageBox::ActionRole);
        QAbstractButton* overwrite = box.addButton(tr("覆盖"), QMessageBox::DestructiveRole);
        box.addButton(tr("取消"), QMessageBox::RejectRole);
        box.setDefaultButton(qobject_cast<QPushButton*>(rename));
        box.exec();
        if (box.clickedButton() == rename) {
            new_schematic(parent_id);
            return;
        }
        if (box.clickedButton() != overwrite) {
            return;
        }
        if (QFileInfo::exists(absolute) &&
            QMessageBox::question(this, tr("覆盖文件"),
                                  tr("原文件内容将被清空，是否继续？\n%1").arg(absolute),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) !=
                QMessageBox::Yes) {
            return;
        }
        QFile::remove(absolute);
    }

    eda::core::ProjectNode node;
    node.id = eda::core::allocate_node_id(*m_project);
    node.type = eda::core::ProjectNodeType::Schematic;
    node.name = name.toStdString();
    node.path = relative.toStdString();
    siblings_of(*m_project, parent_id).push_back(node);

    mark_project_dirty();
    m_project->active_sheet_id = node.id;
    m_project_tree_panel->model()->reload();
    m_documents->create_sheet(node.id, name, absolute);
    select_project_node(node.id);
    m_status_bar->update_status_message(tr("已创建原理图 %1").arg(name));
}

void MainWindow::new_folder(std::uint64_t parent_id)
{
    if (!m_project) {
        return;
    }
    if (eda::core::ProjectNode* parent = parent_id != 0 ? find_node(parent_id) : nullptr) {
        if (parent->type != eda::core::ProjectNodeType::Folder) {
            parent_id = 0;
        }
    } else {
        parent_id = 0;
    }

    QString name = tr("新建文件夹");
    while (true) {
        bool ok = false;
        name = QInputDialog::getText(this, tr("新建文件夹"), tr("名称："), QLineEdit::Normal, name,
                                     &ok);
        if (!ok) {
            return;
        }
        name = name.trimmed();
        QString error;
        if (!validate_node_name(name, parent_id, 0, &error)) {
            QMessageBox::warning(this, tr("名称无效"), error);
            continue;
        }
        break;
    }

    eda::core::ProjectNode node;
    node.id = eda::core::allocate_node_id(*m_project);
    node.type = eda::core::ProjectNodeType::Folder;
    node.name = name.toStdString();
    siblings_of(*m_project, parent_id).push_back(node);

    mark_project_dirty();
    m_project_tree_panel->model()->reload();
    select_project_node(node.id);
    m_status_bar->update_status_message(tr("已创建文件夹 %1").arg(name));
}

void MainWindow::rename_node(std::uint64_t node_id)
{
    if (!m_project || node_id == 0) {
        return;
    }
    eda::core::ProjectNode* node = find_node(node_id);
    if (node == nullptr) {
        return;
    }
    const auto* parent = eda::core::find_parent(*m_project, node_id);
    const std::uint64_t parent_id = parent != nullptr ? parent->id : 0;

    QString name = QString::fromStdString(node->name);
    while (true) {
        bool ok = false;
        name = QInputDialog::getText(this, tr("重命名"), tr("名称："), QLineEdit::Normal, name,
                                     &ok);
        if (!ok) {
            return;
        }
        name = name.trimmed();
        QString error;
        if (!validate_node_name(name, parent_id, node_id, &error)) {
            QMessageBox::warning(this, tr("名称无效"), error);
            continue;
        }
        break;
    }
    node->name = name.toStdString();
    mark_project_dirty();
    m_project_tree_panel->model()->reload();
    if (DOCUMENT_CONTEXT* context = m_documents->find_by_sheet(node_id)) {
        context->set_display_name(name);
    }
    if (active_context() != nullptr && active_context()->sheet_id() == node_id) {
        update_window_title();
    }
    select_project_node(node_id);
}

void MainWindow::remove_from_project(std::uint64_t node_id, bool delete_file)
{
    if (!m_project || node_id == 0) {
        return;
    }
    eda::core::ProjectNode* node = find_node(node_id);
    if (node == nullptr) {
        return;
    }
    if (delete_file && node->type != eda::core::ProjectNodeType::Schematic) {
        return;
    }
    const auto* parent = eda::core::find_parent(*m_project, node_id);
    const std::uint64_t parent_id = parent != nullptr ? parent->id : 0;

    std::vector<std::uint64_t> sheet_ids;
    const std::function<void(const eda::core::ProjectNode&)> collect =
        [&](const eda::core::ProjectNode& current) {
            if (current.type == eda::core::ProjectNodeType::Schematic) {
                sheet_ids.push_back(current.id);
            }
            for (const auto& child : current.children) {
                collect(child);
            }
        };
    collect(*node);

    QString text = delete_file ? tr("确定删除文件并从项目移除“%1”？\n\n文件将被永久删除，无法撤销。")
                                      .arg(QString::fromStdString(node->name))
                                : tr("确定从项目移除“%1”？\n\n不会删除磁盘文件。")
                                      .arg(QString::fromStdString(node->name));
    if (QMessageBox::question(this, delete_file ? tr("删除文件") : tr("从项目移除"), text,
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    std::vector<DOCUMENT_CONTEXT*> contexts;
    for (const std::uint64_t sheet_id : sheet_ids) {
        if (DOCUMENT_CONTEXT* context = m_documents->find_by_sheet(sheet_id)) {
            contexts.push_back(context);
        }
    }
    if (!contexts.empty() && !m_documents->close_many(contexts, this)) {
        return;
    }

    if (delete_file) {
        for (const std::uint64_t sheet_id : sheet_ids) {
            const auto* sheet = find_node(sheet_id);
            if (sheet == nullptr) {
                continue;
            }
            const QString path = m_project_tree_panel->model()->absolute_path(*sheet);
            if (path.isEmpty() || !QFileInfo::exists(path)) {
                continue;
            }
            const QFileInfo info(path);
            if (!info.isWritable() || !QFile::remove(path)) {
                QMessageBox::critical(this, tr("删除文件失败"),
                                      tr("无法删除文件：\n%1").arg(path));
                return;
            }
        }
    }

    if (!eda::core::remove_node(*m_project, node_id)) {
        return;
    }
    mark_project_dirty();
    m_project_tree_panel->model()->reload();
    select_project_node(parent_id);
    m_status_bar->update_status_message(
        delete_file ? tr("已删除文件并更新项目") : tr("已从项目移除节点"));
}

void MainWindow::reveal_node(std::uint64_t node_id)
{
    if (!m_project) {
        return;
    }
    QString path;
    bool select_file = false;
    const eda::core::ProjectNode* node = find_node(node_id);
    if (node != nullptr && node->type == eda::core::ProjectNodeType::Schematic) {
        path = m_project_tree_panel->model()->absolute_path(*node);
        select_file = true;
    } else {
        path = project_dir();
    }
    reveal_in_file_manager(this, path, select_file);
}

void MainWindow::copy_node_path(std::uint64_t node_id)
{
    const eda::core::ProjectNode* node = find_node(node_id);
    if (node == nullptr) {
        return;
    }
    const QString path = m_project_tree_panel->model()->absolute_path(*node);
    if (path.isEmpty()) {
        return;
    }
    QApplication::clipboard()->setText(path);
    m_status_bar->update_status_message(tr("已复制路径：%1").arg(path));
}

void MainWindow::relocate_sheet(std::uint64_t node_id)
{
    eda::core::ProjectNode* node = find_node(node_id);
    if (node == nullptr || node->type != eda::core::ProjectNodeType::Schematic) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this, tr("重新定位图纸"), project_dir(),
                                                      tr("SimpleEDA (*.json);;All Files (*)"));
    if (path.isEmpty()) {
        return;
    }
    try {
        (void)eda::core::load_json(to_path(path));
    } catch (const std::exception& exception) {
        QMessageBox::critical(this, tr("无法使用该文件"),
                              QString::fromUtf8(exception.what()));
        return;
    }
    if (!ensure_project_saved()) {
        return;
    }
    const std::string relative =
        eda::core::schematic_relative_path(*m_project, to_path(QFileInfo(path).absoluteFilePath()));
    if (relative.empty()) {
        QMessageBox::warning(this, tr("路径无效"),
                             tr("图纸必须位于项目目录内。\n项目目录：%1").arg(project_dir()));
        return;
    }
    if (path_used_by_other_sheet(relative, node_id)) {
        QMessageBox::warning(this, tr("路径冲突"),
                             tr("另一张图纸已使用该文件：%1").arg(QString::fromStdString(relative)));
        return;
    }
    node->path = relative;
    mark_project_dirty();
    m_project_tree_panel->model()->reload();
    open_sheet_node(node_id);
}

void MainWindow::create_blank_sheet(std::uint64_t node_id)
{
    eda::core::ProjectNode* node = find_node(node_id);
    if (node == nullptr || node->type != eda::core::ProjectNodeType::Schematic) {
        return;
    }
    const QString path = m_project_tree_panel->model()->absolute_path(*node);
    if (path.isEmpty()) {
        return;
    }
    if (QFileInfo::exists(path)) {
        open_sheet_node(node_id);
        return;
    }
    if (QMessageBox::question(this, tr("创建空白图纸"),
                              tr("将在以下路径创建空白原理图：\n%1").arg(path),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        return;
    }
    QDir dir = QFileInfo(path).absoluteDir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        QMessageBox::critical(this, tr("创建失败"), tr("无法创建目录：%1").arg(dir.path()));
        return;
    }
    try {
        eda::core::save_json(eda::core::Document{}, to_path(path));
    } catch (const std::exception& exception) {
        QMessageBox::critical(this, tr("创建失败"), QString::fromUtf8(exception.what()));
        return;
    }
    m_project_tree_panel->model()->reload();
    open_sheet_node(node_id);
}

void MainWindow::show_project_properties()
{
    if (!m_project) {
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(tr("项目属性"));
    auto* layout = new QFormLayout(&dialog);
    auto* name_edit = new QLineEdit(QString::fromStdString(m_project->name), &dialog);
    layout->addRow(tr("项目名称"), name_edit);
    auto* file_label = new QLabel(
        m_project->file_path.empty() ? tr("（未保存）") : from_path(m_project->file_path), &dialog);
    file_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addRow(tr("项目文件"), file_label);
    auto* dir_label =
        new QLabel(project_dir().isEmpty() ? tr("（未保存）") : project_dir(), &dialog);
    dir_label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addRow(tr("项目目录"), dir_label);
    const eda::core::ProjectCounts counts = eda::core::count_nodes(*m_project);
    layout->addRow(tr("图纸数量"),
                   new QLabel(QString::number(counts.schematics), &dialog));
    layout->addRow(tr("文件夹数量"),
                   new QLabel(QString::number(counts.folders), &dialog));
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const QString name = name_edit->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, tr("名称无效"), tr("项目名称不能为空。"));
        return;
    }
    m_project->name = name.toStdString();
    mark_project_dirty();
    m_project_tree_panel->refresh_project_header();
    update_window_title();
}

void MainWindow::refresh_project_tree()
{
    if (!m_project) {
        return;
    }
    m_project_tree_panel->refresh_files();
    m_status_bar->update_status_message(tr("项目树已刷新"));
}

void MainWindow::select_project_node(std::uint64_t node_id)
{
    if (node_id != 0) {
        m_project_tree_panel->select_node(node_id);
    }
}

bool MainWindow::save_schematic(DOCUMENT_CONTEXT* context, bool save_as)
{
    if (context == nullptr) {
        return false;
    }
    if (m_project && context->sheet_id() != 0 && !ensure_project_saved()) {
        return false;
    }
    EditorController& editor = context->editor();
    QString target = context->absolute_path();
    const bool needs_dialog = save_as || target.isEmpty();
    if (needs_dialog) {
        if (target.isEmpty() && m_project && !project_dir().isEmpty()) {
            target = QDir(project_dir())
                         .filePath(QStringLiteral("sheets/") +
                                   sanitize_file_name(context->display_name()) +
                                   QStringLiteral(".json"));
        }
        QString path = QFileDialog::getSaveFileName(this, tr("保存原理图"), target,
                                                    tr("SimpleEDA (*.json);;All Files (*)"));
        if (path.isEmpty()) {
            return false;
        }
        if (QFileInfo(path).suffix().isEmpty()) {
            path += QStringLiteral(".json");
        }
        if (m_project && context->sheet_id() != 0) {
            const std::string relative =
                eda::core::schematic_relative_path(*m_project, to_path(path));
            if (relative.empty()) {
                QMessageBox::warning(
                    this, tr("路径无效"),
                    tr("图纸必须保存在项目目录内。\n项目目录：%1").arg(project_dir()));
                return false;
            }
            if (path_used_by_other_sheet(relative, context->sheet_id())) {
                QMessageBox::warning(
                    this, tr("路径冲突"),
                    tr("另一张图纸已使用该文件：%1").arg(QString::fromStdString(relative)));
                return false;
            }
        }
        QDir dir = QFileInfo(path).absoluteDir();
        if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
            QMessageBox::critical(this, tr("保存失败"), tr("无法创建目录：%1").arg(dir.path()));
            return false;
        }
        QString error;
        if (!editor.save_file_as(path, &error)) {
            QMessageBox::critical(this, tr("保存失败"), error);
            return false;
        }
        target = path;
    } else {
        QString error;
        if (!editor.save_file(&error)) {
            QMessageBox::critical(this, tr("保存失败"), error);
            return false;
        }
    }
    context->set_absolute_path(target);
    m_documents->refresh_tab(context);
    sync_node_path(context);
    m_project_tree_panel->model()->reload();
    sync_tree_state(context);
    update_window_title();
    return true;
}

void MainWindow::sync_node_path(DOCUMENT_CONTEXT* context)
{
    if (!m_project || context == nullptr || context->sheet_id() == 0) {
        return;
    }
    eda::core::ProjectNode* node = find_node(context->sheet_id());
    if (node == nullptr || context->absolute_path().isEmpty()) {
        return;
    }
    const std::string relative =
        eda::core::schematic_relative_path(*m_project, to_path(context->absolute_path()));
    if (relative.empty() || node->path == relative) {
        return;
    }
    node->path = relative;
    mark_project_dirty();
}

eda::core::ProjectNode* MainWindow::find_node(std::uint64_t node_id)
{
    if (!m_project || node_id == 0) {
        return nullptr;
    }
    return eda::core::find_node(*m_project, node_id);
}

QString MainWindow::project_dir() const
{
    if (!m_project || m_project->file_path.empty()) {
        return {};
    }
    return from_path(m_project->file_path.parent_path());
}

QString MainWindow::folder_relative_dir(std::uint64_t parent_id) const
{
    QStringList components;
    components << QStringLiteral("sheets");
    std::vector<QString> chain;
    std::uint64_t current = parent_id;
    while (current != 0 && m_project) {
        const auto* node = eda::core::find_node(*m_project, current);
        if (node == nullptr) {
            break;
        }
        if (node->type == eda::core::ProjectNodeType::Folder) {
            chain.push_back(sanitize_file_name(QString::fromStdString(node->name)));
        }
        const auto* parent = eda::core::find_parent(*m_project, current);
        current = parent != nullptr ? parent->id : 0;
    }
    for (auto iterator = chain.rbegin(); iterator != chain.rend(); ++iterator) {
        components << *iterator;
    }
    return components.join(QLatin1Char('/'));
}

QString MainWindow::default_sheet_name(std::uint64_t parent_id) const
{
    std::set<QString> names;
    if (m_project) {
        const std::vector<eda::core::ProjectNode>* siblings = &m_project->roots;
        if (parent_id != 0) {
            const auto* parent = eda::core::find_node(*m_project, parent_id);
            if (parent != nullptr) {
                siblings = &parent->children;
            }
        }
        for (const auto& node : *siblings) {
            names.insert(QString::fromStdString(node.name).toLower());
        }
    }
    for (int index = 1;; ++index) {
        const QString candidate = tr("Sheet%1").arg(index);
        if (names.count(candidate.toLower()) == 0) {
            return candidate;
        }
    }
}

bool MainWindow::validate_node_name(const QString& name, std::uint64_t parent_id,
                                    std::uint64_t exclude_id, QString* error) const
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        *error = tr("名称不能为空。");
        return false;
    }
    if (trimmed.size() > 64) {
        *error = tr("名称长度不能超过 64 个字符。");
        return false;
    }
    static const QString invalid = QStringLiteral("\\/:*?\"<>|");
    for (const QChar character : trimmed) {
        if (character.unicode() < 0x20 || invalid.contains(character)) {
            *error = tr("名称包含非法字符：%1").arg(character);
            return false;
        }
    }
    if (!m_project) {
        return true;
    }
    const std::vector<eda::core::ProjectNode>* siblings = &m_project->roots;
    if (parent_id != 0) {
        const auto* parent = eda::core::find_node(*m_project, parent_id);
        if (parent != nullptr) {
            siblings = &parent->children;
        }
    }
    for (const auto& sibling : *siblings) {
        if (sibling.id == exclude_id) {
            continue;
        }
        if (QString::fromStdString(sibling.name).trimmed().compare(trimmed, Qt::CaseInsensitive) ==
            0) {
            *error = tr("同级下已存在同名节点：%1").arg(trimmed);
            return false;
        }
    }
    return true;
}

QString MainWindow::sanitize_file_name(const QString& name)
{
    QString result;
    for (const QChar character : name.trimmed()) {
        if (character.isLetterOrNumber() || character == QLatin1Char('-') ||
            character == QLatin1Char('_')) {
            result += character;
        } else if (character.isSpace()) {
            result += QLatin1Char('_');
        }
    }
    if (result.isEmpty()) {
        result = QStringLiteral("sheet");
    }
    return result;
}

bool MainWindow::path_used_by_other_sheet(const std::string& relative_path,
                                          std::uint64_t exclude_id) const
{
    if (!m_project) {
        return false;
    }
    bool used = false;
    const std::function<void(const std::vector<eda::core::ProjectNode>&)> visit =
        [&](const std::vector<eda::core::ProjectNode>& nodes) {
            for (const auto& node : nodes) {
                if (node.type == eda::core::ProjectNodeType::Schematic &&
                    node.id != exclude_id && node.path == relative_path) {
                    used = true;
                }
                visit(node.children);
            }
        };
    visit(m_project->roots);
    return used;
}
