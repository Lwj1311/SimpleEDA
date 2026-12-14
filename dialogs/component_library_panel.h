#ifndef COMPONENT_LIBRARY_PANEL_H
#define COMPONENT_LIBRARY_PANEL_H

#include <QPoint>
#include <QPixmap>
#include <QWidget>

class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;
class ToolController;
struct COMPONENT_TEMPLATE;

// 元器件库 Dock：搜索 + 分类 + 缩略图；单击装载放置工具，拖拽到画布直接落点。
class COMPONENT_LIBRARY_PANEL : public QWidget {
    Q_OBJECT
public:
    explicit COMPONENT_LIBRARY_PANEL(ToolController& tools, QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    // 拖动手势的落点：虚函数便于单测 mock（避开 QDrag::exec 的阻塞），生产行为不变。
    virtual void start_drag(QTreeWidgetItem* item);

private:
    void populate();
    void apply_filter(const QString& text);
    void update_info();
    void import_library();
    void import_symbol_library();
    void export_library();
    [[nodiscard]] static int index_of(const QTreeWidgetItem* item);
    [[nodiscard]] QPixmap render_thumbnail(const COMPONENT_TEMPLATE& item,
                                           const QSize& size) const;

    ToolController& m_tools;
    QLineEdit* m_search = nullptr;
    QTreeWidget* m_tree = nullptr;
    QLabel* m_info = nullptr;
    QPoint m_drag_start;
    QTreeWidgetItem* m_drag_item = nullptr;
};

#endif // COMPONENT_LIBRARY_PANEL_H
