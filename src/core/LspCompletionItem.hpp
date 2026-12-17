#pragma once

#include "CompletionDocumentation.hpp"
#include "JsonValue.hpp"
#include "LspRange.hpp"
#include "LspSnippetStop.hpp"
#include "LspTextEdit.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nenenib::core
{
// `textDocument/completion` の答えの項目 1 つ（ADR 0190 の決定 4）。label は面に出す名前、kind は
// LSP の `CompletionItemKind`（無ければ値なし）、detail は無ければ空。sort_text は並べる鍵
// （`sortText`・無ければ label）、filter_text は絞り込む鍵（`filterText`・無ければ label）。
// insert_text は確定で入れる平文（`textEdit.newText`・`insertText`・label の順・スニペット形式の
// 項目は `$0` `${1:x}` の印を外した形）。edit_range は `textEdit` の範囲（`InsertReplaceEdit` は
// insert の範囲・無ければ値なし・位置は要求を出した版の本文の上）。snippet_stops はスニペット形式の
// 項目の場所の列（insert_text の中の位置・core::lsp_snippet の stops・壊れた形は空・#2258）で、
// スニペット形式でなければ値なし。additional_edits は `additionalTextEdits`（届いた順・位置は要求を
// 出した版の本文の上・無い・崩れた形は空・#2266）。resolve_item は `data` を持つ項目の JSON のまま
// （`completionItem/resolve` の引数・#2270・`data` が無ければ nullptr・面の絞り直しで候補を写しても
// 複写しない）。documentation は `documentation`（文字列か `MarkupContent` の本文と markdown の印・
// hover と同じ行とバイトの上限・無い・崩れた形は空・#2337）。detail は
// lsp_completion_detail_byte_limit で切る。公開 aggregate（CPP-003）。
struct LspCompletionItem
{
    std::string label;
    std::optional<std::uint64_t> kind;
    std::string detail;
    std::string sort_text;
    std::string filter_text;
    std::string insert_text;
    std::optional<LspRange> edit_range;
    std::optional<std::vector<LspSnippetStop>> snippet_stops;
    std::vector<LspTextEdit> additional_edits;
    std::shared_ptr<const JsonValue> resolve_item;
    CompletionDocumentation documentation;
};
} // namespace nenenib::core
