#pragma once

#include "core/document.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace eda::core {

class CommandHistory {
public:
    CommandHistory();
    ~CommandHistory();

    CommandHistory(CommandHistory&&) noexcept;
    CommandHistory& operator=(CommandHistory&&) noexcept;
    CommandHistory(const CommandHistory&) = delete;
    CommandHistory& operator=(const CommandHistory&) = delete;

    ChangeSet add(Document& document, Entity entity, Style style = {});
    ChangeSet add_component(Document& document, Component component, std::vector<Pin> pins);
    // 原子写入图纸符号与其入口，一次撤销步。
    ChangeSet add_sheet_symbol(Document& document, SheetSymbol symbol,
                               std::vector<SheetEntry> entries);
    // 同步图纸符号入口：新增/移除入口合并为一步撤销。
    ChangeSet sync_sheet_entries(Document& document, ObjectId symbol_id,
                                 std::vector<SheetEntry> entries,
                                 std::vector<ObjectId> remove_ids);
    // 原子写入导线与自动连接点，一次撤销步。
    ChangeSet add_wire(Document& document, Wire wire, std::vector<Junction> junctions,
                       Style style = {});
    // 移动导线一端，并按新连接关系增删连接点；整体视为一步撤销。
    ChangeSet move_wire_endpoint(Document& document, ObjectId id, bool move_start,
                                 const Point2& position);
    ChangeSet transform_component(Document& document, ObjectId id, double rotation, bool mirrored);
    ChangeSet remove(Document& document, ObjectId id);
    ChangeSet remove(Document& document, const std::vector<ObjectId>& ids);
    ChangeSet move(Document& document, ObjectId id, const Vector2& delta);
    ChangeSet move(Document& document, const std::vector<ObjectId>& ids, const Vector2& delta);
    ChangeSet update(Document& document, Object object);
    // 一次提交多个对象更新（如元器件与其引脚），合并为一步撤销。
    ChangeSet update(Document& document, const std::vector<Object>& objects);

    ChangeSet undo(Document& document);
    ChangeSet redo(Document& document);

    // 将一段连续新增（如整条折线）合并为一步撤销：begin 后各 Add 命令暂不入栈，
    // end 时压入一条包含全部新增对象的复合 Add 命令。
    void begin_add_group();
    void end_add_group();

    [[nodiscard]] bool can_undo() const noexcept;
    [[nodiscard]] bool can_redo() const noexcept;
    [[nodiscard]] std::size_t undo_size() const noexcept;
    [[nodiscard]] std::size_t redo_size() const noexcept;
    void clear() noexcept;

private:
    struct Command;

    void push(std::unique_ptr<Command> command);

    std::vector<std::unique_ptr<Command>> undo_stack_;
    std::vector<std::unique_ptr<Command>> redo_stack_;
    std::vector<Object> add_group_objects_;
    bool add_group_open_ = false;
};

} // namespace eda::core
