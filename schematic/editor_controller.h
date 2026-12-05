#ifndef EDITOR_CONTROLLER_H
#define EDITOR_CONTROLLER_H

#include "core/commands.h"
#include "core/document.h"
#include "core/scene.h"
#include "core/selection.h"
#include "selection_mask.h"
#include <QObject>
#include <QString>

class EditorController : public QObject {
    Q_OBJECT
public:
    explicit EditorController(QObject* parent = nullptr);

    const eda::core::Document& document() const { return m_document; }
    const eda::core::Scene& scene() const { return m_scene; }
    const eda::core::Selection& selection() const { return m_selection; }

    const QString& file_path() const { return m_file_path; }
    bool is_dirty() const { return m_dirty; }
    bool can_undo() const;
    bool can_redo() const;

    void new_file();
    bool open_file(const QString& path, QString* error = nullptr);
    bool save_file(QString* error = nullptr);
    bool save_file_as(const QString& path, QString* error = nullptr);

    eda::core::ObjectId add_line(const eda::core::Point2& start, const eda::core::Point2& end);
    eda::core::ObjectId add_rectangle(const eda::core::Point2& first, const eda::core::Point2& second);
    eda::core::ObjectId add_point(const eda::core::Point2& position);
    // 放置网络标签；text 为空时忽略。
    eda::core::ObjectId add_net_label(const std::string& text, const eda::core::Point2& position);
    // 放置端口；name 为空时忽略。端口与网络标签一样命名所在网络，且端口名优先。
    eda::core::ObjectId add_port(const std::string& name, const eda::core::Point2& position);
    // 放置装饰文字；text 为空时忽略，height 为字高 mm。
    eda::core::ObjectId add_text(const std::string& text, const eda::core::Point2& position,
                                 double height = 2.5);
    // 放置总线线段；start==end 时忽略。name 可空，形如 A[7:0] 时展开成员网络清单。
    eda::core::ObjectId add_bus(const eda::core::Point2& start, const eda::core::Point2& end,
                                const std::string& name = {});
    eda::core::ObjectId add_circle(const eda::core::Point2& center, double radius);
    eda::core::ObjectId add_arc(const eda::core::Point2& center, double radius,
                                double start_angle, double end_angle);
    eda::core::ObjectId add_polyline(std::vector<eda::core::Point2> points, bool closed);
    eda::core::ObjectId add_spline(std::vector<eda::core::Point2> points);
    // 新增一条导线；端点落在已有导线中段或交叉时自动插入连接点，整体一次事务。
    eda::core::ObjectId add_wire(const eda::core::Point2& start, const eda::core::Point2& end);
    // 将一次连续布线内的多段导线合并为一步撤销。
    void begin_wire_group();
    void end_wire_group();
    // 移动导线一端；自动重算端点与交叉处的连接点。一次撤销步。
    void move_wire_endpoint(eda::core::ObjectId id, bool move_start,
                            const eda::core::Point2& position);
    // 一次事务写入 Component 及其全部 Pin，返回新 Component 的 ID。
    eda::core::ObjectId place_component(const eda::core::Component& component,
                                        const std::vector<eda::core::Pin>& pins);
    // 改变位姿并同步更新 Pin；一次撤销步。
    void transform_component(eda::core::ObjectId id, double rotation, bool mirrored);
    // 旋转当前选中的器件（或选中 Pin 的父器件），quarter_turns 为正即逆时针 90° 的倍数。
    void rotate_selected_component(int quarter_turns);
    // 镜像当前选中的器件：horizontal 为左右翻转，否则上下翻转（等价于水平镜像 + 旋转 180°）。
    void mirror_selected_component(bool horizontal);
    void update_object(const eda::core::Object& object);
    void delete_selection();
    void move_selected(const eda::core::Vector2& delta);

    void undo();
    void redo();

    eda::core::ObjectId hit_test(const eda::core::Point2& point) const;
    bool is_selected(eda::core::ObjectId id) const;
    std::vector<eda::core::ObjectId> selected_ids() const;
    void select_only(eda::core::ObjectId id);
    void toggle_selection(eda::core::ObjectId id);
    void select_rectangle(const eda::core::Point2& first, const eda::core::Point2& second,
                          bool additive);
    void select_all();
    void clear_selection();
    void set_filter(const SELECTION_MASK& filter);

signals:
    void document_changed();
    void selection_changed();
    void history_changed();
    void file_changed();
    void dirty_changed();

private:
    void publish_change(const eda::core::ChangeSet& change, bool modifies_document = true);
    void set_dirty(bool dirty);
    bool type_allowed(const eda::core::Object& object) const;
    // 选中项中的器件 ID：直接选中 Component，或选中 Pin 时取其父器件。
    eda::core::ObjectId selected_component_id() const;

    eda::core::Document m_document;
    eda::core::Scene m_scene;
    eda::core::Selection m_selection;
    eda::core::CommandHistory m_history;
    SELECTION_MASK m_filter;
    QString m_file_path;
    bool m_dirty = false;
};

#endif
