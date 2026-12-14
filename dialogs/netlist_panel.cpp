#include "netlist_panel.h"

#include "../common/config/general_property.h"
#include "../common/settings/eda_json_settings.h"
#include "core/bom.h"
#include "core/connectivity.h"
#include "core/drc.h"
#include "core/erc.h"
#include "editor_controller.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>
#include <map>

namespace {

struct RESULT_ROW {
    bool error = false;
    QString message;
    QString rule;
    QList<qulonglong> objects;
};

// 统一的 ERC/DRC 结果对话框：单击带对象的结果行时触发定位并关闭对话框。
void show_result_dialog(QWidget* parent, const QString& title,
                        const std::vector<RESULT_ROW>& rows,
                        const std::function<void(const QList<qulonglong>&)>& activate)
{
    if (rows.empty()) {
        QMessageBox::information(parent, title, QObject::tr("未发现问题。"));
        return;
    }

    int errors = 0;
    int warnings = 0;
    for (const RESULT_ROW& row : rows) {
        if (row.error) {
            ++errors;
        } else {
            ++warnings;
        }
    }

    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.resize(640, 360);
    auto* layout = new QVBoxLayout(&dialog);
    auto* summary = new QLabel(
        QObject::tr("共 %1 个错误、%2 个警告；单击结果行可定位到对应对象。")
            .arg(errors)
            .arg(warnings),
        &dialog);
    summary->setWordWrap(true);
    layout->addWidget(summary);

    auto* tree = new QTreeWidget(&dialog);
    tree->setColumnCount(2);
    tree->setHeaderLabels({QObject::tr("级别"), QObject::tr("描述")});
    tree->setRootIsDecorated(false);
    tree->setAlternatingRowColors(true);
    std::map<QTreeWidgetItem*, QList<qulonglong>> objects_by_item;
    for (const RESULT_ROW& row : rows) {
        auto* item = new QTreeWidgetItem(tree);
        item->setText(0, row.error ? QObject::tr("错误") : QObject::tr("警告"));
        item->setText(1, row.message);
        item->setToolTip(1, row.rule);
        if (!row.objects.isEmpty()) {
            item->setToolTip(0, QObject::tr("单击定位"));
            objects_by_item.emplace(item, row.objects);
        }
    }
    tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    layout->addWidget(tree, 1);

    QObject::connect(tree, &QTreeWidget::itemClicked, &dialog,
                     [&objects_by_item, &activate, &dialog](QTreeWidgetItem* item, int) {
                         const auto iterator = objects_by_item.find(item);
                         if (iterator == objects_by_item.end() ||
                             iterator->second.isEmpty()) {
                             return;
                         }
                         activate(iterator->second);
                         dialog.accept();
                     });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.exec();
}

QList<qulonglong> object_ids(const std::vector<eda::core::ObjectId>& ids)
{
    QList<qulonglong> result;
    result.reserve(static_cast<int>(ids.size()));
    for (const auto id : ids) {
        result.append(id.value);
    }
    return result;
}

} // namespace

NETLIST_PANEL::NETLIST_PANEL(EditorController& editor, QWidget* parent)
    : NETLIST_PANEL(&editor, parent)
{
}

