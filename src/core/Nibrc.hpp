#pragma once

#include "DiagnosticSeverity.hpp"
#include "DisplayLanguage.hpp"
#include "EditorSettings.hpp"
#include "ExAnswerKind.hpp"
#include "ExWindowState.hpp"
#include "NibrcChange.hpp"
#include "NibrcOverlay.hpp"
#include "NibrcProblem.hpp"
#include "NibrcProblemKind.hpp"
#include "ThemeCatalog.hpp"

#include <optional>
#include <string>
#include <string_view>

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
// のまま。map の行はまだ書き直さない（段 4）。
[[nodiscard]] std::string nibrc_rewritten(std::string_view bytes, const NibrcChange &change,
                                          const ExWindowState &window,
                                          const ThemeCatalog &themes = ThemeCatalog::builtins());
} // namespace nenenib::core
