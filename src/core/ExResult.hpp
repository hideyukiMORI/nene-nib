#pragma once

#include "DisplayForm.hpp"
#include "DisplayText.hpp"
#include "EditorSettings.hpp"
#include "ExClipboardRequest.hpp"
#include "ExDelmarksRequest.hpp"
#include "ExDisplayLanguageRequest.hpp"
#include "ExDocumentRequest.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExFailure.hpp"
#include "ExFormatRequest.hpp"
#include "ExGlobalRequest.hpp"
#include "ExLanguageRequest.hpp"
#include "ExLineRequest.hpp"
#include "ExLinesRequest.hpp"
#include "ExLspRequest.hpp"
#include "ExMapRequest.hpp"
#include "ExPaletteRequest.hpp"
#include "ExPreviewRequest.hpp"
#include "ExPrintRequest.hpp"
#include "ExRangeWalk.hpp"
#include "ExReadRequest.hpp"
#include "ExRootRequest.hpp"
#include "ExSubstituteRequest.hpp"
#include "ExSyntaxRequest.hpp"
#include "ExTabRequest.hpp"
#include "ExUnapplied.hpp"
#include "ExViewRequest.hpp"
#include "ExWindowCommand.hpp"
#include "ExWindowState.hpp"
#include "FilePath.hpp"
#include "FontFamilies.hpp"
#include "FontValueCandidates.hpp"
#include "PaneSizing.hpp"
#include "ThemeCatalog.hpp"
#include "TypingSoundMaterial.hpp"
#include "VimSearchHighlight.hpp"

#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{

