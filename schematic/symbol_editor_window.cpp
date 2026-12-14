#include "symbol_editor_window.h"

#include "view/canvas.h"
#include "core/io/symbol_library_json.h"
#include "symbol_property_panel.h"
#include "dialogs/general_property_panel.h"
#include "tool_manager.h"

#include <QAction>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

#include <filesystem>
#include <utility>

namespace {

constexpr int kSymbolRole = Qt::UserRole;
constexpr int kSectionRole = Qt::UserRole + 1;
constexpr int kClassRole = Qt::UserRole + 2;

std::filesystem::path to_path(const QString& path)
{
    return std::filesystem::path(path.toStdWString());
}

QString class_label(eda::core::SymbolClass symbol_class)
{
    switch (symbol_class) {
    case eda::core::SymbolClass::Part:
        return QObject::tr("普通");
    case eda::core::SymbolClass::Power:
        return QObject::tr("电源");
    case eda::core::SymbolClass::Port:
        return QObject::tr("端口");
    case eda::core::SymbolClass::SheetFrame:
        return QObject::tr("图框");
    }
    return QObject::tr("普通");
}

// 新建符号对话框：先选类别，再填 ID/名称；位号前缀只对普通符号有意义。
class NEW_SYMBOL_DIALOG : public QDialog {
public:
    explicit NEW_SYMBOL_DIALOG(QWidget* parent)
        : QDialog(parent)
    {
        setWindowTitle(tr("新建符号"));
        auto* layout = new QFormLayout(this);

        m_class = new QComboBox(this);
        m_class->addItem(tr("普通"), static_cast<int>(eda::core::SymbolClass::Part));
        m_class->addItem(tr("电源"), static_cast<int>(eda::core::SymbolClass::Power));
        m_class->addItem(tr("端口"), static_cast<int>(eda::core::SymbolClass::Port));
        m_class->addItem(tr("图框"), static_cast<int>(eda::core::SymbolClass::SheetFrame));
        layout->addRow(tr("类别"), m_class);

        m_name = new QLineEdit(this);
        layout->addRow(tr("名称"), m_name);

        m_id = new QLineEdit(this);
        m_id->setPlaceholderText(tr("留空则由名称推导"));
        layout->addRow(tr("符号 ID"), m_id);

        m_prefix = new QLineEdit(this);
        m_prefix->setText(QStringLiteral("U"));
        layout->addRow(tr("位号前缀"), m_prefix);

        m_value = new QLineEdit(this);
        layout->addRow(tr("值 / 网络名"), m_value);

        m_category = new QLineEdit(this);
        layout->addRow(tr("分类"), m_category);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                             this);
        layout->addRow(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }

    [[nodiscard]] eda::core::SymbolDefinition definition() const
    {
        eda::core::SymbolDefinition symbol;
        symbol.symbol_class = static_cast<eda::core::SymbolClass>(m_class->currentData().toInt());
        symbol.name = m_name->text().trimmed().toStdString();
        symbol.symbol_id = m_id->text().trimmed().toStdString();
        if (symbol.symbol_id.empty()) {
            symbol.symbol_id = "imported." + symbol.name;
        }
        symbol.reference_prefix = m_prefix->text().trimmed().toStdString();
        if (symbol.reference_prefix.empty()) {
            symbol.reference_prefix = "U";
        }
        symbol.value = m_value->text().trimmed().toStdString();
        symbol.category = m_category->text().trimmed().toStdString();
        symbol.sections = {eda::core::SymbolSection{}};
        return symbol;
    }

private:
    QComboBox* m_class = nullptr;
    QLineEdit* m_name = nullptr;
    QLineEdit* m_id = nullptr;
    QLineEdit* m_prefix = nullptr;
    QLineEdit* m_value = nullptr;
    QLineEdit* m_category = nullptr;
};

} // namespace

SYMBOL_EDITOR_WINDOW::SYMBOL_EDITOR_WINDOW(QWidget* parent)
    : QMainWindow(parent)
{
    build_ui();
    build_menus();
    build_toolbar();

    connect(&m_model, &SYMBOL_EDITOR_MODEL::structure_changed, this,
            &SYMBOL_EDITOR_WINDOW::rebuild_tree);
    connect(&m_model, &SYMBOL_EDITOR_MODEL::dirty_changed, this,
            &SYMBOL_EDITOR_WINDOW::refresh_window_title);

    resize(1280, 800);
    setWindowTitle(tr("符号库编辑器"));
}

