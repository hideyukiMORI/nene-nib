#pragma once

#include <optional>
#include <string_view>

namespace nenenib::core
{
// 要素の名前が別名なら、それが広がる省略記法（ADR 0201 の決定 2）。表は EmmetSnippets.cpp の 1 つ
// で、名前の大小を区別する（上流と同じ）。別名でなければ値なし。
[[nodiscard]] std::optional<std::string_view> emmet_snippet(std::string_view name) noexcept;
} // namespace nenenib::core
