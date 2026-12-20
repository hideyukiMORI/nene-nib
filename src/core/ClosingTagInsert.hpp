#pragma once

#include "ClosingTagClose.hpp"
#include "ClosingTagName.hpp"

#include <variant>

namespace nenenib::core
{
// closing_tag_for の答え（#2128 の段 2・ADR 0209 の決定 1）。閉じた和型で、読む所は std::visit。
// 入れないときは closing_tag_for が値なしを返す（失敗ではない）。
using ClosingTagInsert = std::variant<ClosingTagClose, ClosingTagName>;
} // namespace nenenib::core