SYMBOL_EDITOR_WINDOW::~SYMBOL_EDITOR_WINDOW()
{
    clear_tabs();
}

void SYMBOL_EDITOR_WINDOW::build_ui()
{
    auto* splitter = new QSplitter(Qt::Horizontal, this);

    m_tree = new QTreeWidget(splitter);
    m_tree->setHeaderHidden(true);
    m_tree->setMinimumWidth(220);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            &SYMBOL_EDITOR_WINDOW::on_tree_current_changed);

    m_tabs = new QTabWidget(splitter);
    m_tabs->setDocumentMode(true);
    m_tabs->setTabsClosable(false);

    splitter->addWidget(m_tree);

    auto* body = new QSplitter(Qt::Horizontal, splitter);
    body->addWidget(m_tabs);

    // 右侧属性面板：上层是符号定义（通用 + 类别专属字段），下层是选中图元/引脚的通用属性。
    m_property_tabs = new QTabWidget(body);
    m_properties = new SYMBOL_PROPERTY_PANEL(m_property_tabs);
    m_object_properties = new GENERAL_PROPERTY_PANEL(nullptr, m_property_tabs);
    m_property_tabs->addTab(m_properties, tr("符号"));
    m_property_tabs->addTab(m_object_properties, tr("图元"));
    m_property_tabs->setMinimumWidth(300);

    connect(m_properties, &SYMBOL_PROPERTY_PANEL::edited, this, [this] {
        if (m_tree_symbol < 0) {
            return;
        }
        m_model.set_definition(m_tree_symbol, m_properties->current_definition());
        // 图框入口改动要立刻反映到该符号的所有 section 画布。
        const auto& entries = m_model.definition(m_tree_symbol).frame_entries;
        for (auto& [key, entry] : m_tab_entries) {
            (void)key;
            if (entry.symbol_index == m_tree_symbol && entry.canvas != nullptr) {
                entry.canvas->set_frame_entries(entries);
            }
        }
        rebuild_tree();
    });
    body->addWidget(m_property_tabs);
    body->setStretchFactor(0, 1);
    body->setStretchFactor(1, 0);

    splitter->addWidget(body);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    setCentralWidget(splitter);

    m_status_coordinates = new QLabel(tr("x —  y —"), this);
    statusBar()->addPermanentWidget(m_status_coordinates);
    statusBar()->showMessage(tr("就绪"));
}

