#pragma once

#include "AutosaveId.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::application
{
// Zen の下の 1 行の字数の覚え（ADR 0208 の決定 7）。document はタブの退避番号、revision はその
// 文書の EditHistory::revision()。どちらかが変わったときだけ数え直し、ほかの frame はこの値を読む。
// count は 1 MiB を超える本文では値なし。
struct ZenCharacterCount
{
    AutosaveId document;
    std::size_t revision;
    std::optional<std::size_t> count;
};
} // namespace nenenib::application
