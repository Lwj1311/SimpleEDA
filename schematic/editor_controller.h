#ifndef EDITOR_CONTROLLER_H
#define EDITOR_CONTROLLER_H

#include "core/commands.h"
#include "core/document.h"
#include "core/scene.h"
#include "core/selection.h"
#include "selection_mask.h"
#include <QObject>
#include <QString>

// 对齐方式：左/水平居中/右沿 x 轴，顶/垂直居中/底沿 y 轴。
enum class AlignMode {
    Left,
    HorizontalCenter,
    Right,
    Top,
    VerticalCenter,
    Bottom,
};

class EditorController : public QObject {
    Q_OBJECT
public:
    explicit EditorController(QObject* parent = nullptr);

    const eda::core::Document& document() const { return m_document; }
    const eda::core::Scene& scene() const { return m_scene; }
    const eda::core::Selection& selection() const { return m_selection; }
    const eda::core::PageSettings& page() const { return m_document.page(); }
    // 切换图纸幅面；作为文档修改参与保存与未保存提示。
    void set_page(const eda::core::PageSettings& page);

    const QString& file_path() const { return m_file_path; }
    // 为新建图纸预设首次保存路径（不改变脏标记）。
    void set_file_path(const QString& path);
    bool is_dirty() const { return m_dirty; }
    // 保存成功后清除脏标记，保留撤销栈。
    void mark_saved() { set_dirty(false); }
    bool can_undo() const;
    bool can_redo() const;

    void new_file();
    // 以内存文档替换当前文档（符号编辑器的 section 装载入口）：
    // 重建索引、清空选择与撤销栈、标记为未修改。
    void load_from_document(eda::core::Document document);
    bool open_file(const QString& path, QString* error = nullptr);
    bool save_file(QString* error = nullptr);
    bool save_file_as(const QString& path, QString* error = nullptr);

    eda::core::ObjectId add_line(const eda::core::Point2& start, const eda::core::Point2& end);
    eda::core::ObjectId add_rectangle(const eda::core::Point2& first, const eda::core::Point2& second);
    eda::core::ObjectId add_point(const eda::core::Point2& position);
    // 符号编辑器专用：新增无父对象的引脚（仅 DocumentKind::Symbol 允许）。
    eda::core::ObjectId add_symbol_pin(const eda::core::Pin& pin);
    // 放置网络标签；text 为空时忽略。
    eda::core::ObjectId add_net_label(const std::string& text, const eda::core::Point2& position);
    // 放置端口；name 为空时忽略。端口与网络标签一样命名所在网络，且端口名优先。
    eda::core::ObjectId add_port(const std::string& name, const eda::core::Point2& position,
                                 eda::core::PortDirection direction =
                                     eda::core::PortDirection::Passive);
    // 放置图纸符号及其入口（一次事务）；sheet_id 为 0 或入口名为空时忽略。
    eda::core::ObjectId add_sheet_symbol(const eda::core::SheetSymbol& symbol,
                                          const std::vector<eda::core::SheetEntry>& entries);
    // 同步某图纸符号的入口（新增 + 移除），整体一步撤销。
    void sync_sheet_entries(eda::core::ObjectId symbol_id,
                            const std::vector<eda::core::SheetEntry>& entries,
                            const std::vector<eda::core::ObjectId>& remove_ids);
    // 放置装饰文字；text 为空时忽略，height 为字高 mm。
    eda::core::ObjectId add_text(const std::string& text, const eda::core::Point2& position,
                                 double height = 2.5);
    // 放置总线线段；start==end 时忽略。name 可空，形如 A[7:0] 时展开成员网络清单。
    eda::core::ObjectId add_bus(const eda::core::Point2& start, const eda::core::Point2& end,
                                const std::string& name = {});
    // 放置总线入口；start 为总线侧，end 为导线侧，start==end 时忽略。
    eda::core::ObjectId add_bus_entry(const eda::core::Point2& start,
                                      const eda::core::Point2& end);
    // 放置空脚标记（No Connect），用于声明引脚有意不连接。
    eda::core::ObjectId add_no_connect(const eda::core::Point2& position);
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
    // 切换对象可见性；隐藏对象仍保留选择，便于立即恢复显示。
    void set_object_visible(eda::core::ObjectId id, bool visible);
    // 切换对象锁定；锁定对象仍可选中，但不能移动、删除或编辑几何属性。
    void set_object_locked(eda::core::ObjectId id, bool locked);
    // 恢复所有隐藏对象为可见，一步撤销。
    void show_all_objects();
    void delete_selection();
    void move_selected(const eda::core::Vector2& delta);

    // 应用内剪贴板：复制/剪切只保存快照，粘贴时重分配对象 ID 与器件位号，
    // 每次粘贴相对上一份副本偏移固定步长；粘贴/重复均为一步撤销。
    bool can_paste() const { return !m_clipboard.empty(); }
    void copy_selection();
    void cut_selection();
    void paste_clipboard();
    void duplicate_selection();
    // 对齐选中的顶层对象（至少两个），器件引脚随本体平移，一步撤销。
    void align_selected(AlignMode mode);
    // 自动编号当前图纸的器件位号（按前缀分组、自上而下自左向右），一步撤销。
    void annotate_references();
    // 选中项归一化为可操作的顶层对象：跳过锁定对象，Pin 重定向为父器件，去重排序。
    std::vector<eda::core::ObjectId> selected_top_level_ids() const;
    // 调整选中对象层级；多对象与器件引脚共用一次事务，一步撤销。
    void bring_selected_to_front();
    void send_selected_to_back();
    void raise_selected();
    void lower_selected();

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
    const SELECTION_MASK& filter() const { return m_filter; }
    void set_filter(const SELECTION_MASK& filter);

signals:
    void document_changed();
    void selection_changed();
    void history_changed();
    void file_changed();
    void dirty_changed();
    void clipboard_changed();

private:
    enum class ZOrderOperation {
        BringToFront,
        SendToBack,
        Raise,
        Lower,
    };

    void publish_change(const eda::core::ChangeSet& change, bool modifies_document = true);
    // 统一的对象更新逻辑；allow_locked 用于放行可见/锁定属性自身的切换。
    void apply_object_update(const eda::core::Object& object, bool allow_locked);
    void change_z_order(ZOrderOperation operation);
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
    // 剪贴板快照：Component 后紧跟其全部 Pin；粘贴时重新分配 ID 与 parent_id。
    std::vector<eda::core::Object> m_clipboard;
    eda::core::Vector2 m_paste_offset = eda::core::Vector2::Zero();
};

#endif
