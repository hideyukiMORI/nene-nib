#pragma once

#include <cstdint>

namespace nenenib::core
{
// Ex の答えの形（`.nibrc` の許しの表が読む・ADR 0206 の決定 4・#2326）。決めるのは ex_answer_kind
// の 1 か所。
enum class ExAnswerKind : std::uint8_t
{
    // 設定か窓の記憶に値を置く `:set` と `:colorscheme`。
    placed,
    // 設定に載り、controller が答える値を置く（`clipboard=` `lsp` `language=`）。
    answered,
    // map の足す・外す・`let mapleader`。
    mapped,
    // 値を置かない（問い・map の一覧・変えられない option に今の値を置く行）。
    asked,
    // 文書ごとの値（`fileformat` `fileencoding` `filetype` `display`）。
    document_value,
    // `:syntax`。
    syntax,
    // 文書・窓・タブ・編集などに働く命令。
    command
};
} // namespace nenenib::core
