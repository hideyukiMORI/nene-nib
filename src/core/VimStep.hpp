#pragma once

#include "CompletionDirection.hpp"
#include "ExGlobalRequest.hpp"
#include "ExLineRequest.hpp"
#include "ExLinesRequest.hpp"
#include "ExRangeWalk.hpp"
#include "ExReadRequest.hpp"
#include "ExSubstituteRequest.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Selection.hpp"
#include "SubstituteAnswer.hpp"
#include "VimChangeMark.hpp"
#include "VimCommandMotion.hpp"
#include "VimCompletionOffer.hpp"
#include "VimCount.hpp"
#include "VimEditorView.hpp"
#include "VimEffect.hpp"
#include "VimKey.hpp"
#include "VimLastVisual.hpp"
#include "VimLinesLeft.hpp"
#include "VimMarks.hpp"
#include "VimMode.hpp"
#include "VimRepeatFailure.hpp"
#include "VimRowRequest.hpp"
#include "VimSearchNotice.hpp"
#include "VimState.hpp"
#include "VimWantedColumn.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 1 つの鍵の結果。次の状態と、application が本文へ写す効果 1 つ（ADR 0012 の決定 2）。
struct VimStep
{
    VimState next;
    VimEffect effect;
    // 検索が残した報せ（ADR 0032 の決定 5）。折り返しは効果と同時に出るので効果の選択肢では
    // なく、1 打鍵の結果に添える値である。controller が command_message へ写す。
    std::optional<VimSearchNotice> notice = std::nullopt;
    // 鍵が閉じた失敗（ビープ）で終わったか（ADR 0046 の決定 3）。再生（`.` と `@`）の中なら
    // controller が残りの鍵を捨てる。打った鍵では何もしない（本文も状態も効果のとおり）。
    std::optional<VimRepeatFailure> failure = std::nullopt;
    // `"+` `"*` へ書いた本文と、`:set clipboard=unnamed` でレジスタを選ばずに無名へ書いた本文
    // （ADR 0051 の決定 6・追補（#848）の決定 C）。engine の値のまま（本文は LF・種類つき）で、
    // controller が文書の改行に直して ClipboardPort へ出す。状態の欄には置かない。
    std::optional<VimRegister> clipboard = std::nullopt;
    // u と Ctrl-r の戻り先（ADR 0052 の決定 7）。Vim のオペレータが範囲の先頭へ動いてから保存する
    // のと同じに、controller は効果を写す前にキャレット（選択は畳む）をここへ置く。空はいまの
    // キャレットのまま。書くのはオペレータと VISUAL の d x c r（決定 8〜10）。
    std::optional<Offset> restore = std::nullopt;
    // 必要な行の文字組みを値で要求する。同じ状態と鍵で解決し直すまで効果は適用しない。
    std::optional<LineNumber> layout_request = std::nullopt;
    // 行の中の画面行を値で要求する（ADR 0144 の決定 2）。layout_request と同じ往復で、controller が
    // VimRowSpan を VimLayoutView.spans に積んで同じ鍵を流し直す。ほかの要求と同時には立てない。
    std::optional<VimRowRequest> row_request = std::nullopt;
    // 表示領域を値で要求する（ADR 0129 の決定 1）。立てた step は効果なし・状態そのままで、
    // controller が viewport を渡して同じ鍵を流し直す。layout_request と同時には立てない。
    bool viewport_request = false;
    // マークの新しい値（ADR 0152 の決定 2）。`m` と飛ぶ鍵（前の位置）が置く。controller は効果を
    // 写す前に文書へ置き、写した編集が行をずらしたら marks_adjusted で直す（決定 6）。
    std::optional<VimMarks> marks = std::nullopt;
    // INSERT を抜けた位置（`'^`・ADR 0152 の追補・#1039）。効果を写した後のキャレットから同じ行を
    // 右へ何バイトかで表す（Esc が 1 文字左へ戻した分・戻らなければ 0）。回数の繰り返しを入れた
    // 後ろにもなる（Vim の b_last_insert は繰り返しの後のカーソル・実測）。写した編集の後の位置
    // なので marks には入れず、controller が効果を写した後のキャレットから文書のマークへ置く
    // （CRLF の文書で入れた本文の改行が長くなっても同じ行の中の差は変わらない）。
    std::optional<std::size_t> insert_left = std::nullopt;
    // VISUAL の `p` `P` の後の前の選択（`gv`・ADR 0018 の追補 #1418）。Vim の nv_put_opt は貼った
    // 後に b_visual の両端を貼った本文の両端（b_op_start・b_op_end）へ置き直す。写した編集の後の
    // 位置なので marks には入れず、controller が効果を写した後に文書の前の選択へ置く
    // （insert_left と同じ形・行のずれは掛けない）。
    std::optional<VimLastVisual> visual_after = std::nullopt;
    // 鍵が Vim の undo の単位を作ったか・本文を変えたと数えるか（ADR 0181 の決定 1・2）。空は
    // Vim が u_save を呼ばない鍵。本文を置き換える編集の効果（vim_replaces_text）を返す step は
    // 必ず changed で、vim_step の出口の 1 か所（change_marked）が立てる。編集を返さずに印だけを
    // 持つ形（U だけの saved_only と、範囲が空の U ＋ C）は、効果を作る所が立てる。controller は
    // 編集の効果が無い印から「空の単位」を履歴に積み（決定 3）、`'.` は changed のときだけ置く
    // （決定 5）。失敗（failure）と同時に立つこともある（空のレジスタの `p`・決定 7）。changed の
    // 印は Vim が changed_* に渡した位置を持つ（追補 #1374）。位置は既定で効果の置き換えの始まり
    // （change_marked）で、矩形の効果は Vim の op_* の式を作る所が書く。
    std::optional<VimChangeMark> change = std::nullopt;
    // 鍵の中で Vim の edit() が先頭を確かめたカーソル（ADR 0019 の追補 #1374）。NORMAL の `r<CR>`
    // は nv_replace が del_chars の後に改行と Esc を積んで invoke_edit を呼び、edit()
    // は改行を入れる 前に update_topline を流す（edit.c「May need to adjust w_topline to show the
    // cursor.」）。 controller は鍵の終わりの追従の前に、ここで先に 1 回追従する。ほかの鍵は空。
    std::optional<TextPosition> edit_topline = std::nullopt;
    // 鍵が全部の行を消したか（ADR 0188 の決定 3 (a)）。none のとき controller は eol の文書の最後の
    // 改行も消して空の本文にする（旗は立ったまま）。立てるのは行を消す効果を作る 2 か所（Ex の `:d`
    // と行単位の `d` の removed_exactly）で、1 行目から最後の行までを消したと行で決める。none
    // の鍵は changed の印も持つ（Vim の del_lines の changed_lines・出口の lines_emptied）。
    VimLinesLeft lines_left = VimLinesLeft::some;
    // Ex の番地が探した打ったパターン（`:/pat/d`・Vim の SEARCH_HIS・#2084）。controller が検索の
    // 履歴に足す。番地に検索の無い鍵と命令は空。
    std::vector<std::string> searched = {};
};