void SYMBOL_EDITOR_WINDOW::build_menus()
{
    auto* file_menu = menuBar()->addMenu(tr("&文件"));
    file_menu->addAction(tr("新建符号库"), this, [this] { new_library(); });
    file_menu->addAction(tr("打开符号库…"), this, [this] {
        const QString path =
            QFileDialog::getOpenFileName(this, tr("打开符号库"), QString(),
                                         tr("SimpleEDA Symbol Library (*.sedalib)"));
        if (path.isEmpty()) {
            return;
        }
        QString error;
        if (!open_library(path, &error)) {
            QMessageBox::warning(this, tr("打开失败"), error);
        }
    });
    file_menu->addSeparator();
    file_menu->addAction(tr("保存"), this, [this] {
        QString error;
        if (!save_library(&error) && !error.isEmpty()) {
            QMessageBox::warning(this, tr("保存失败"), error);
        }
    });
    file_menu->addAction(tr("另存为…"), this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, tr("另存为"), m_model.file_path(),
            tr("SimpleEDA Symbol Library (*.sedalib)"));
        if (path.isEmpty()) {
            return;
        }
        QString error;
        if (!save_library_as(path, &error)) {
            QMessageBox::warning(this, tr("保存失败"), error);
        }
    });
    file_menu->addSeparator();
    file_menu->addAction(tr("关闭"), this, &QWidget::close);

    auto* edit_menu = menuBar()->addMenu(tr("&编辑"));
    edit_menu->addAction(tr("撤销"), QKeySequence::Undo, this, [this] {
        if (EditorController* editor = active_editor()) {
            editor->undo();
        }
    });
    edit_menu->addAction(tr("重做"), QKeySequence::Redo, this, [this] {
        if (EditorController* editor = active_editor()) {
            editor->redo();
        }
    });
    edit_menu->addSeparator();
    edit_menu->addAction(tr("删除"), QKeySequence::Delete, this, [this] {
        if (EditorController* editor = active_editor()) {
            editor->delete_selection();
        }
    });

    auto* symbol_menu = menuBar()->addMenu(tr("&符号"));
    symbol_menu->addAction(tr("新建符号…"), this,
                           &SYMBOL_EDITOR_WINDOW::add_symbol_interactive);
    symbol_menu->addAction(tr("重命名符号…"), this,
                           &SYMBOL_EDITOR_WINDOW::rename_symbol_interactive);
    symbol_menu->addAction(tr("新增单元"), this,
                           &SYMBOL_EDITOR_WINDOW::add_section_interactive);
    symbol_menu->addAction(tr("删除单元"), this,
                           &SYMBOL_EDITOR_WINDOW::remove_section_interactive);
    symbol_menu->addAction(tr("删除符号"), this,
                           &SYMBOL_EDITOR_WINDOW::remove_symbol_interactive);

    auto* view_menu = menuBar()->addMenu(tr("&视图"));
    view_menu->addAction(tr("放大"), QKeySequence::ZoomIn, this, [this] {
        if (CANVAS_SHOW* canvas = active_canvas()) {
            canvas->zoom_in();
        }
    });
    view_menu->addAction(tr("缩小"), QKeySequence::ZoomOut, this, [this] {
        if (CANVAS_SHOW* canvas = active_canvas()) {
            canvas->zoom_out();
        }
    });
    view_menu->addAction(tr("适应内容"), this, [this] {
        if (CANVAS_SHOW* canvas = active_canvas()) {
            canvas->fit_content();
        }
    });
}

void SYMBOL_EDITOR_WINDOW::build_toolbar()
{
    m_toolbar = addToolBar(tr("工具"));
    m_toolbar->setMovable(false);
}

void SYMBOL_EDITOR_WINDOW::rebuild_toolbar(ToolController& tools)
{
    m_toolbar->clear();
    const QList<QAction*> actions = {
        tools.select_action(),    tools.line_action(),      tools.rectangle_action(),
        tools.circle_action(),    tools.arc_action(),       tools.polyline_action(),
        tools.spline_action(),    tools.point_action(),     tools.pin_action(),
    };
    for (QAction* action : actions) {
        if (action != nullptr) {
            m_toolbar->addAction(action);
        }
    }
}

void SYMBOL_EDITOR_WINDOW::rebuild_tree()
{
    const int keep_symbol = m_tree_symbol;
    const int keep_section = m_tree_section;
    m_tree->blockSignals(true);
    m_tree->clear();

    const eda::core::SymbolClass classes[] = {
        eda::core::SymbolClass::Part,
        eda::core::SymbolClass::Power,
        eda::core::SymbolClass::Port,
        eda::core::SymbolClass::SheetFrame,
    };

    QTreeWidgetItem* keep_item = nullptr;
    QTreeWidgetItem* first_section_item = nullptr;
    for (const eda::core::SymbolClass symbol_class : classes) {
        const std::vector<int> indices = m_model.symbols_of_class(symbol_class);
        auto* root = new QTreeWidgetItem(m_tree);
        root->setText(0, QStringLiteral("%1 (%2)")
                             .arg(class_label(symbol_class))
                             .arg(indices.size()));
        root->setData(0, kClassRole, static_cast<int>(symbol_class));
        root->setFlags(root->flags() & ~Qt::ItemIsSelectable);

        for (const int symbol_index : indices) {
            const eda::core::SymbolDefinition& definition = m_model.definition(symbol_index);
            auto* symbol_item = new QTreeWidgetItem(root);
            symbol_item->setText(0, QString::fromStdString(definition.name));
            symbol_item->setToolTip(0, QString::fromStdString(definition.symbol_id));
            symbol_item->setData(0, kSymbolRole, symbol_index);
            symbol_item->setData(0, kSectionRole, -1);

            for (int section_index = 0; section_index < m_model.section_count(symbol_index);
                 ++section_index) {
                auto* section_item = new QTreeWidgetItem(symbol_item);
                QString name = m_model.section_name(symbol_index, section_index);
                if (name.isEmpty()) {
                    name = tr("单元");
                }
                section_item->setText(0, name);
                section_item->setData(0, kSymbolRole, symbol_index);
                section_item->setData(0, kSectionRole, section_index);
                if (first_section_item == nullptr) {
                    first_section_item = section_item;
                }
                if (symbol_index == keep_symbol && section_index == keep_section) {
                    keep_item = section_item;
                }
            }
            root->setExpanded(true);
        }
    }
    m_tree->blockSignals(false);

    QTreeWidgetItem* target = keep_item != nullptr ? keep_item : first_section_item;
    if (target != nullptr) {
        m_tree->setCurrentItem(target);
    } else {
        m_tree_symbol = -1;
        m_tree_section = -1;
        clear_tabs();
    }
}

