#include "netlist_panel.h"

#include "core/bom.h"
#include "core/connectivity.h"
#include "core/erc.h"
#include "editor_controller.h"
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

NETLIST_PANEL::NETLIST_PANEL(EditorController& editor, QWidget* parent)
    : QWidget(parent)
    , m_editor(editor)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    m_summary = new QLabel(this);
    m_summary->setWordWrap(true);
    layout->addWidget(m_summary);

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
    buttons->addWidget(refresh_button);
    buttons->addWidget(export_button);
    buttons->addWidget(bom_button);
    buttons->addWidget(erc_button);
    buttons->addStretch(1);
    layout->addLayout(buttons);

    connect(refresh_button, &QPushButton::clicked, this, &NETLIST_PANEL::refresh);
    connect(export_button, &QPushButton::clicked, this, &NETLIST_PANEL::export_csv);
    connect(bom_button, &QPushButton::clicked, this, &NETLIST_PANEL::export_bom);
    connect(erc_button, &QPushButton::clicked, this, &NETLIST_PANEL::show_erc);
    connect(&m_editor, &EditorController::document_changed, this, &NETLIST_PANEL::refresh);

    refresh();
}

QString NETLIST_PANEL::pin_label(eda::core::ObjectId id) const
{
    const auto* object = m_editor.document().find(id);
    if (object == nullptr) {
        return QStringLiteral("?");
    }
    const auto* pin = std::get_if<eda::core::Pin>(&object->entity);
    if (pin == nullptr) {
        return QStringLiteral("?");
    }
    QString reference = QStringLiteral("?");
    if (const auto* parent = m_editor.document().find(pin->parent_id)) {
        if (const auto* component = std::get_if<eda::core::Component>(&parent->entity)) {
            reference = QString::fromStdString(component->reference);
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
    const eda::core::Netlist netlist = eda::core::derive_netlist(m_editor.document());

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
    const eda::core::Netlist netlist = eda::core::derive_netlist(m_editor.document());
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
    const auto rows = eda::core::derive_bom(m_editor.document());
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
    const auto violations = eda::core::run_erc(m_editor.document());
    if (violations.empty()) {
        QMessageBox::information(this, tr("ERC 检查"), tr("未发现电气规则问题。"));
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(tr("ERC 检查结果"));
    dialog.resize(640, 360);
    auto* layout = new QVBoxLayout(&dialog);

    int errors = 0;
    int warnings = 0;
    for (const auto& violation : violations) {
        if (violation.severity == eda::core::ErcSeverity::Error) {
            ++errors;
        } else {
            ++warnings;
        }
    }
    layout->addWidget(new QLabel(tr("共 %1 个错误、%2 个警告").arg(errors).arg(warnings), &dialog));

    auto* tree = new QTreeWidget(&dialog);
    tree->setColumnCount(2);
    tree->setHeaderLabels({tr("级别"), tr("描述")});
    tree->setRootIsDecorated(false);
    tree->setAlternatingRowColors(true);
    for (const auto& violation : violations) {
        auto* item = new QTreeWidgetItem(tree);
        item->setText(0, violation.severity == eda::core::ErcSeverity::Error ? tr("错误")
                                                                             : tr("警告"));
        item->setText(1, QString::fromStdString(violation.message));
        item->setToolTip(1, QString::fromStdString(violation.rule));
    }
    tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    layout->addWidget(tree, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    dialog.exec();
}