// 効果が本文を置き換えるか（ADR 0181 の決定 2）。範囲も本文も空の置き換え・行の無い矩形は
// 置き換えない。同じ本文への置き換え（同じ文字への `r`）は置き換える。
[[nodiscard]] bool vim_replaces_text(const VimEffect &effect) noexcept;

// 入力行の取消のあとの状態（ADR 0032 の決定 1）。保留中のオペレータと回数と組み立て中の
// 鍵を捨て、モードと直前の変更は保つ。何を捨てるかを決めるのは engine の側である（ARC-004）。
[[nodiscard]] VimState vim_cancelled_input(const VimState &state);

// 外から割り込まれたあとの状態（Issue #92）。クリック・Ctrl+Z / Ctrl+Y・全選択・engine を
// 通らない編集のあとでは、組み立て中の入力（INSERT の入力記録・組み立て中の `.` の記録・
// 保留オペレータ・回数・次キー待ち）はどれも engine の外の出来事を織り込めないので捨てる。
// モード・直前の変更・検索と文字検索の記憶は保つ。何が割り込みかを決めるのは呼ぶ側だが、
// 何を捨てるかを決めるのは engine の側である（ARC-004）。オペレータ待ちの `:` `/` の入力行を
// 確定の外で離れたとき（Ctrl+P・クリック・タブの切り替え）もこれで捨てる（欲しい列は保つ・
// ADR 0022 の追補 #1549）。INSERT の `Ctrl-o` の印も捨てる（ADR 0182 の決定 8）。
[[nodiscard]] VimState vim_interrupted(const VimState &state);