void SYMBOL_EDITOR_WINDOW::on_tree_current_changed(QTreeWidgetItem* current,
                                                   QTreeWidgetItem* previous)
{
    (void)previous;
    if (current == nullptr) {
        return;
    }
    const int symbol_index = current->data(0, kSymbolRole).toInt();
    const int section_index = current->data(0, kSectionRole).toInt();
    if (symbol_index < 0) {
        return;
    }
    show_section(symbol_index, section_index < 0 ? 0 : section_index);
}

SYMBOL_EDITOR_WINDOW::TabEntry* SYMBOL_EDITOR_WINDOW::find_tab(int symbol_index,
                                                              int section_index)
{
    const auto iterator = m_tab_entries.find({symbol_index, section_index});
    return iterator == m_tab_entries.end() ? nullptr : &iterator->second;
}

void SYMBOL_EDITOR_WINDOW::show_section(int symbol_index, int section_index)
{
    if (symbol_index < 0 || section_index < 0 || symbol_index >= m_model.symbol_count() ||
        section_index >= m_model.section_count(symbol_index)) {
        return;
    }

    TabEntry* entry = find_tab(symbol_index, section_index);
    if (entry == nullptr) {
        EditorController& editor = m_model.section_editor(symbol_index, section_index);
        auto* tools = new ToolController(editor, this);
        tools->set_symbol_toolset(true);
        switch (m_model.definition(symbol_index).symbol_class) {
        case eda::core::SymbolClass::Part:
            tools->set_symbol_pin_limit(0);
            break;
        case eda::core::SymbolClass::Power:
        case eda::core::SymbolClass::Port:
            tools->set_symbol_pin_limit(1);
            break;
        case eda::core::SymbolClass::SheetFrame:
            tools->set_symbol_pin_limit(-1);
            break;
        }
        auto* canvas = new CANVAS_SHOW(editor, *tools, m_tabs);
        canvas->set_canvas_mode(CanvasMode::Symbol);
        connect(canvas, &CANVAS_SHOW::coordinates_changed, this,
                &SYMBOL_EDITOR_WINDOW::update_status_coordinates);

        QString label = m_model.section_name(symbol_index, section_index);
        if (label.isEmpty()) {
            label = QString::fromStdString(m_model.definition(symbol_index).name);
        }
        m_tabs->addTab(canvas, label);

        TabEntry created;
        created.symbol_index = symbol_index;
        created.section_index = section_index;
        created.canvas = canvas;
        created.tools = tools;
        entry = &m_tab_entries.emplace(std::make_pair(symbol_index, section_index), created)
                     .first->second;
    }

    m_tree_symbol = symbol_index;
    m_tree_section = section_index;
    m_tabs->setCurrentWidget(entry->canvas);
    rebuild_toolbar(*entry->tools);
    if (m_properties != nullptr) {
        m_properties->show_definition(m_model.definition(symbol_index));
    }
    if (m_object_properties != nullptr) {
        m_object_properties->bind_editor(entry->tools->editor_ptr());
    }
    entry->canvas->set_frame_entries(m_model.definition(symbol_index).frame_entries);
    entry->canvas->fit_content();
    statusBar()->showMessage(tr("%1 · %2")
                                 .arg(QString::fromStdString(
                                     m_model.definition(symbol_index).name))
                                 .arg(m_model.section_name(symbol_index, section_index)));
}

