/*
 * canvas_coroutine_manager.cpp
 *
 * Author: Liu Weijian
 * Date: 2026-02-14
 * Email: lweijian210@gmail.com
 *
 * Description: Implementation of CANVAS_COROUTINE_MANAGER
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#include "canvas_coroutine_manager.h"
#include "canvas.h"

namespace eda {
namespace graphics {

// ===================== EVENT_AWAITER 实现 =====================
bool EVENT_AWAITER::await_ready() const noexcept {
    // 检查事件队列是否有目标类型的事件，有则无需挂起
    if (!canvas->get_corouting_manager()->m_event_queue.empty()) {
        return canvas->get_corouting_manager()->m_event_queue.front().type == expected_type;
    }
    return false;
}

void EVENT_AWAITER::await_suspend(std::coroutine_handle<> handle) noexcept {
    // 将协程句柄加入对应事件类型的挂起列表
     this->coro_handle = handle;
    // 将协程句柄加入对应事件类型的挂起列表
    canvas->get_corouting_manager()->m_pending_coroutines[expected_type].push_back(handle);
}

COROUTINE_MOUSE_EVENT_DATA EVENT_AWAITER::await_resume() noexcept {
     // 1. 先获取队首元素（必须在pop()之前）
    COROUTINE_MOUSE_EVENT_DATA event = canvas->get_corouting_manager()->m_event_queue.front();
    // 2. 移除队首元素（修正：queue用pop()而非pop_front()）
    canvas->get_corouting_manager()->m_event_queue.pop();
    // 3. 从挂起列表中移除当前协程（修正：传递两个参数）
    canvas->get_corouting_manager()->remove_coroutine(expected_type, this->coro_handle);
    // 4. 重置句柄（可选，避免悬空）
    this->coro_handle = nullptr;
    return event;
}

// ===================== CANVAS_COROUTINE_MANAGER 实现 =====================
CANVAS_COROUTINE_MANAGER::CANVAS_COROUTINE_MANAGER(CANVAS_SHOW* canvas)
    : m_canvas(canvas) {}

EVENT_AWAITER CANVAS_COROUTINE_MANAGER::wait_for_event(COROUTINE_MOUSE_EVENT_TYPE type) {
    // 返回事件等待器，供协程调用
    return EVENT_AWAITER{m_canvas, type};
}

void CANVAS_COROUTINE_MANAGER::submit_event(const COROUTINE_MOUSE_EVENT_DATA& event) {
    // 将事件加入队列，并触发事件处理
    m_event_queue.push(event);
    process_event_queue();
}

void CANVAS_COROUTINE_MANAGER::start_event_processing() {
       // 修正1：将lambda提取为独立函数（避免lambda协程的traits匹配问题）
    auto process_coroutine_func = [this]() -> COROUTINE_TASK {
        while (true) {
            // 等待任意事件（这里仅演示，实际可按业务逻辑处理）
            auto event = co_await wait_for_event(COROUTINE_MOUSE_EVENT_TYPE::MOVE);
            Q_UNUSED(event); // 实际业务中处理事件
        }
    };

    // 修正2：先调用lambda得到协程对象，再用make_unique包装
    COROUTINE_TASK task = process_coroutine_func();
    m_event_processing_task = std::make_unique<COROUTINE_TASK>(std::move(task));
}

void CANVAS_COROUTINE_MANAGER::clear_all_coroutines() {
    // 销毁所有挂起的协程，避免内存泄漏
    for (auto& [type, handles] : m_pending_coroutines) {
        for (auto handle : handles) {
            if (handle) {
                handle.destroy();
            }
        }
        handles.clear();
    }
    m_pending_coroutines.clear();

    // 销毁事件处理协程
    m_event_processing_task.reset();

    // 清空事件队列
    std::queue<COROUTINE_MOUSE_EVENT_DATA>().swap(m_event_queue);
}

void CANVAS_COROUTINE_MANAGER::process_event_queue() {
    // 遍历事件队列，恢复对应类型的挂起协程
    while (!m_event_queue.empty()) {
        const auto& event = m_event_queue.front();
        auto it = m_pending_coroutines.find(event.type);
        if (it != m_pending_coroutines.end() && !it->second.empty()) {
            // 恢复第一个等待该事件的协程
            auto handle = it->second.front();
            it->second.erase(it->second.begin());
            if (handle) {
                handle.resume();
            }
        } else {
            // 无等待的协程，直接弹出事件
            m_event_queue.pop();
        }
    }
}

void CANVAS_COROUTINE_MANAGER::remove_coroutine(COROUTINE_MOUSE_EVENT_TYPE type, std::coroutine_handle<> handle) {
    auto it = m_pending_coroutines.find(type);
    if (it != m_pending_coroutines.end()) {
        auto& handles = it->second;
        handles.erase(
            std::remove(handles.begin(), handles.end(), handle),
            handles.end()
        );
    }
}

} // namespace graphics
} // namespace eda