// オペレータ待ちの `:` の命令が断られたか、跳ばない命令が窓の要求を立てたときに、保留の
// オペレータを捨てた状態（Vim の clearop / clearopbeep・ADR 0022 の追補 #1549 と #1569）。
// 割り込みと同じ組み立て中の入力を捨て、INSERT の `Ctrl-o` の印は残す（Vim の clearopbeep は
// restart_edit を消さないので、Ex の行の後に INSERT へ戻る）。
[[nodiscard]] VimState vim_operator_cleared(const VimState &state);

// 保留のオペレータが、範囲の端が字の途中にあるとき字を割るか（Vim の d c y は端をバイトで切り、
// 不正な UTF-8 を作る）。オペレータ待ちの `:s` の起点が置換の後で字の途中に落ちたとき、真なら
// Nib は字を割らずにオペレータを捨て、偽なら起点を次の code point の境目へ切り上げて渡す（> < は
// 行単位で桁が効かず、g~ gu gU は跨いだ字を起点が終わりなら含め始まりなら外す・#1683 の
// Vim 9.1 の実測）。保留が無ければ偽。
[[nodiscard]] bool vim_pending_splits_characters(const VimState &state) noexcept;

// タブを切り替えたあとの状態（ADR 0056 の決定 4）。割り込みと同じく組み立て中の入力を捨て、
// モードは NORMAL へ戻し、文書ごとの値（欲しい列と 'scroll'）は相手の文書の値に置き換える。
// レジスタ・マクロ（録画中の録画も）・直前の検索と文字検索・`.` の直前の変更・hlsearch と
// incsearch は窓全体で 1 つなので保つ。何を捨てるかを決めるのは engine の側である（ARC-004）。
[[nodiscard]] VimState vim_switched_document(const VimState &state,
                                             std::optional<VimWantedColumn> wanted_column,
                                             std::optional<VimCount> scroll_lines);

// 名前つきレジスタへ本文を置いたあとの状態（ADR 0048 の決定 6・`:let @a = "…"` に当たる）。
// 名前の a〜z は置き換え、A〜Z は録画の追記と同じ規則で繋ぎ（本文の末尾の改行の手前・種類は
// 保つ）、`0`〜`9` と `-` は置き換え（ADR 0050 の決定 7）、ほかの名前は状態を変えない。
[[nodiscard]] VimState vim_register_stored(const VimState &state, char name,
                                           const VimRegister &value);

// 録画中なら打った鍵 keys を state のマクロの録画にその場で積む（Vim の gotchars は打った鍵だけを
// 録る・ADR 0176 の追補 33・#1312）。controller が `map` の表に当たった単位の左辺を、録画が単位の
// 前に立っていて右辺の最初の鍵の後にも立っているときに積む（追補 32）。engine の録画（vim_step に
// 届いた打った鍵）も同じ 1 本を通る。録画していなければ何も変えない。
void vim_macro_typed(VimState &state, std::span<const VimKey> keys);

// 鍵 key を流す直前に OS のクリップボードを読むか（ADR 0051 の決定 3 と追補（#848）の決定 D）。
// `"+` `"*` を選んでいるか、`@` の次の名前を待っている（`q` の待ちは含めない）か、INSERT の
// `Ctrl-r` の次の鍵が `+` `*` のとき（#1040・ほかの名前では読まない）真で、
// vim_reads_unnamed_clipboard が真のときも真。controller は vim_step を呼ぶ直前にこれを見て、
// 真なら 1 回読んで写しを置く。何が読む状態かを決めるのは engine の側である（ARC-004）。
[[nodiscard]] bool vim_reads_clipboard(const VimState &state, const VimKey &key) noexcept;