void SYMBOL_EDITOR_WINDOW::clear_tabs()
{
    for (auto& [key, entry] : m_tab_entries) {
        (void)key;
        m_tabs->removeTab(m_tabs->indexOf(entry.canvas));
        delete entry.canvas;
        delete entry.tools;
    }
    m_tab_entries.clear();
}

EditorController* SYMBOL_EDITOR_WINDOW::active_editor()
{
    TabEntry* entry = find_tab(m_tree_symbol, m_tree_section);
    if (entry == nullptr) {
        return nullptr;
    }
    return entry->tools->editor_ptr();
}

CANVAS_SHOW* SYMBOL_EDITOR_WINDOW::active_canvas()
{
    TabEntry* entry = find_tab(m_tree_symbol, m_tree_section);
    return entry == nullptr ? nullptr : entry->canvas;
}

bool SYMBOL_EDITOR_WINDOW::current_section(int* symbol_index, int* section_index) const
{
    if (m_tree_symbol < 0 || m_tree_section < 0) {
        return false;
    }
    if (symbol_index != nullptr) {
        *symbol_index = m_tree_symbol;
    }
    if (section_index != nullptr) {
        *section_index = m_tree_section;
    }
    return true;
}

void SYMBOL_EDITOR_WINDOW::update_status_coordinates(double x_mm, double y_mm)
{
    m_status_coordinates->setText(
        QStringLiteral("x %1  y %2").arg(x_mm, 0, 'f', 2).arg(y_mm, 0, 'f', 2));
}