NETLIST_PANEL::NETLIST_PANEL(EditorController* editor, QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    m_summary = new QLabel(this);
    m_summary->setWordWrap(true);
    layout->addWidget(m_summary);

    // 范围切换：当前图纸 / 整个项目（层次打平）。
    auto* scope_row = new QHBoxLayout;
    scope_row->addWidget(new QLabel(tr("范围："), this));
    m_scope = new QComboBox(this);
    m_scope->addItem(tr("当前图纸"));
    m_scope->addItem(tr("整个项目（层次）"));
    scope_row->addWidget(m_scope, 1);
    layout->addLayout(scope_row);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels({tr("网络"), tr("连接")});
    m_tree->header()->setStretchLastSection(true);
    m_tree->setColumnWidth(0, 130);
    m_tree->setAlternatingRowColors(true);
    layout->addWidget(m_tree, 1);

    auto* buttons = new QHBoxLayout;
    auto* refresh_button = new QPushButton(tr("刷新"), this);
    auto* export_button = new QPushButton(tr("导出 CSV…"), this);
    auto* bom_button = new QPushButton(tr("导出 BOM…"), this);
    auto* erc_button = new QPushButton(tr("ERC 检查…"), this);
    auto* drc_button = new QPushButton(tr("DRC 检查…"), this);
    buttons->addWidget(refresh_button);
    buttons->addWidget(export_button);
    buttons->addWidget(bom_button);
    buttons->addWidget(erc_button);
    buttons->addWidget(drc_button);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    connect(refresh_button, &QPushButton::clicked, this, &NETLIST_PANEL::refresh);
    connect(export_button, &QPushButton::clicked, this, &NETLIST_PANEL::export_csv);
    connect(bom_button, &QPushButton::clicked, this, &NETLIST_PANEL::export_bom);
    connect(erc_button, &QPushButton::clicked, this, &NETLIST_PANEL::show_erc);
    connect(drc_button, &QPushButton::clicked, this, &NETLIST_PANEL::show_drc);
    connect(m_scope, &QComboBox::currentIndexChanged, this, &NETLIST_PANEL::refresh);

    bind_editor(editor);
}

void NETLIST_PANEL::set_project_source(PROJECT_SOURCE source)
{
    m_project_source = std::move(source);
    // 项目打开/关闭后入口可用性可能变化，默认回到单图纸范围。
    if (m_scope != nullptr) {
        m_scope->setCurrentIndex(0);
    }
    refresh();
}

bool NETLIST_PANEL::project_scope() const
{
    return m_scope != nullptr && m_scope->currentIndex() == 1;
}

void NETLIST_PANEL::bind_editor(EditorController* editor)
{
    if (m_editor == editor) {
        refresh();
        return;
    }
    disconnect(m_document_connection);
    m_document_connection = {};
    m_editor = editor;
    if (m_editor != nullptr) {
        m_document_connection =
            connect(m_editor, &EditorController::document_changed, this, &NETLIST_PANEL::refresh);
    }
    refresh();
}

QString NETLIST_PANEL::pin_label(eda::core::ObjectId id) const
{
    if (m_editor == nullptr) {
        return QStringLiteral("?");
    }
    const auto* object = m_editor->document().find(id);
    if (object == nullptr) {
        return QStringLiteral("?");
    }
    const auto* pin = std::get_if<eda::core::Pin>(&object->entity);
    if (pin == nullptr) {
        return QStringLiteral("?");
    }
    QString reference = QStringLiteral("?");
    if (const auto* parent = m_editor->document().find(pin->parent_id)) {
        if (const auto* component = std::get_if<eda::core::Component>(&parent->entity)) {
            reference = QString::fromStdString(eda::core::reference_label(*component));
        }
    }
    QString label = reference;
    if (!pin->number.empty()) {
        label += QLatin1Char('.') + QString::fromStdString(pin->number);
    }
    if (!pin->name.empty()) {
        label += QStringLiteral(" (") + QString::fromStdString(pin->name) + QLatin1Char(')');
    }
    return label;
}

