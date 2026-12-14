#include "tool_manager.h"

#include "component_library.h"
#include "core/symbol_library.h"
#include "interactions/arc_draw_action.h"
#include "interactions/bus_draw_action.h"
#include "interactions/circle_draw_action.h"
#include "interactions/line_draw_action.h"
#include "interactions/net_label_action.h"
#include "interactions/no_connect_action.h"
#include "interactions/place_component_action.h"
#include "interactions/pin_place_action.h"
#include "interactions/point_draw_action.h"
#include "interactions/polyline_draw_action.h"
#include "interactions/port_place_action.h"
#include "interactions/rect_draw_action.h"
#include "interactions/select_action.h"
#include "interactions/sheet_symbol_place_action.h"
#include "interactions/spline_draw_action.h"
#include "interactions/text_draw_action.h"
#include "interactions/wire_draw_action.h"
#include <QAction>
#include <QActionGroup>
#include <QIcon>

ToolController::ToolController(EditorController* editor, QObject* parent)
    : QObject(parent)
    , m_editor(editor)
{
    m_select = new QAction(QIcon(":/icon/select.svg"), tr("Select"), this);
    m_draw_wire = new QAction(QIcon(":/icon/polyline.svg"), tr("Wire"), this);
    m_draw_net_label = new QAction(QIcon(":/icon/netlabel.svg"), tr("NetLabel"), this);
    m_draw_net_label->setToolTip(tr("放置网络标签"));
    m_draw_text = new QAction(QIcon(":/icon/text.svg"), tr("Text"), this);
    m_draw_text->setToolTip(tr("放置装饰文字"));
    m_place_port = new QAction(QIcon(":/icon/port.svg"), tr("Port"), this);
    m_place_port->setToolTip(tr("放置端口（命名所在网络，端口名优先）"));
    m_draw_bus = new QAction(QIcon(":/icon/bus.svg"), tr("Bus"), this);
    m_draw_bus->setToolTip(tr("绘制总线（属性面板命名，如 A[7:0]）"));
    m_draw_bus_entry = new QAction(QIcon(":/icon/bus.svg"), tr("Bus Entry"), this);
    m_draw_bus_entry->setToolTip(tr("绘制总线入口：先选总线侧，再选导线侧"));
    m_no_connect = new QAction(QIcon(":/icon/no_connect.svg"), tr("No Connect"), this);
    m_no_connect->setToolTip(tr("放置空脚标记（X），声明引脚有意不连接"));
    m_orthogonal = new QAction(QIcon(":/icon/orthogonal.svg"), tr("正交"), this);
    m_orthogonal->setCheckable(true);
    m_orthogonal->setToolTip(tr("正交/自由走线切换（O）"));
    m_draw_wire->setToolTip(tr("布线 (W)"));
    m_draw_line = new QAction(QIcon(":/icon/line.svg"), tr("Line"), this);
    m_draw_circle = new QAction(QIcon(":/icon/circle.svg"), tr("Circle"), this);
    m_draw_arc = new QAction(QIcon(":/icon/arc.svg"), tr("Arc"), this);
    m_draw_polyline = new QAction(QIcon(":/icon/polyline.svg"), tr("Polyline"), this);
    m_draw_spline = new QAction(QIcon(":/icon/spline.svg"), tr("Spline"), this);
    m_draw_rectangle = new QAction(QIcon(":/icon/rect.svg"), tr("Rectangle"), this);
    m_draw_point = new QAction(QIcon(":/icon/point.svg"), tr("Point"), this);
    m_place_pin = new QAction(QIcon(":/icon/port.svg"), tr("Pin"), this);
    m_place_pin->setToolTip(tr("放置引脚：按下定端点，拖拽定朝向与长度"));
    // 仅符号编辑器使用，默认隐藏。
    m_place_pin->setVisible(false);
    m_place_pin->setEnabled(false);

    const QList<QAction*> actions = {m_select,        m_draw_wire,     m_draw_net_label,
                                     m_place_pin,     m_draw_line,     m_draw_circle,
                                     m_draw_arc,      m_draw_polyline, m_draw_spline,
                                     m_draw_rectangle, m_draw_point,   m_draw_text,
                                     m_place_port,    m_draw_bus,      m_draw_bus_entry,
                                     m_no_connect};
    auto* group = new QActionGroup(this);
    group->setExclusive(true);
    for (QAction* action : actions) {
        action->setCheckable(true);
        group->addAction(action);
    }

    connect(m_select, &QAction::triggered, this, &ToolController::activate_select);
    connect(m_draw_wire, &QAction::triggered, this, &ToolController::activate_wire);
    connect(m_draw_net_label, &QAction::triggered, this, &ToolController::activate_net_label);
    connect(m_draw_line, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<LINE_DRAW_ACTION>(*this));
    });
    connect(m_draw_circle, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<CIRCLE_DRAW_ACTION>(*this));
    });
    connect(m_draw_arc, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<ARC_DRAW_ACTION>(*this));
    });
    connect(m_draw_polyline, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<POLYLINE_DRAW_ACTION>(*this));
    });
    connect(m_draw_spline, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<SPLINE_DRAW_ACTION>(*this));
    });
    connect(m_draw_rectangle, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<RECT_DRAW_ACTION>(*this));
    });
    connect(m_draw_point, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<POINT_DRAW_ACTION>(*this));
    });
    connect(m_draw_text, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<TEXT_DRAW_ACTION>(*this));
    });
    connect(m_place_port, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<PORT_PLACE_ACTION>(*this));
    });
    connect(m_draw_bus, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<BUS_DRAW_ACTION>(*this));
    });
    connect(m_draw_bus_entry, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<BUS_ENTRY_DRAW_ACTION>(*this));
    });
    connect(m_no_connect, &QAction::triggered, this, [this] {
        set_current_action(std::make_unique<NO_CONNECT_ACTION>(*this));
    });
    connect(m_place_pin, &QAction::triggered, this, &ToolController::activate_pin);

    const auto& templates = component_templates();
    for (int index = 0; index < static_cast<int>(templates.size()); ++index) {
        const COMPONENT_TEMPLATE& item = templates[static_cast<std::size_t>(index)];
        auto* action = new QAction(QIcon(item.icon), item.name, this);
        action->setCheckable(true);
        action->setToolTip(tr("放置%1").arg(item.name));
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, index] { activate_place(index); });
        m_place_actions.append(action);
    }

    connect(m_orthogonal, &QAction::toggled, this, [this](bool checked) {
        notify_status(checked ? tr("正交走线：开") : tr("正交走线：关"));
        refresh();
    });

    activate_select();
}