// 名前が `+` か `*`（OS のクリップボード・ADR 0051 の決定 1）か。入力行の `Ctrl-R {name}`
// （#2192）では、真なら controller が読む直前に vim_clipboard_loaded で写しを置く。
[[nodiscard]] bool vim_register_names_clipboard(char32_t name) noexcept;
// 入力行の `Ctrl-R {name}`（Vim の c_CTRL-R・#2192）が差し込む本文。名前 → 選択は INSERT の
// `Ctrl-r` と同じ register_selection_of、読みは register_read の 1 本（ADR 0050）。名前に
// ならない鍵は値なし、空のレジスタは空の文字列。file_name は `"%` の本文（VimEditorView.file_name
// と 同じ綴り・#769）。
[[nodiscard]] std::optional<std::string>
vim_register_text_of(const VimState &state, std::string_view file_name, char32_t name);

// 鍵 key を engine が回数の続きの桁として読む `0` か（Vim の no_zero_mapping・ADR 0176 の追補 30・
// #1311）。NORMAL・VISUAL・オペレータ待ちで 1 鍵の引数を待たず、回数が値を持つ間の `0` だけが
// 真（回数の先頭の `0` は行頭へ・オペレータの後の回数は別に数える）。表を引く側
// （vim_map_mode_of）はこれを見て、回数の続きの `0` を表で引かない。
[[nodiscard]] bool vim_continues_count(const VimState &state, const VimKey &key) noexcept;

// 読んだ本文を無名へ置く側か（追補（#848）の決定 D）。`:set clipboard=unnamed` で、レジスタを
// 選ばず・オペレータも次の鍵の待ちも無い NORMAL と VISUAL の `p` `P`（回数の後でも・#1418・
// 矩形は #1461）のとき真。
// 真なら controller は vim_unnamed_loaded、偽なら vim_clipboard_loaded で置く（2
// つの側は重ならない）。
[[nodiscard]] bool vim_reads_unnamed_clipboard(const VimState &state, const VimKey &key) noexcept;
// Ex の `:pu` を流す直前に、`p` と同じく OS のクリップボードを無名へ置くか（Vim の ex_put の do_put
// の adjust_clip_reg・#2193 のレビュー m5）。`:set clipboard=unnamed` で、`:pu` がレジスタを
// 名指さないとき真。真なら controller は vim_unnamed_loaded で置く（名指しの `"+` `"*` は
// vim_register_names_clipboard の側）。
[[nodiscard]] bool vim_put_reads_unnamed_clipboard(const VimState &state,
                                                   std::optional<char> register_name) noexcept;

// `"+` `"*` の写しを置いたあとの状態（ADR 0051 の決定 3）。写しを置くだけで、ほかは変えない。
// 写しを置く口はこの 1 本（vim_register_stored は `+` `*` を受けない）。
[[nodiscard]] VimState vim_clipboard_loaded(const VimState &state, VimRegister value);

// 打って確定した Ex の行を `":` に置いた後の状態（Vim の last_cmdline・#2192）。controller が Ex の
// 行を履歴に足す 1 か所（打った鍵があるときだけ）から呼ぶ。空の行は置かない（Vim も空の行では
// 変えない）。
[[nodiscard]] VimState vim_command_line_remembered(const VimState &state, std::string line);

// OS の本文で無名レジスタの写しを置き換えたあとの状態（追補（#848）の決定 D・G）。読んだ本文が
// 今の無名の OS
// の形（vim_clipboard_text_of）と同じなら、自分が書いた本文として無名を種類ごと残す。`"0`〜`"9`
// `"-` 名前つき・`last_macro` は変えない。読めなかった・空の本文は空のレジスタとして置く。
[[nodiscard]] VimState vim_unnamed_loaded(const VimState &state, VimRegister value);

