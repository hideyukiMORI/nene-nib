#pragma once

#include "ExDocumentVerb.hpp"

#include <utility>

// Ex の保存と終了の命令の `!` の意味（ExResult.cpp の document_request が読む・CNF-014 で分けた）。
namespace nenenib::core
{
// 引数なしで今の文書を書く命令（`!` を付けると外の変更の問いを飛ばす・ADR 0202 の追補）。
[[nodiscard]] constexpr bool saves_current(ExDocumentVerb verb) noexcept
{
    switch (verb)
    {
    case ExDocumentVerb::write:
    case ExDocumentVerb::write_quit:
    case ExDocumentVerb::update_quit:
    case ExDocumentVerb::update:
        return true;
    case ExDocumentVerb::save_as:
    case ExDocumentVerb::quit:
    case ExDocumentVerb::quit_force:
    case ExDocumentVerb::quit_all:
    case ExDocumentVerb::quit_all_force:
    case ExDocumentVerb::reload:
    case ExDocumentVerb::check_outside:
    case ExDocumentVerb::write_tabs:
    case ExDocumentVerb::write_quit_tabs:
        return false;
    }
    std::unreachable();
}

// `!` と引数の両方を受けるのは `:w! <file>` と `:saveas! <file>` と `:up! <file>`（#2190）だけで、
// 既存のファイルを置き換える印 overwrite を立てる（Issue #738）。`:wq! file` `:x! file` は黙って
// `!` を捨てず unsupported_argument のまま（Issue #501）。
[[nodiscard]] constexpr bool overwrites(ExDocumentVerb verb) noexcept
{
    switch (verb)
    {
    case ExDocumentVerb::write:
    case ExDocumentVerb::save_as:
    case ExDocumentVerb::update:
        return true;
    case ExDocumentVerb::quit:
    case ExDocumentVerb::quit_force:
    case ExDocumentVerb::write_quit:
    case ExDocumentVerb::update_quit:
    case ExDocumentVerb::quit_all:
    case ExDocumentVerb::quit_all_force:
    case ExDocumentVerb::reload:
    case ExDocumentVerb::check_outside:
    case ExDocumentVerb::write_tabs:
    case ExDocumentVerb::write_quit_tabs:
        return false;
    }
    std::unreachable();
}
} // namespace nenenib::core