ToolController::ToolController(EditorController& editor, QObject* parent)
    : ToolController(&editor, parent)
{
}

void ToolController::set_editor(EditorController* editor)
{
    if (m_editor == editor) {
        return;
    }
    // 切换文档前取消当前动作，避免上一文档的半成品预览落到新文档。
    if (m_current_action) {
        m_current_action->on_deactivate();
        m_current_action.reset();
    }
    m_editor = editor;
    if (m_editor != nullptr) {
        activate_select();
    } else {
        refresh();
    }
}

ToolController::~ToolController()
{
    if (m_current_action) {
        m_current_action->on_deactivate();
    }
}

void ToolController::set_current_action(std::unique_ptr<BASE_ACTION> action)
{
    if (m_current_action) {
        m_current_action->on_deactivate();
    }
    m_current_action = std::move(action);
    if (m_current_action) {
        m_current_action->on_activate();
    }
    refresh();
}

void ToolController::activate_select()
{
    m_select->setChecked(true);
    set_current_action(std::make_unique<SELECT_ACTION>(*this));
}

void ToolController::set_symbol_toolset(bool symbol_mode)
{
    if (m_symbol_toolset == symbol_mode) {
        return;
    }
    m_symbol_toolset = symbol_mode;

    // 符号编辑器不画电气语义对象，这些工具直接隐藏。
    const QList<QAction*> hidden = {m_draw_wire,     m_draw_net_label, m_draw_text,
                                    m_place_port,    m_draw_bus,       m_draw_bus_entry,
                                    m_no_connect,    m_orthogonal};
    for (QAction* action : hidden) {
        if (action != nullptr) {
            action->setVisible(!symbol_mode);
            action->setEnabled(!symbol_mode);
        }
    }
    for (QAction* action : m_place_actions) {
        action->setVisible(!symbol_mode);
        action->setEnabled(!symbol_mode);
    }
    // 引脚工具是符号编辑器专属，方向与上面相反。
    m_place_pin->setVisible(symbol_mode);
    m_place_pin->setEnabled(symbol_mode);

    // 当前工具被禁用时回落到选择工具，避免画布仍处于布线状态。
    if (symbol_mode && m_current_action &&
        (m_draw_wire->isChecked() || m_draw_net_label->isChecked() ||
         m_draw_text->isChecked() || m_place_port->isChecked() || m_draw_bus->isChecked() ||
         m_draw_bus_entry->isChecked() || m_no_connect->isChecked())) {
        activate_select();
    }
    if (!symbol_mode && m_place_pin->isChecked()) {
        activate_select();
    }
    refresh();
}