// 鍵 key が INSERT の補完を始めるか（#1845・ADR 0169 の決定 3）。向きを返すのは、INSERT で
// 1 鍵の引数を待たず、補完が開いていないときの `Ctrl-n`（forward）と `Ctrl-p`（backward）だけ。
// controller は vim_step を呼ぶ直前にこれを見て、向きがあれば候補の列をその向きで作り、
// vim_completion_offered で置く（`"+` の写しと同じ形・ADR 0051）。何が始める鍵かを決めるのは
// engine の側である（ARC-004）。
[[nodiscard]] std::optional<CompletionDirection> vim_starts_completion(const VimState &state,
                                                                       const VimKey &key) noexcept;

// 補完の候補の写しを置いたあとの状態（#1845）。写しを置くだけで、ほかは変えない。写しは次の
// vim_step の出口で消える。
[[nodiscard]] VimState vim_completion_offered(const VimState &state, VimCompletionOffer offer);

// 開いている補完の候補の列を入れ替えたあとの状態（#1845・言語サーバーの答えが後から届いたとき・
// ADR 0190 の決定 5）。選んでいる語は本文に入っているので動かさず、新しい列の中の同じ綴りの位置を
// 選び直す（元の接頭辞を選んでいれば元の接頭辞のまま）。新しい列に選んでいる語が無ければ何も
// 変えない。補完が開いていなければ何も変えない。
[[nodiscard]] VimState
vim_completion_reoffered(const VimState &state,
                         std::shared_ptr<const std::vector<std::string>> words);

// 開いている補完の index 番目の候補を入れて確定する 1 歩（#1845・補完の面の行のクリック・ADR 0190
// の決定 5）。効果は語の頭からキャレットまでをその語に置き換える 1 つ（INSERT の 1 単位に吸収）で、
// 補完を閉じ、鍵で選んで確定したときと同じに `.` の記録と回数の鍵の列に打った本文として足す。
// 鍵ではないのでマクロの録画には積まない。補完が開いていないか index が列の外なら何もしない。
[[nodiscard]] VimStep vim_completion_chosen(const VimState &state, const VimEditorView &view,
                                            std::size_t index);

// 穴埋めの「まだ触っていない場所」の既定の字を消す 1 歩（#2258・ADR 0200 の 2026-12-11 の追補）。
// 使う人が INSERT でその場所の最初の字（か Backspace / Del）を打ったとき、controller が鍵の前に
// 流す。補完の確定（vim_completion_chosen）と同じく鍵ではない出どころで、効果は範囲を消す 1 つ
// （INSERT の 1 単位に吸収）。`.` の記録とマクロの録画には積まない（`.` は打った字だけを繰り返す・
// 限界）。INSERT でない・範囲がキャレットから始まらない・空・本文の外なら何もしない。
[[nodiscard]] VimStep vim_snippet_field_cleared(const VimState &state, const VimEditorView &view,
                                                OffsetRange range);

// 開いている補完を確定して閉じたあとの状態（#1845）。本文は選んでいた語のままで、鍵で確定した
// ときと同じに、選んでいた語を打った本文として `.` の記録と回数の鍵の列に足す。engine の外の
// 出来事で面を閉じるとき（ホイール・窓の非アクティブ・面の意図など）に controller が呼ぶ。候補の
// 写しも消す。開いていなければ何も変えない。
[[nodiscard]] VimState vim_completion_settled(const VimState &state);

// 開いている補完を key の前に確定する鍵か（補完の鍵 Ctrl-n Ctrl-p Ctrl-e Ctrl-y でない鍵・
// vim_step が鍵の前に確定するのと同じ判定・#1971）。補完が開いていなければ偽。
[[nodiscard]] bool vim_completion_ends(const VimState &state, const VimKey &key) noexcept;

