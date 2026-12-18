#pragma once

#include "AutosaveId.hpp"
#include "CompletionCandidate.hpp"
#include "CompletionEntry.hpp"
#include "CompletionNoteAnswer.hpp"
#include "Offset.hpp"
#include "UserSnippet.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nenenib::application
{
// 開いている補完の面の状態（ADR 0190 の決定 1・5・ADR 0169 の決定 3）。窓に 1 つで、持つのは
// controller（候補の列は大きいので、with_* のたびに写る EditorState には置かない・右クリックの
// メニューと同じ形）。
// - id は通し番号（LSP の要求の文脈 LspCompletionContext.session と比べる）、document は開いた
//   文書の退避番号、origin は語の頭（接頭辞の始まり・確定で置き換える範囲の始まり）。
// - by_hand は手で開いたこと（自動で開いた面は LSP の候補が当たるまで出さない）。
// - caret と revision は最後に絞ったときのキャレットと本文の改訂（変わったら絞り直す）。
// - server は LSP の候補（core::completion_entries_of の順）、words は本文の語（Vim の `complete`
//   の順）、words_collected は words を集めたこと。集めるのは面を開いたときと `isIncomplete` の
//   出し直しのときだけで、打っている間は持っている列を接頭辞で絞る（本文を打鍵ごとに走らない）。
// - entries は server ＋ words の列（同じ綴りは LSP の 1 つ）、shown は今の接頭辞に当たる entries
// の
//   位置、selected は shown の中の選んでいる行、first は面の窓の先頭（shown の中の位置）、detailed
//   は当たっている候補のどれかに補足があること。
// - awaiting は LSP の答えを待っていること、incomplete は最後の答えが `isIncomplete` だったこと
//   （次の打鍵で出し直す）、stepped は使う人が選ぶ行を動かしたこと（答えが届いたときに選んでいる
//   候補を保つ）。
// - requested は最後に LSP の要求を出したときの接頭辞（語の頭からキャレットまでの本文）。Vim の
//   INSERT で自動に開いた面の候補を engine の語に直すとき（vim_completion_text）に、答えの
//   `textEdit` の範囲と比べる要求の範囲を作る（#1962）。
// - snippets は自分で登録するスニペットの候補（ADR 0205 の決定 7・手で開いた通常モードの面だけ・
//   entries の中では server の後・words の前）、snippet_sources はその候補ごとの snippet_book
//   の中の 位置、snippet_book
//   は面を開いたときに借りた読んだ列（読み直されても面の間は同じ列を引く）。
// - triggered は打鍵で自動に開いた面（triggerCharacters）であること。Vim の INSERT で Ctrl-n から
//   engine の補完へ移った後（by_hand が立つ）も立ったままで、確定の鍵（Enter・Tab）と録画の形を
//   決める（#1971・ADR 0190 の 2026-11-24 の追補）。名前の打ち始めで開いた面（word_start）も
//   立つ（同じ自動の面の形・ADR 0200 の決定 7）。
// - word_start は名前の打ち始めで開いた面（#2257）。打った語と同じ綴りの候補 1 つだけになったら
//   出さない（spelled_out）。
// 公開 aggregate（CPP-003）。
struct CompletionSession
{
    std::uint64_t id;
    AutosaveId document;
    core::Offset origin;
    bool by_hand;
    core::Offset caret;
    std::size_t revision;
    std::vector<core::CompletionEntry> server = {};
    std::vector<core::CompletionCandidate> words = {};
    bool words_collected = false;
    std::vector<core::CompletionEntry> entries = {};
    std::vector<std::size_t> shown = {};
    std::size_t selected = 0;
    std::size_t first = 0;
    bool detailed = false;
    bool awaiting = false;
    bool incomplete = false;
    bool stepped = false;
    std::string requested = {};
    bool triggered = false;
    bool word_start = false;
    // 打ち始めの面の手元の行が打った語と同じ綴りの 1 つだけか（spelled_out の結果・lives が開く所と
    // 意図の出口で置く・#2257）。
    bool spelled = false;
    std::vector<core::CompletionEntry> snippets = {};
    std::vector<std::size_t> snippet_sources = {};
    std::shared_ptr<const std::vector<core::UserSnippet>> snippet_book = {};
    // 最後に絞った打った分（narrow の typed・面の行の当たった字を求める・#2337）。
    std::string narrowed = {};
    // 選んだ行の説明の resolve に届いた答え（#2347・答えか誤りが届いた行だけ・届いた順）。
    std::vector<CompletionNoteAnswer> noted = {};
};
} // namespace nenenib::application
