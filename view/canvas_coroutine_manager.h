/*
 * canvas_coroutine_manager.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-14
 * Email: lweijian210@gmail.com
 *
 * Description: Coroutine manager for handling mouse events in EDA canvas
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef CANVAS_COROUTINE_MANAGER_H
#define CANVAS_COROUTINE_MANAGER_H

#include <QPoint>
#include <QtCore>
#include <coroutine>
#include <queue>
#include <unordered_map>
#include <vector>
#include <memory>

// 前置声明，避免循环包含
class CANVAS_SHOW;

namespace eda {
namespace graphics {

// 鼠标事件类型定义（全大写+下划线）
enum class COROUTINE_MOUSE_EVENT_TYPE {
    PRESS,
    MOVE,
    RELEASE,
    WHEEL
};

// 鼠标事件数据结构（全大写+下划线）
struct COROUTINE_MOUSE_EVENT_DATA {
    COROUTINE_MOUSE_EVENT_TYPE type;
    QPoint pos;
    Qt::MouseButton buttons;
    int wheel_delta = 0; // 仅WHEEL事件有效
};

// 协程事件等待器（全大写+下划线）
struct EVENT_AWAITER {
    CANVAS_SHOW* canvas;
    COROUTINE_MOUSE_EVENT_TYPE expected_type;

    // 新增：存储协程句柄，供await_resume()使用
    std::coroutine_handle<> coro_handle;

    bool await_ready() const noexcept;
    void await_suspend(std::coroutine_handle<> handle) noexcept;
    COROUTINE_MOUSE_EVENT_DATA await_resume() noexcept;
};

// 协程任务类型（全大写+下划线）
struct COROUTINE_TASK {
    struct promise_type {
        COROUTINE_TASK get_return_object() {
            return COROUTINE_TASK{std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() {}
        void unhandled_exception() {}
    };

    std::coroutine_handle<promise_type> handle;

    // 析构时销毁协程，避免内存泄漏
    ~COROUTINE_TASK() {
        if (handle) {
            handle.destroy();
        }
    }
};

// 核心：画布协程管理器类（全大写+下划线）
class CANVAS_COROUTINE_MANAGER {
public:
    explicit CANVAS_COROUTINE_MANAGER(CANVAS_SHOW* canvas);
    ~CANVAS_COROUTINE_MANAGER() = default;

    // 对外接口：等待指定类型的鼠标事件（协程中调用）
    EVENT_AWAITER wait_for_event(COROUTINE_MOUSE_EVENT_TYPE type);

    // 对外接口：提交鼠标事件到队列（由CANVAS_SHOW调用）
    void submit_event(const COROUTINE_MOUSE_EVENT_DATA& event);

    // 对外接口：启动事件处理协程
    void start_event_processing();

    // 辅助方法：清理所有挂起的协程（如画布销毁时）
    void clear_all_coroutines();

private:
    // 关联的画布对象（非拥有，仅引用）
    CANVAS_SHOW* m_canvas;

    // 事件队列：存储待处理的鼠标事件
    std::queue<COROUTINE_MOUSE_EVENT_DATA> m_event_queue;

    // 挂起的协程映射：事件类型 -> 等待该事件的协程句柄列表
    std::unordered_map<COROUTINE_MOUSE_EVENT_TYPE, std::vector<std::coroutine_handle<>>> m_pending_coroutines;

    // 事件处理协程（内部运行）
    std::unique_ptr<COROUTINE_TASK> m_event_processing_task;

    // 私有方法：处理事件队列中的事件，恢复对应协程
    void process_event_queue();

    // 私有方法：从挂起列表中移除指定协程
    void remove_coroutine(COROUTINE_MOUSE_EVENT_TYPE type, std::coroutine_handle<> handle);

    friend struct EVENT_AWAITER;
};

} // namespace graphics
} // namespace eda

#endif // CANVAS_COROUTINE_MANAGER_H