// 開いている補完の index 番目の候補（index が無ければ選んでいる候補）で確定したときに、`.` の記録
// と同じく打った本文として足す鍵の列（元の接頭辞と違う分の Backspace と語の残り・#1971）。
// controller が打鍵で自動に開いた面の確定をマクロの録画に打った本文として積むときに読む。補完が
// 開いていない・index が列の外・元の接頭辞を選んでいるなら空。
[[nodiscard]] std::vector<VimKey> vim_completion_typed(const VimState &state,
                                                       std::optional<std::size_t> index);

// 検索の入力行が開いているあいだの回数（`2/be` の 2・`d2/` なら積）。確定の鍵が engine の中で
// 使う回数と同じ値で、incsearch の preview と Ctrl-G / Ctrl-T が同じ回数で探すために読む
// （ADR 0043 の決定 1・2）。
[[nodiscard]] std::size_t vim_search_count(const VimState &state) noexcept;

// 表示領域を読む口の 1 本（ADR 0129 の決定 1）。画面を読む鍵（vim_reads_viewport）は入口で
// 無ければ viewport_request を立てて返るので、読む所へ来るときは値がある。無い値は読まれない。
[[nodiscard]] VimViewport vim_viewport_of(const VimEditorView &view) noexcept;

// 範囲だけの Ex の行（`:N` `:$` `:+2` `:'a` `:1,3` `:1 2` `:.,.+N`）の着地（ADR 0022 の追補・
// Issue #847 / #2048）。番地を行に解き（最後の番地の行・本文の行数を超えたら最後の行・0 は 1 行目・
// 負は E16・マークが無ければ E20・逆向きは問わない・Vim の ex_range_without_command）、鍵の
// `{N}G` と同じ着地の 1 本（document_last）を通るので、最初の非空白・欲しい列は `G`
// と同じに決まる。 Vim 9.1 の `:N` は jump ではないので、`G` と違って `''`
// に前の位置を置かない（`:+2` `:'a` `:1,3` も同じ・実測）。断りは報せと
// refused（再生を打ち切る）で、キャレットは動かない。 鍵ではないので `.`
// とマクロの記録には積まない。controller は鍵と同じ写しの道で結果を写す。
[[nodiscard]] VimStep vim_line_jumped(const VimState &state, const VimEditorView &view,
                                      const ExLineRequest &request);

// 断られた Ex の行（知らない命令・範囲を取らない命令・引数の余り・読めないファイル）の範囲だけを
// 歩く 1 歩（#2343・Vim の do_one_cmd は parse_cmd_range の後で命令を断る）。歩けたら失敗なしで、
// 断りを知らせるのは controller。歩けなければ E486 E20 などの報せと refused。
[[nodiscard]] VimStep vim_range_walked(const VimState &state, const VimEditorView &view,
                                       const ExRangeWalk &walk);

// オペレータ待ちの `:` の確定（ADR 0022 の追補 #1549・Vim の nv_colon）。Ex
// の命令が動かしたキャレット までを文字単位の exclusive
// な移動として保留のオペレータを閉じる。行き先は motion.line があれば
// `:N` と同じ着地（vim_line_jumped と同じ document_last・行に解けなければオペレータを捨てて
// 断る）、無ければ今のキャレット（空の範囲・`d` は
// 何も消さず `c` は INSERT へ入り `y` は空を取る・Vim の実測）。範囲は exclusive の言い換え（行頭で
// 終わる範囲は行単位か前の行の末尾まで）を検索の後ろのオペレータと同じ 1 本で通る。`.` の記録は
// `:` までの記録に motion.typed の文字と `<CR>` を足した鍵の列（Vim の repeat_cmdline）で、再生は
// 同じ入力行の口を通る。マクロの録画には積まない（#1528）。保留のオペレータが無ければ何もしない。
[[nodiscard]] VimStep vim_command_operated(const VimState &state, const VimEditorView &view,
                                           const VimCommandMotion &motion);
