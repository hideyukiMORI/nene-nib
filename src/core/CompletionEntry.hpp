#pragma once

#include "CompletionDocumentation.hpp"
#include "CompletionKind.hpp"
#include "CompletionNoteText.hpp"
#include "CompletionSource.hpp"
#include "JsonValue.hpp"
#include "LspRange.hpp"
#include "LspSnippetStop.hpp"
#include "LspTextEdit.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nenenib::core
{
// 補完の面に並べる候補 1 つ（ADR 0190 の決定 5・ADR 0169 の決定 5）。label は面に出す名前、detail
// は右に添える補足（無ければ空）、filter は接頭辞で絞る鍵、insert は確定で本文に入れる平文、range
// は LSP の `textEdit` の範囲（無ければ接頭辞を置き換える）、source は出どころ。本文の語は label と
// filter と insert が同じ語。snippet_stops は LSP のスニペット形式の候補の場所の列（insert の中の
// 位置・#2258）で、ほかの候補は値なし。additional_edits は確定で一緒に当てる LSP の
// `additionalTextEdits`（#2266・ほかの候補は空）。resolve_item は `data` を持つ LSP の項目の JSON
// のまま（`completionItem/resolve` で追加の編集を引く・#2270・ほかの候補は
// nullptr）。kind は面の行の頭の種類（#2337・LSP は completion_kind_of_lsp・本文の語は word・
// 自分で登録するスニペットは snippet）、documentation は LSP の `documentation` の
// まま（#2337）、note は答えが届いたときに completion_note_text が 1 回だけ作る説明の欄の字の列
// （面は参照で持つ・無ければ nullptr）。どの欄も単独で妥当な値なので
// 公開 aggregate（CPP-003）。
struct CompletionEntry
{
    std::string label;
    std::string detail;
    std::string filter;
    std::string insert;
    std::optional<LspRange> range;
    CompletionSource source;
    std::optional<std::vector<LspSnippetStop>> snippet_stops;
    std::vector<LspTextEdit> additional_edits;
    std::shared_ptr<const JsonValue> resolve_item;
    CompletionKind kind;
    CompletionDocumentation documentation;
    std::shared_ptr<const CompletionNoteText> note = {};
};
} // namespace nenenib::core
