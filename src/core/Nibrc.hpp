#pragma once

#include "Diagnostic.hpp"
#include "DiagnosticSeverity.hpp"
#include "DisplayLanguage.hpp"
#include "EditorSettings.hpp"
#include "ExAnswerKind.hpp"
#include "ExMapRequest.hpp"
#include "ExWindowState.hpp"
#include "NibrcChange.hpp"
#include "NibrcIssue.hpp"
#include "NibrcOverlay.hpp"
#include "NibrcProblem.hpp"
#include "NibrcProblemKind.hpp"
#include "NibrcRewrite.hpp"
#include "ThemeCatalog.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
// 手で書くカスタマイズのファイル `.nibrc` の中身の読み（ADR 0206・#2326 の段 1）。どれも純関数で、
// ファイルに触れない。文法は Ex の評価 evaluate_ex の 1 本（決定 4）。

// `.nibrc` で許す答えの形の表（決定 4）。許すなら値なし、断るなら問題の種類。「許す」を増やすときは
// ここに 1 行足す。
[[nodiscard]] std::optional<NibrcProblemKind> nibrc_refusal(ExAnswerKind kind) noexcept;

// 問題の重さ（誤りは Nib の中の保存を断り、警告は断らない・決定 6）。
[[nodiscard]] DiagnosticSeverity nibrc_problem_severity(NibrcProblemKind kind) noexcept;

// 問題の文（`ui_text` の行に名前・候補・上限・行を差し込む・CNF-016）。
[[nodiscard]] std::string nibrc_problem_text(const NibrcProblem &problem, DisplayLanguage language);

// 起動で重ねた後の 1 行（ADR 0206 の決定 6・#2373）。誤り（error）の行が無ければ値なし（警告は
// 起動では知らせない）。最初の誤りの行の番号とその文、ほかに飛ばした行の数（上限を超えて数だけ
// 数えた誤りも含む）を `ui_text` の行に差し込む。
[[nodiscard]] std::optional<std::string> nibrc_skipped_text(const NibrcOverlay &overlay,
                                                            DisplayLanguage language);

// Nib の中の保存を断る 1 行（ADR 0206 の決定 6・7・#2472）。誤り（error）が無ければ値なしで、
// 保存してよい（警告は断らない）。誤りの数・行の番号（先頭の 3 行・残りは `…`）・最初の誤りの文を
// 差し込む。ファイル全体の問題（行 0・大きすぎる）は行の番号の無い文にする。
[[nodiscard]] std::optional<std::string> nibrc_refused_text(const NibrcOverlay &overlay,
                                                            DisplayLanguage language);

// 最初の誤り（error）の行の番号（1 から・誤りが無いかファイル全体の問題なら 0）と、その行の頭
// （先頭の UTF-8 BOM は数えない）からのバイトの位置（#2472）。bytes は overlay を作った中身。
[[nodiscard]] std::pair<std::size_t, std::size_t>
nibrc_first_error(std::string_view bytes, const NibrcOverlay &overlay) noexcept;

// 重ねた結果の問題を、言語サーバーと同じ診断の部品（ADR 0161）の値へ写す 1 本（ADR 0206 の決定 6・
// #2443 の段 3a）。範囲は問題の範囲（overlay を作った本文の先頭からのバイト）のまま、重さは問題の
// 重さ、文は nibrc_problem_text（language の表の行）。順は問題の順（行の順）。上限を超えて数だけ
// 数えた問題は写さない（件数の `+` は呼び手が overlay.dropped から決める）。
[[nodiscard]] std::vector<Diagnostic> nibrc_diagnostics(const NibrcOverlay &overlay,
                                                        DisplayLanguage language);

// ファイルが nibrc_byte_limit を超えるときの 1 件（ファイル全体の問題・行 0・範囲は先頭の空・
// #2326）。重ねは全体を読まずにこれだけを置き、`.nibrc` のタブの診断も同じ 1 件にする（#2443）。
[[nodiscard]] NibrcIssue nibrc_too_large_issue();

// 「カスタマイズを開く」で `.nibrc` がどこにも無いときに開く雛形（#2443・採用案 §6 の段
// 3）。行の頭が
// `"` のコメントだけの行（説明 2 行と、例の 2 行）で、改行は CRLF（新しく作るファイルは Windows の
// 標準・採用案 §1.4）。どの行も重ねても何も変えない。
[[nodiscard]] std::string nibrc_template(DisplayLanguage language);

// UTF-16 か UTF-32 の BOM で始まる（#2373）。`.nibrc` は UTF-8 だけなので、行に分けずに 1 行で
// 知らせる（メモ帳の「Unicode」で保存したファイルが行ごとの誤りの山にならない・採用案 §1.4）。
[[nodiscard]] bool nibrc_wide_encoding(std::string_view bytes) noexcept;

// settings（settings.vN の値）と window（窓の記憶・OS の明暗・字体の一覧）の上に、行を上から順に
// 重ねる（決定 5）。各行は前の行まで重ねた値で評価する（`sw+=2` `ic!`
// が上の行の値を読む）。誤りの行 は重ねない（行の途中の引数で止まった `:set`
// も行ごと飛ばす）。window の字下げと 'whichwrap' は settings の値から始める（どちらも settings.v8
// の値の写し）。
[[nodiscard]] NibrcOverlay nibrc_overlay(std::string_view bytes, const EditorSettings &settings,
                                         const ExWindowState &window,
                                         const ThemeCatalog &themes = ThemeCatalog::builtins());

// 画面や `:set` で change.before から change.after
// へ変えた値を、その値を決めている最後の誤りの無い行の、その 引数の字だけで書き直した本文（決定
// 8・D173）。行の無い値は足さない。綴り（`so=` `ic`）は打った まま値だけを替え、真偽は `name` か
// `noname`、足し算の形（`ww+=h`）は `name=<全部>` に置き換える。
// コメント・空の行・順・BOM・改行・誤りの行・ほかの引数はバイトのまま。書き直す値が無ければ bytes
// のまま。map 系の行は右辺（と noremap の別）、`let mapleader` の行は値を替える（段 4・
// NibrcMapLines.hpp）。書いても after にならない行は書き直さず、kept に番号を入れる。
[[nodiscard]] NibrcRewrite nibrc_rewritten(std::string_view bytes, const NibrcChange &change,
                                           const ExWindowState &window,
                                           const ThemeCatalog &themes = ThemeCatalog::builtins());

// 設定の面の行（settings_rows の順）ごとの、値を決めている最後の誤りの無い行の番号（無ければ 0・
// D176 の (3)・段 4）。書き直しと同じ「決めている行」の 1 本で、`:h` つきの `guifont` の行は字の
// 大きさも決める。
[[nodiscard]] std::vector<std::size_t>
nibrc_settings_lines(std::string_view bytes, const EditorSettings &settings,
                     const ExWindowState &window,
                     const ThemeCatalog &themes = ThemeCatalog::builtins());

// 外す要求（`:nunmap jj`）の割り当てを決めている `.nibrc` の行の番号（無ければ 0・段 4）。行を
// 消さないので、呼び手は外さずに断る（採用案 §3.2）。
[[nodiscard]] std::size_t nibrc_mapping_line(std::string_view bytes, const ExMapRequest &request,
                                             const EditorSettings &settings,
                                             const ExWindowState &window);
} // namespace nenenib::core