// Ex の `:s` の族（`:s` `:&` `:~`）と NORMAL の `&` `g&` の唯一の入口（ADR 0168 の決定
// 1〜5）。範囲を 行に解き（E16 E20 E493）、前の置換と前のパターンを引き（E33 E35）、置換の本体
// substituted の 行ごとの編集を VimReplaceBlock の 1 つの効果（undo 1
// 単位）で返す。前の置換と直前の検索を覚え、
// `''` に置換の前のキャレットを置き、キャレットは最後に置き換えた行の最初の非空白。当たりが無ければ
// E486（`e` なら何もしない）。`n` は数えるだけで報せを出す。鍵ではないので `.` とマクロの記録には
// 積まない。controller は鍵と同じ写しの道で結果を写す。
[[nodiscard]] VimStep vim_substituted(const VimState &state, const VimEditorView &view,
                                      const ExSubstituteRequest &request);
// `:s///c` の問いへの 1 つの答え（ADR 0168 の決定 6・段 2a）。vim_substituted が返した問いの値と
// 答えから、置く当たり（いまの本文の座標）・キャレット・続けて問う値を VimConfirmSubstitute
// で返す。`y` は置いて次へ（キャレットは置いた本文の終わりの行の頭・Vim の do_sub）、`n` は
// 飛ばして次へ、`l` は置いて終え、`a` は残りを全部置いて最後に置き換えた行の最初の非空白へ、
// `q` は置かずに終える（キャレットは問うていた当たり）。次の当たりが無ければ終える。終えるときは
// 置いた数が 3 つ以上なら報せを添え、置いた分の undo の戻り先を返す。鍵ではないので `.` と
// マクロの記録には積まない。
[[nodiscard]] VimStep vim_substitute_answered(const VimState &state, const VimEditorView &view,
                                              const SubstituteAnswer &answer);

// Ex の `:[range]d [x] [count]` と `:[range]y [x] [count]` の 1 歩（ADR 0168 の決定 1・5・段 3a）。
// 範囲を行に解き（`:s` と同じ vim_ex_lines の 1 本・E16 E20 E493）、行単位の値をレジスタの書き手
// （registers_written）へ渡す。`:d` は行を 1
// つの編集で消し、キャレットは消した行の次の行（最後の行を
// 消したなら新しい最後の行）の最初の非空白、`''` は前のキャレット、undo の戻り先は最初に消した行の
// 最初の非空白（Vim 9.1 の実測）。`:y` はキャレットを動かさない。回数 0 は E939。3 行を超えれば
// N fewer lines / N lines yanked を報せる。鍵ではないので `.` とマクロの記録には積まない。
[[nodiscard]] VimStep vim_lines_edited(const VimState &state, const VimEditorView &view,
                                       const ExLinesRequest &request);

// Ex の `:[line]r[ead] {file}` の 1 歩（#2320・#2193 の段 3）。body は controller が読んで復号し、
// LF に写したファイルの本文（空なら何もしない）。行き先の行の下（0 は 1 行目の上）へ 1 回の効果で
// 入れ、キャレットは入れた最初の行の最初の非空白、undo の戻り先は `:t` と同じ規則（窓の Vim 9.1 の
// 実測）。文書の上限を超えるなら too_large。
[[nodiscard]] VimStep vim_lines_read(const VimState &state, const VimEditorView &view,
                                     const ExReadRequest &request, std::string_view body);

// Ex の `:[range]g/{pat}/{cmd}` `:g!` `:v` の 1 歩（ADR 0168 の決定 5・段
// 3a）。範囲（既定は全体）の 行を 1 回走って当たる（`:v` は当たらない）行の集合を決め、`:d`
// はその行を 1 つの編集で消し、
// `:s` の族は置換の本体を集合の行に 1 回だけ流す（undo 1 単位）。パターンは直前の検索と置換の
// パターンになる。当たる行が無ければ報せだけでエラーにしない（Vim の smsg・実測）。
[[nodiscard]] VimStep vim_global(const VimState &state, const VimEditorView &view,
                                 const ExGlobalRequest &request);