// Ex の 1 命令の答え（ADR 0022）。settings は保存する設定、highlight は検索の当たりの強調、
// incsearch は入力中の当たりの preview の有無（ADR 0041 の決定 6）、tab はタブの命令（ADR 0057 の
// 決定 4）で、どれも「変わらない」ことを空で表す。写し先は controller の Ex の経路 1 か所だけ
// （ARC-004）。タブの命令の message は命令の完全な名前で、controller は画面に出さない（Vim も
// 成功した切り替えでは何も出さない）。palette は共通の一覧を開く要求（ADR 0064）。
// document は現在の文書への保存・終了（ADR 0066）。display は現在の文書の表示形式（ADR 0140 の
// 決定 3・設定に保存しない）。language は現在の文書の言語の選択か問い（ADR 0154 の決定 4・設定にも
// セッションにも保存しない）。syntax は現在の文書の構文の色の切り替えか問い（ADR 0156 の追補・
// 設定にもセッションにも保存しない）。line は範囲だけの行（`:N` `:$` `:+2` `:'a` `:1,3` `:.,.+N`
// `:'<,'>`・ ADR 0022 の追補 #847 / #1526 / #2048）で、番地を行に解いて `{N}G` と同じ着地へ置くのは
// engine。 clipboard は
// `:set clipboard=` の切り替えか問い（ADR 0051 の追補（#848）の決定 A・設定にもセッションにも
// 保存しない）。root は `:set root=.` の「アクティブな文書のフォルダをルートにする」
// 要求（ADR 0162 の決定 7）で、経路を解いて設定に載せるのは controller。lsp は `:set lsp`
// `:set nolsp` `:set lsp?` の要求（ADR 0160 の決定 7）で、設定の保存と言語サーバーの起動・停止は
// controller。
// map は Vim の `map` の Ex（`:nmap` 系・`:unmap` 系・`:let mapleader=`）の要求（ADR 0176 の
// 決定 6）で、設定を書き換えて保存するのは controller。
// format は現在の文書の保存の形（文字コードか改行）の選択か問い（ADR 0010 の追補 #1049 の決定 2・
// 設定にもセッションにも保存しない）。
// preview は `:preview full|side|off` と `:preview?` の要求（ADR 0155 の改訂 16）で、見せ方を置いて
// 答えるのは controller。
// print は `:hardcopy` の印刷の要求（ADR 0177 の決定 1）で、port を呼ぶのは controller。
// rechecks_window は値を置いた `:set` が Vim で窓の先頭を決め直す option か（ADR 0019 の #1524 の
// 追補）。Vim 9.1 で `P_RWIN` / `P_RBUF` / `P_RALL` を持つ option は、値が同じでも
// `check_redraw` → `changed_window_setting` が `VALID_TOPLINE` を落とす。問い（`set rnu?`）は
// 値を置かないので偽。表は ExResult.cpp の window_setting_names の 1 つで、Vim のモードで今の
// キャレットの決め直しを頼むのは controller。
// substitute は `:s` の族の 1 命令（ADR 0168 の決定 1）で、範囲を解いて本文を置き換えるのは engine
// の vim_substituted（controller は鍵と同じ写しの道で結果を写す）。lines は `:d` `:y` の 1 命令、
// global は `:g` `:g!` `:v` の 1 命令（ADR 0168 の段 3a）で、どちらも同じ写しの道で engine の
// vim_lines_edited と vim_global へ流す。
// display_language は `:set language=` と `:set language?` の要求（ADR 0123 の追補 2026-11-13 の
// 決定 8）で、設定の保存と OS の観測と解決は controller。
// wrapscan は `:set (no)wrapscan` の値（#1561・incsearch と同じく保存しない Vim の状態）。
// indent は `:set sw=` `et` `sr`（と長い名前）が置いた字下げの設定の既定（#2088・ADR 0196）、
// local_indent は `:setlocal` `:set` が置いた今の文書の上書き（#2463・保存しない）。写すのは
// controller。
// stopped は複数の引数の `:set` が途中で止まった理由（#1561）。Vim の do_set は左から順に置き、
// 誤りの引数で止まって前の分は残すので、ここまでの答えを写した後に controller が知らせて断る
// （再生を打ち切る）。1 つの引数の失敗は今までどおり expected の失敗。
struct ExResult
{
    std::optional<EditorSettings> settings;
    std::optional<VimSearchHighlight> highlight;
    std::optional<bool> incsearch;
    DisplayText message;
    std::optional<ExTabRequest> tab = std::nullopt;
    std::optional<ExPaletteRequest> palette = std::nullopt;
    std::optional<ExDocumentRequest> document = std::nullopt;
    std::optional<DisplayForm> display = std::nullopt;
    std::optional<ExWindowCommand> window = std::nullopt;
    // `:resize` と `:vertical resize`（ADR 0148 の 2026-11-22 の追補の決定 4）。
    std::optional<PaneSizing> resize = std::nullopt;
    std::optional<ExLanguageRequest> language = std::nullopt;
    std::optional<ExSyntaxRequest> syntax = std::nullopt;
    std::optional<ExLineRequest> line = std::nullopt;
    std::optional<ExClipboardRequest> clipboard = std::nullopt;
    std::optional<ExRootRequest> root = std::nullopt;
    std::optional<ExLspRequest> lsp = std::nullopt;
    std::optional<ExMapRequest> map = std::nullopt;
    std::optional<ExFormatRequest> format = std::nullopt;
    std::optional<ExPreviewRequest> preview = std::nullopt;
    std::optional<ExPrintRequest> print = std::nullopt;
    bool rechecks_window = false;
    std::optional<ExSubstituteRequest> substitute = std::nullopt;
    std::optional<ExLinesRequest> lines = std::nullopt;
    std::optional<ExGlobalRequest> global = std::nullopt;
    std::optional<ExDisplayLanguageRequest> display_language = std::nullopt;
    std::optional<bool> wrapscan = std::nullopt;
    std::optional<ExEvaluationFailure> stopped = std::nullopt;
    std::optional<VimIndent> indent = std::nullopt;
    // `:delmarks` の要求（#1932・ADR 0197 の決定 5）。マークを消すのは controller。
    std::optional<ExDelmarksRequest> delmarks = std::nullopt;
    // `:set restorewindow` `norestorewindow` の値（ADR 0199 の決定 10）。設定に載せず、window.v1 に
    // 書くのは controller。
    std::optional<bool> restore_window = std::nullopt;
    // 答えが 'restorewindow' の今の値を読んだか（`!` `inv` `?` `<` の形・ADR 0199 の 2026-12-06 の
    // 追補）。今の値は window.v1 にあるので、命令を実行する道の controller が読み直して評価し直す。
    bool reads_restore_window = false;
    // `:sp {file}` `:vs {file}` `:new {file}` `:vne {file}`
    // のファイル（#2191）。分けた後の操作中の枠で 開く（`:tabedit {file}` と同じ open_document の 1
    // 本）。解いて絶対のパスにするのは controller。
    std::optional<FilePath> window_path = std::nullopt;
    // `:set whichwrap=` の族が置いた 'whichwrap' の Vim の文字列（#2213 の段 1）。wrapscan と同じく
    // 保存しない窓の記憶で、写すのは controller。
    std::optional<std::string> whichwrap = std::nullopt;
    // 状態を見るだけの命令（`:reg` `:ju` `:changes` `:mes` `:f` `:as` `:pw`・#2193 の段 2）。
    // 一覧を開くのと 1 行の知らせを作るのは controller。
    std::optional<ExViewRequest> view = std::nullopt;
    // 受けたが効かない `:set` の引数（Inert と Reserved・#2336・ADR 0207 の決定 4）。知らせは
    // message に並び、`.nibrc` はこれを警告にする。
    std::vector<ExUnapplied> unapplied = {};
    // `:[line]r[ead] {file}`（#2320・#2193 の段 3）。ファイルを読んで復号するのは controller で、
    // 行を入れるのは engine の vim_lines_read（`:t` と同じ 1 回の効果）。
    std::optional<ExReadRequest> read = std::nullopt;
    // `:set (no)joinspaces` の値（#2367・D178）。wrapscan と同じく保存しない Vim の状態で、写すのは
    // controller。
    std::optional<bool> joinspaces = std::nullopt;
    std::optional<IndentOverride> local_indent = std::nullopt;
    // `:set typewriter` かその種類の名前をオンにした（ADR 0211）。音の入っていないビルドなら
    // controller がその旨を知らせる（値は settings に載って保存される）。
    bool asks_typing_sound = false;
};

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
evaluate_ex(std::string_view text, const EditorSettings &settings, Appearance system_appearance,
            const ThemeCatalog &themes = ThemeCatalog::builtins());