void SYMBOL_EDITOR_WINDOW::new_library()
{
    if (m_model.is_dirty()) {
        const auto answer = QMessageBox::question(
            this, tr("新建符号库"), tr("当前符号库有未保存的修改，是否继续？"),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (answer == QMessageBox::Cancel) {
            return;
        }
        if (answer == QMessageBox::Save) {
            QString error;
            if (!save_library(&error)) {
                QMessageBox::warning(this, tr("保存失败"), error);
                return;
            }
        }
    }
    clear_tabs();
    m_model.set_file_path(QString());
    m_model.load_library({});
    refresh_window_title();
    emit library_changed();
}

bool SYMBOL_EDITOR_WINDOW::open_library(const QString& path, QString* error)
{
    try {
        const eda::core::SymbolLibrary library =
            eda::core::load_symbol_library_json(to_path(path));
        clear_tabs();
        m_model.load_library(library);
        m_model.set_file_path(path);
        refresh_window_title();
        emit library_changed();
        return true;
    } catch (const std::exception& exception) {
        if (error != nullptr) {
            *error = QString::fromUtf8(exception.what());
        }
        return false;
    }
}

bool SYMBOL_EDITOR_WINDOW::save_library(QString* error)
{
    if (m_model.file_path().isEmpty()) {
        if (error != nullptr) {
            *error = tr("尚未指定保存路径，请使用“另存为”。");
        }
        return false;
    }
    return save_library_as(m_model.file_path(), error);
}

bool SYMBOL_EDITOR_WINDOW::save_library_as(const QString& path, QString* error)
{
    try {
        eda::core::save_symbol_library_json(m_model.to_library(), to_path(path));
        m_model.set_file_path(path);
        m_model.mark_saved();
        refresh_window_title();
        emit library_changed();
        return true;
    } catch (const std::exception& exception) {
        if (error != nullptr) {
            *error = QString::fromUtf8(exception.what());
        }
        return false;
    }
}

void SYMBOL_EDITOR_WINDOW::add_symbol_interactive()
{
    NEW_SYMBOL_DIALOG dialog(this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    eda::core::SymbolDefinition definition = dialog.definition();
    if (definition.name.empty()) {
        QMessageBox::information(this, tr("新建符号"), tr("名称为必填项。"));
        return;
    }
    const int index = m_model.add_symbol(std::move(definition));
    rebuild_tree();
    show_section(index, 0);
}

void SYMBOL_EDITOR_WINDOW::rename_symbol_interactive()
{
    if (m_tree_symbol < 0) {
        return;
    }
    bool accepted = false;
    const QString current = QString::fromStdString(m_model.definition(m_tree_symbol).name);
    const QString name =
        QInputDialog::getText(this, tr("重命名符号"), tr("名称"), QLineEdit::Normal, current,
                              &accepted)
            .trimmed();
    if (!accepted || name.isEmpty()) {
        return;
    }
    eda::core::SymbolDefinition definition = m_model.definition(m_tree_symbol);
    definition.name = name.toStdString();
    m_model.set_definition(m_tree_symbol, std::move(definition));
    rebuild_tree();
}

void SYMBOL_EDITOR_WINDOW::add_section_interactive()
{
    if (m_tree_symbol < 0) {
        return;
    }
    if (m_model.definition(m_tree_symbol).symbol_class != eda::core::SymbolClass::Part) {
        QMessageBox::information(this, tr("新增单元"),
                                 tr("只有普通符号支持多单元。"));
        return;
    }
    m_model.add_section(m_tree_symbol, m_tree_section);
    rebuild_tree();
    show_section(m_tree_symbol, m_model.section_count(m_tree_symbol) - 1);
}

void SYMBOL_EDITOR_WINDOW::remove_section_interactive()
{
    if (m_tree_symbol < 0) {
        return;
    }
    if (m_model.section_count(m_tree_symbol) <= 1) {
        QMessageBox::information(this, tr("删除单元"),
                                 tr("每个符号至少保留一个单元。"));
        return;
    }
    const auto answer = QMessageBox::question(this, tr("删除单元"),
                                              tr("确定删除当前单元？此操作不可撤销。"));
    if (answer != QMessageBox::Yes) {
        return;
    }
    // 异质符号删掉中间单元会让后续单元的编号前移，提示用户检查引脚与入口。
    const eda::core::SymbolDefinition& definition = m_model.definition(m_tree_symbol);
    if (definition.unit_kind == eda::core::UnitKind::Heterogeneous &&
        m_tree_section + 1 < m_model.section_count(m_tree_symbol)) {
        QMessageBox::information(this, tr("删除单元"),
                                 tr("该符号为异质多单元：删除后后续单元编号会前移，"
                                    "请检查引脚与位号后缀。"));
    }
    if (m_model.remove_section(m_tree_symbol, m_tree_section)) {
        m_tree_section = 0;
        rebuild_tree();
    }
}

void SYMBOL_EDITOR_WINDOW::remove_symbol_interactive()
{
    if (m_tree_symbol < 0) {
        return;
    }
    const QString name = QString::fromStdString(m_model.definition(m_tree_symbol).name);
    const auto answer =
        QMessageBox::question(this, tr("删除符号"), tr("确定删除符号“%1”？").arg(name));
    if (answer != QMessageBox::Yes) {
        return;
    }
    const int removed = m_tree_symbol;
    m_tree_symbol = -1;
    m_tree_section = -1;
    m_model.remove_symbol(removed);
    rebuild_tree();
}

void SYMBOL_EDITOR_WINDOW::refresh_window_title()
{
    const QString name =
        m_model.file_path().isEmpty() ? tr("未命名符号库")
                                      : QFileInfo(m_model.file_path()).fileName();
    setWindowTitle(tr("%1%2 — 符号库编辑器")
                       .arg(name, m_model.is_dirty() ? QStringLiteral("*") : QString()));
}

void SYMBOL_EDITOR_WINDOW::closeEvent(QCloseEvent* event)
{
    if (!m_model.is_dirty()) {
        clear_tabs();
        event->accept();
        return;
    }
    const auto answer = QMessageBox::question(
        this, tr("关闭符号库"), tr("符号库有未保存的修改，是否保存？"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (answer == QMessageBox::Cancel) {
        event->ignore();
        return;
    }
    if (answer == QMessageBox::Save) {
        QString error;
        if (!save_library(&error)) {
            QMessageBox::warning(this, tr("保存失败"), error);
            event->ignore();
            return;
        }
    }
    clear_tabs();
    event->accept();
}