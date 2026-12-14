#pragma once

// 进程内/文档内的符号 section 缓存：同一套几何只保留一份，
// Component 实例只持 shared_ptr，避免重复粘贴把 body 复制 N 份。

#include "core/object.h"

#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

namespace eda::core {

class SymbolRegistry {
public:
    using Ptr = std::shared_ptr<const SymbolSection>;

    // 按内容去重。已有同内容 section 时直接返回缓存指针。
    [[nodiscard]] Ptr intern(const SymbolSection& section);

    // 带缓存键（如 symbol_id + section 序号）的入口；键已存在时复用旧指针。
    [[nodiscard]] Ptr intern(std::string_view cache_key, const SymbolSection& section);

    [[nodiscard]] Ptr find(std::string_view cache_key) const;

    void clear();

    [[nodiscard]] std::size_t size() const noexcept { return m_by_content.size(); }

private:
    std::unordered_map<std::string, Ptr> m_by_content;
    std::unordered_map<std::string, Ptr> m_by_key;
};

// 只对 body 做内容键；名称不参与，便于不同库符号共享同一外形。
[[nodiscard]] std::string symbol_content_key(const SymbolSection& section);

} // namespace eda::core