void NETLIST_PANEL::refresh()
{
    m_tree->clear();
    if (project_scope()) {
        refresh_hierarchy();
        return;
    }
    if (m_editor == nullptr) {
        m_summary->clear();
        return;
    }
    const eda::core::Netlist netlist = eda::core::derive_netlist(m_editor->document());

    int pin_count = 0;
    int single_pin_nets = 0;
    for (const auto& net : netlist.nets) {
        pin_count += static_cast<int>(net.pins.size());
        if (net.pins.size() == 1) {
            ++single_pin_nets;
        }

        auto* item = new QTreeWidgetItem(m_tree);
        item->setText(0, QString::fromStdString(net.name));
        item->setText(1, tr("%1 引脚 · %2 导线 · %3 连接点")
                             .arg(static_cast<int>(net.pins.size()))
                             .arg(static_cast<int>(net.wires.size()))
                             .arg(static_cast<int>(net.junctions.size())));
        for (const auto id : net.pins) {
            auto* child = new QTreeWidgetItem(item);
            child->setText(0, pin_label(id));
            child->setText(1, tr("引脚"));
        }
        for (const auto& text : net.label_texts) {
            auto* child = new QTreeWidgetItem(item);
            child->setText(0, QString::fromStdString(text));
            child->setText(1, tr("网络标签"));
        }
        for (const auto& text : net.port_texts) {
            auto* child = new QTreeWidgetItem(item);
            child->setText(0, QString::fromStdString(text));
            child->setText(1, tr("端口"));
        }
    }
    // 总线成员只按 Bus Entry 的真实连接标记，不再凭同名网络是否存在推断。
    for (const auto& bus : netlist.buses) {
        auto* item = new QTreeWidgetItem(m_tree);
        item->setText(0, bus.name.empty() ? tr("Bus %1").arg(bus.id.value)
                                          : QString::fromStdString(bus.name));
        item->setText(1, tr("总线 · %1 成员 · %2 入口")
                             .arg(bus.members.size())
                             .arg(bus.entries.size()));
        for (const auto& member : bus.members) {
            auto* child = new QTreeWidgetItem(item);
            child->setText(0, QString::fromStdString(member));
            const bool connected = std::find(bus.connected_members.begin(),
                                             bus.connected_members.end(), member) !=
                                   bus.connected_members.end();
            child->setText(1, connected ? tr("已通过 Bus Entry 连接") : tr("未连接 Bus Entry"));
        }
    }
    m_tree->expandAll();

    m_summary->setText(tr("共 %1 个网络、%2 个引脚；%3 个单点网络（可能未连接）%4%5")
                           .arg(netlist.nets.size())
                           .arg(pin_count)
                           .arg(single_pin_nets)
                           .arg(netlist.label_conflicts.empty()
                                    ? QString()
                                    : tr("；%1 处标签冲突")
                                          .arg(netlist.label_conflicts.size()))
                           .arg(netlist.bus_errors.empty()
                                    ? QString()
                                    : tr("；%1 处总线入口错误").arg(netlist.bus_errors.size())));
}

void NETLIST_PANEL::refresh_hierarchy()
{
    if (!m_project_source.netlist) {
        m_summary->setText(tr("项目层次网表不可用：请先打开一个项目。"));
        return;
    }
    const eda::core::HierarchicalNetlist netlist = m_project_source.netlist();
    if (!netlist.errors.empty() && netlist.nets.empty()) {
        m_summary->setText(tr("层次网表生成失败：%1")
                               .arg(QString::fromStdString(netlist.errors.front())));
        return;
    }

    std::size_t pin_count = 0;
    for (const eda::core::HIER_NET& net : netlist.nets) {
        pin_count += net.pins.size();
        auto* item = new QTreeWidgetItem(m_tree);
        item->setText(0, QString::fromStdString(net.name));
        item->setText(1, tr("%1 引脚 · %2 导线 · %3 连接点")
                             .arg(static_cast<int>(net.pins.size()))
                             .arg(static_cast<int>(net.wires))
                             .arg(static_cast<int>(net.junctions)));
        for (const eda::core::HIER_PIN& pin : net.pins) {
            auto* child = new QTreeWidgetItem(item);
            child->setText(0, QString::fromStdString(pin.label()));
            child->setText(1, tr("引脚"));
        }
        for (const std::string& port : net.ports) {
            auto* child = new QTreeWidgetItem(item);
            child->setText(0, QString::fromStdString(port));
            child->setText(1, tr("端口"));
        }
        for (const std::string& alias : net.aliases) {
            auto* child = new QTreeWidgetItem(item);
            child->setText(0, QString::fromStdString(alias));
            child->setText(1, tr("别名"));
        }
    }
    m_tree->expandAll();

    m_summary->setText(tr("项目层次网表：%1 个图纸实例、%2 个网络、%3 个引脚%4")
                           .arg(static_cast<int>(netlist.instances))
                           .arg(static_cast<int>(netlist.nets.size()))
                           .arg(static_cast<int>(pin_count))
                           .arg(netlist.errors.empty()
                                    ? QString()
                                    : tr("；%1 处层次问题")
                                          .arg(static_cast<int>(netlist.errors.size()))));
}