// 窓の状態（明暗と hlsearch・incsearch の今の値）を渡す形。上の形は明暗だけを渡し、hlsearch と
// incsearch は初期値として読む（#1525 のレビュー V-1552 の L4）。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
evaluate_ex(std::string_view text, const EditorSettings &settings, const ExWindowState &window,
            const ThemeCatalog &themes = ThemeCatalog::builtins());
// 評価が failure で断った行 text の、断る前に歩く範囲（#2343・Vim は命令を調べる前に範囲を歩く）。
// 検索も `;` も無い範囲・行として読めない文（invalid_text・too_long）は値なし。
[[nodiscard]] std::optional<ExRangeWalk> ex_refused_range(std::string_view text,
                                                          const ExEvaluationFailure &failure);
// prefix が `set guifont=` で始まるときだけ、fonts の名前を `set guifont=<名前>`
// の候補として後ろに足す （施主決定 D58）。`set fontsize=` で始まるときは段の格子（8〜40 の
// 0.5 pt 刻み・D121）を `set fontsize=<値>` の形で足す（ADR 0150 の 2026-12-01 の追補）。`set
// filetype=` `set ft=` で始まるときは言語の名前を 同じ形で足す（ADR 0154 の決定 4）。material
// は音が入っているビルドか（ADR 0211・入っていなければ `set typewriter` の族を並べない）。
[[nodiscard]] std::vector<std::string>
command_completions(std::string_view prefix, const ThemeCatalog &themes = ThemeCatalog::builtins(),
                    const FontFamilies &fonts = FontFamilies::none(),
                    TypingSoundMaterial material = TypingSoundMaterial::absent);
// 候補の全件。typed は面で打った字で、前方一致のときだけ当てる命令の名前（ExCommandCandidate）を
// ここで絞る。ほかの候補は絞らず、当てるのは面の部分列の照合（#2221）。
[[nodiscard]] std::vector<std::string>
ex_command_candidates(const ThemeCatalog &themes = ThemeCatalog::builtins(),
                      TypingSoundMaterial material = TypingSoundMaterial::absent,
                      std::string_view typed = {});
} // namespace nenenib::core