// 本文のダブルクリック・トリプルクリックの VISUAL（#1250・ADR 0056 の決定 9
// の追補）。鍵ではないので
// `.` とマクロの記録には積まない（gvim の do_mouse が Visual を直に始めるのと同じ）。待ち・回数・
// オペレータ・レジスタの名指しは捨て、INSERT は回数の反復なしで離れ（vim_interrupted と同じ
// 捨て方）、前が VISUAL なら前の選択（`gv`）を鍵と同じ 1 か所で覚える。効果は VimSelect で、
// selection は VISUAL の選択（caret は含む側の端）、mode は visual か visual_line。
[[nodiscard]] VimStep vim_pointer_selected(const VimState &state, const VimEditorView &view,
                                           Selection selection, VimMode mode);

// 本文のドラッグと Shift+クリックの VISUAL（#2188）。vim_pointer_selected
// と同じく鍵ではなく、待ち・ 回数・オペレータ・レジスタの名指しを捨てる。VISUAL
// の間は前の選択（`gv`）を覚えずに選択と種類を 置き直し、INSERT からは `Ctrl-o` と同じ印を立てて
// VISUAL に入る（操作の後に INSERT へ戻る・ Vim の do_mouse の stuffcharReadbuff(Ctrl_O)）。mode は
// visual・visual_line・visual_block。
[[nodiscard]] VimStep vim_pointer_extended(const VimState &state, const VimEditorView &view,
                                           Selection selection, VimMode mode);

// INSERT の `Ctrl-o` の印で INSERT を始め直す（ADR 0182 の決定 2・8）。印が無ければ何も変えない。
// controller は印が due になった鍵の効果を写した後（キャレットは NORMAL
// の寄せの後）と、印を待つ間に 開いた入力行を閉じた後（Ex
// の評価・検索の取消）とクリックの後に呼ぶ。何を始め直すか（位置の 規則・`i` と同じ入口・`.`
// の記録の印）を決めるのは engine である（ARC-004）。
// command_caret は命令の効果を写した後で NORMAL の寄せの前のキャレット（Vim は restart_edit の間
// それが行の内容の終わりにいてよい・決定 2）。engine の外の命令の後は今のキャレット。
[[nodiscard]] VimStep vim_restarted_insert(const VimState &state, const VimEditorView &view,
                                           Offset command_caret);

// INSERT の `Ctrl-o` の命令を待つ間か（印が waiting か due・ステータスの `(insert)`・ADR 0182 の
// 決定 9）。始め直した INSERT と印の無い状態は偽。
[[nodiscard]] bool vim_insert_paused(const VimState &state) noexcept;

// 印が INSERT の外で命令を待っているか（vim_insert_paused のうち INSERT でない間・#2241）。
// `<C-o>` の命令の INSERT（`<C-o><C-v>I`・再生の `<C-o>c`）は打っている最中で、鍵を待たない。
// 「使う人が途中か」（vim_waits_for_key）と入力行の取消（settle_vim_line）が読む 1 本。
[[nodiscard]] bool vim_command_paused(const VimState &state) noexcept;

// 命令が終わって始め直す時が来たか（印が due・決定 2）。controller は鍵の効果を写した後にこれを
// 見て vim_restarted_insert を呼ぶ（`.` の再生の鍵が残る間は呼ばない・Vim の stuff_empty()）。
[[nodiscard]] bool vim_insert_restart_due(const VimState &state) noexcept;

// INSERT の `Ctrl-r` が 'expandtab' か 'softtabstop' の下で本文を入れる切れ目（#1991 のレビュー
// 2 回目の m2）。Tab と改行は 1 つずつ、その間の文字の連なりは 1 つにまとめる（本文の写しを編集する
// 回数を、本文の長さではなく Tab と改行の数に比例させる）。切れを順につなぐと本文に戻る。
[[nodiscard]] std::vector<std::string_view> vim_register_typed_pieces(std::string_view body);

// Vim エンジンの鍵の唯一の入口（ARC-001）。純関数で、時刻・OS・スレッドを持たない（ARC-007）。
// 本文・選択・表示領域を 1 回だけ借用する（ADR 0019 の決定 1）。NORMAL / INSERT は
// selection の caret だけを読み、VISUAL は anchor も範囲の片端として読む。
[[nodiscard]] VimStep vim_step(const VimState &state, const VimEditorView &view, VimKey key);
} // namespace nenenib::core