void NETLIST_PANEL::export_csv()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("导出网表"), QString(),
                                                      tr("CSV 文件 (*.csv);;文本文件 (*.txt)"));
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_summary->setText(tr("导出失败：无法写入 %1").arg(path));
        return;
    }
    QString csv = QString(QChar(0xFEFF)) +
                  QStringLiteral("Network,Pins,Wires,Junctions,Labels\n");
    if (project_scope()) {
        // 项目范围导出打平网表：引脚带实例路径，附端口与别名。
        if (!m_project_source.netlist) {
            m_summary->setText(tr("导出失败：项目层次网表不可用"));
            return;
        }
        const eda::core::HierarchicalNetlist netlist = m_project_source.netlist();
        csv = QString(QChar(0xFEFF)) +
              QStringLiteral("Network,Pins,Ports,Aliases,Wires,Junctions\n");
        for (const eda::core::HIER_NET& net : netlist.nets) {
            QStringList pins;
            for (const eda::core::HIER_PIN& pin : net.pins) {
                pins << QString::fromStdString(pin.label());
            }
            QStringList ports;
            for (const std::string& port : net.ports) {
                ports << QString::fromStdString(port);
            }
            QStringList aliases;
            for (const std::string& alias : net.aliases) {
                aliases << QString::fromStdString(alias);
            }
            csv += QStringLiteral("\"%1\",\"%2\",\"%3\",\"%4\",%5,%6\n")
                       .arg(QString::fromStdString(net.name), pins.join(QStringLiteral("; ")),
                            ports.join(QStringLiteral("; ")),
                            aliases.join(QStringLiteral("; ")))
                       .arg(static_cast<int>(net.wires))
                       .arg(static_cast<int>(net.junctions));
        }
        const QByteArray bytes = csv.toUtf8();
        if (file.write(bytes) != bytes.size()) {
            m_summary->setText(tr("导出失败：写入不完整"));
            return;
        }
        file.close();
        m_summary->setText(tr("已导出项目层次网表 %1 个网络到 %2")
                               .arg(static_cast<int>(netlist.nets.size()))
                               .arg(path));
        return;
    }
    const eda::core::Netlist netlist = eda::core::derive_netlist(m_editor->document());
    for (const auto& net : netlist.nets) {
        QStringList pins;
        for (const auto id : net.pins) {
            pins << pin_label(id);
        }
        QStringList labels;
        for (const auto& text : net.label_texts) {
            labels << QString::fromStdString(text);
        }
        csv += QStringLiteral("\"%1\",\"%2\",%3,%4,\"%5\"\n")
                   .arg(QString::fromStdString(net.name), pins.join(QStringLiteral("; ")))
                   .arg(static_cast<int>(net.wires.size()))
                   .arg(static_cast<int>(net.junctions.size()))
                   .arg(labels.join(QStringLiteral("; ")));
    }
    const QByteArray bytes = csv.toUtf8();
    if (file.write(bytes) != bytes.size()) {
        m_summary->setText(tr("导出失败：写入不完整"));
        return;
    }
    file.close();
    m_summary->setText(tr("已导出 %1 个网络到 %2")
                           .arg(static_cast<int>(netlist.nets.size()))
                           .arg(path));
}