void ToolController::activate_pin()
{
    m_place_pin->setChecked(true);
    set_current_action(std::make_unique<PIN_PLACE_ACTION>(*this));
}

void ToolController::activate_wire()
{
    m_draw_wire->setChecked(true);
    set_current_action(std::make_unique<WIRE_DRAW_ACTION>(*this));
}

void ToolController::activate_net_label()
{
    m_draw_net_label->setChecked(true);
    set_current_action(std::make_unique<NET_LABEL_ACTION>(*this));
}

void ToolController::activate_place(int index)
{
    const auto& templates = component_templates();
    if (index < 0 || index >= static_cast<int>(templates.size())) {
        return;
    }
    if (index < m_place_actions.size()) {
        m_place_actions[index]->setChecked(true);
    }
    set_current_action(std::make_unique<PLACE_COMPONENT_ACTION>(
        *this, templates[static_cast<std::size_t>(index)]));
}

void ToolController::activate_place_section(int index, std::uint32_t section)
{
    const auto& templates = component_templates();
    if (index < 0 || index >= static_cast<int>(templates.size())) {
        return;
    }
    if (index < m_place_actions.size()) {
        m_place_actions[index]->setChecked(true);
    }
    auto action = std::make_unique<PLACE_COMPONENT_ACTION>(
        *this, templates[static_cast<std::size_t>(index)]);
    action->set_target_section(section);
    set_current_action(std::move(action));
}

void ToolController::activate_place_sheet_symbol(const SHEET_SYMBOL_SPEC& spec)
{
    if (m_editor == nullptr || spec.sheet_id == 0) {
        return;
    }
    // 图纸符号不是工具栏常驻工具，放置时统一回到选择工具的选中态显示。
    m_select->setChecked(true);
    set_current_action(std::make_unique<SHEET_SYMBOL_PLACE_ACTION>(*this, spec));
}

void ToolController::activate_place_port_symbol(const eda::core::SymbolDefinition& symbol)
{
    if (m_editor == nullptr) {
        return;
    }
    // 端口符号固定单 section：名称取符号的 value（电源类）或符号名。
    const std::string& source = symbol.value.empty() ? symbol.name : symbol.value;
    const QString name = QString::fromStdString(source);
    m_place_port->setChecked(true);
    set_current_action(
        std::make_unique<PORT_PLACE_ACTION>(*this, name, symbol.port_direction));
}

void ToolController::activate_place_frame_symbol(const eda::core::SymbolDefinition& symbol,
                                                 std::uint64_t sheet_id, const QString& name,
                                                 const QString& sheet_path)
{
    if (m_editor == nullptr || sheet_id == 0) {
        return;
    }
    SHEET_SYMBOL_SPEC spec;
    spec.sheet_id = sheet_id;
    spec.name = name;
    spec.sheet_path = sheet_path;
    for (const auto& entry : symbol.frame_entries) {
        spec.entries.emplace_back(QString::fromStdString(entry.name), entry.direction);
    }
    m_select->setChecked(true);
    set_current_action(std::make_unique<SHEET_SYMBOL_PLACE_ACTION>(*this, spec));
}

void ToolController::place_component_at(int index, const eda::core::Point2& world,
                                        std::optional<std::uint32_t> section)
{
    const auto& templates = component_templates();
    if (index < 0 || index >= static_cast<int>(templates.size())) {
        return;
    }
    if (section.has_value()) {
        activate_place_section(index, *section);
    } else {
        activate_place(index);
    }
    if (auto* action = dynamic_cast<PLACE_COMPONENT_ACTION*>(m_current_action.get())) {
        action->place_at(world);
    }
}

void ToolController::refresh()
{
    emit update_requested();
}

bool ToolController::orthogonal_mode() const
{
    return m_orthogonal != nullptr && m_orthogonal->isChecked();
}

void ToolController::set_snap_settings(const SNAP_SETTINGS& settings)
{
    if (settings.grid_size_mm <= 0.0) {
        m_snap_settings = settings;
        m_snap_settings.grid_size_mm = 1.27;
    } else {
        m_snap_settings = settings;
    }
    emit snap_settings_changed();
    refresh();
}

void ToolController::set_grid_size(double grid_size_mm)
{
    SNAP_SETTINGS settings = m_snap_settings;
    settings.grid_size_mm = grid_size_mm;
    set_snap_settings(settings);
}

void ToolController::notify_status(const QString& message)
{
    emit status_message(message);
}