void NETLIST_PANEL::export_bom()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("导出 BOM"), QString(),
                                                      tr("CSV 文件 (*.csv);;文本文件 (*.txt)"));
    if (path.isEmpty()) {
        return;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_summary->setText(tr("导出失败：无法写入 %1").arg(path));
        return;
    }
    if (project_scope()) {
        // 项目范围：汇总全部图纸实例的器件，位号带实例路径前缀。
        if (!m_project_source.bom) {
            m_summary->setText(tr("导出失败：项目层次 BOM 不可用"));
            return;
        }
        const auto rows = m_project_source.bom();
        const QString csv = QString(QChar(0xFEFF)) +
                            QString::fromStdString(eda::core::hierarchical_bom_to_csv(rows));
        const QByteArray bytes = csv.toUtf8();
        if (file.write(bytes) != bytes.size()) {
            m_summary->setText(tr("导出失败：写入不完整"));
            return;
        }
        file.close();
        std::size_t quantity = 0;
        for (const auto& row : rows) {
            quantity += row.quantity();
        }
        m_summary->setText(tr("已导出项目层次 BOM %1 个物料项（共 %2 件）到 %3")
                               .arg(rows.size())
                               .arg(quantity)
                               .arg(path));
        return;
    }
    const auto rows = eda::core::derive_bom(m_editor->document());
    const QString csv = QString(QChar(0xFEFF)) +
                        QString::fromStdString(eda::core::bom_to_csv(rows));
    const QByteArray bytes = csv.toUtf8();
    if (file.write(bytes) != bytes.size()) {
        m_summary->setText(tr("导出失败：写入不完整"));
        return;
    }
    file.close();
    std::size_t quantity = 0;
    for (const auto& row : rows) {
        quantity += row.quantity();
    }
    m_summary->setText(tr("已导出 %1 个物料项（共 %2 件）到 %3")
                           .arg(rows.size())
                           .arg(quantity)
                           .arg(path));
}

void NETLIST_PANEL::show_erc()
{
    if (project_scope()) {
        // 项目范围：跨图纸 ERC，结果附带实例路径，无法直接定位到单一对象。
        if (!m_project_source.erc) {
            m_summary->setText(tr("ERC 不可用：请先打开一个项目。"));
            return;
        }
        const auto violations = m_project_source.erc();
        std::vector<RESULT_ROW> rows;
        rows.reserve(violations.size());
        for (const auto& violation : violations) {
            QString message = QString::fromStdString(violation.message);
            if (!violation.instance.empty()) {
                message = tr("[%1] %2").arg(QString::fromStdString(violation.instance), message);
            }
            rows.push_back(RESULT_ROW{violation.severity == eda::core::ErcSeverity::Error, message,
                                      QString::fromStdString(violation.rule), {}});
        }
        show_result_dialog(this, tr("层次 ERC 检查结果"), rows, [](const QList<qulonglong>&) {});
        return;
    }
    const auto violations = eda::core::run_erc(m_editor->document());
    std::vector<RESULT_ROW> rows;
    rows.reserve(violations.size());
    for (const auto& violation : violations) {
        rows.push_back(RESULT_ROW{violation.severity == eda::core::ErcSeverity::Error,
                                  QString::fromStdString(violation.message),
                                  QString::fromStdString(violation.rule),
                                  object_ids(violation.objects)});
    }
    show_result_dialog(this, tr("ERC 检查结果"), rows, [this](const QList<qulonglong>& ids) {
        emit objects_activated(ids);
    });
}

void NETLIST_PANEL::show_drc()
{
    eda::core::DrcConfig config;
    if (const EDA_CONFIG* settings = EDA_JSON_SETTINGS::get_eda_config()) {
        config.min_trace_width_mm =
            settings->design_rules.min_trace_width_mil * eda::core::kMilToMillimeter;
        config.min_clearance_mm =
            settings->design_rules.min_clearance_mil * eda::core::kMilToMillimeter;
    }

    const auto violations = eda::core::run_drc(m_editor->document(), config);
    std::vector<RESULT_ROW> rows;
    rows.reserve(violations.size());
    for (const auto& violation : violations) {
        rows.push_back(RESULT_ROW{violation.severity == eda::core::DrcSeverity::Error,
                                  QString::fromStdString(violation.message),
                                  QString::fromStdString(violation.rule),
                                  object_ids(violation.objects)});
    }
    show_result_dialog(this, tr("DRC 检查结果"), rows, [this](const QList<qulonglong>& ids) {
        emit objects_activated(ids);
    });
}
