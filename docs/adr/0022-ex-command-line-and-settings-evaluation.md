# ADR 0022 — Ex入力と設定コマンドの評価

- 状態: 受理
- 日付: 2026-09-20
- Issue: #64
- 影響する規則: ARC-001 / ARC-004 / ARC-008 / ARC-009 / ARC-011 / CPP-002 / CPP-004 / CPP-007 / CPP-011 / CPP-012 / CPP-014 / QLT-008 / QLT-009 / QLT-012 / QLT-013

## 文脈

C2の設定保存に対話的な入口を足す。画面はhideが採用したEx案A（docs/design/2026-09-15-editing-look.md）。C3をEx設定コマンド（本Issue）とCtrl+Pの共通一覧（後続）に分ける。

## 決定

1. `EditorState` が任意の `CommandLine` とコマンドの表示メッセージを所有する。本文・選択・undo・Vimレジスタを変更しない。UTF-8の走査と編集位置は既存Utf8/Offsetを使い、1行256 bytesに制限する。不正文字/制御文字/上限超過は型付きの失敗。
2. NORMALの `:` は既存Vimキー表から `VimOpenCommandLine` 効果を返す。UIやcontrollerに別のNORMALキー表を置かない。入力中は文字と編集キーの意図をコマンド行へ送り、本文には送らない。Enterで評価、Escまたは空入力でBackspaceは取消。左右/Home/End/Delete/Backspace、Tab/Shift+Tab、Ctrl+Vによる1行の貼付を扱う。Ctrl+Cは取消。コマンド履歴は本Issueに含めない。
   - 追補（2026-10-20・#725・施主決定 D59 の続き）: `:` の行と検索（`/` `?`）の行は Up / Down で入力の履歴を歩く。履歴は core の `InputHistory` で、窓に `:` 用と検索用の 2 本を `EditorState` の窓の欄に持つ（各 100 件・古いものから捨てる・セッションの中だけでファイルに書かない・タブの切り替えで変わらない・`verify_quiet_paths` は不変）。足すのは確定の意図（Enter・`SubmitCommand`）が通る controller の `confirmed_command` だけで、空と直前と同じ入力・Esc / 取消・再生（`.`・マクロ）の中の `<Esc>` の確定（Vim の c_<Esc>）・Ctrl+P の面の確定は足さない。歩きは既存の意図 `EditCommand` の `CommandEdit::history_previous` / `history_next`（新しい意図は作らない・ui は `press_command_key` の表の Up / Down）で、`CommandLine` / `SearchLine` の `recalled` が `InputHistory::stepped` の 1 本を呼ぶ。Up は歩きを始めたときの入力（全文）を接頭辞とする 1 つ前の履歴、Down は 1 つ次で、末尾の次は歩きを始めたときの入力とキャレットに戻る（回り込まない・前が無ければ動かない）。歩きの状態（始めたときの入力と位置 `HistoryWalk`）は入力行が持ち、文字を打つ・Backspace・Tab の補完（候補が無いときも）・カーソル移動は歩きを終える（その内容が次の接頭辞）。面の Up / Down は候補の選択のまま（ADR 0150 の決定 2）で、ADR 0150 の決定 3 の「`:` の行の Up / Down は何もしない」はこの追補で置き換える。マクロと `.` の再生の中の上下は今までどおり捨てる（ADR 0048 の決定 8）。永続化・面の履歴・Ctrl+R 系の検索は後続。
3. coreの純関数 `evaluate_ex` は文字列と現在の設定/OS外観を受け、保存する設定（問い合わせなら無し）と表示文字列、または閉じた失敗を返す。`:colorscheme` は現在の解決済みテーマ（system追従も明記）、`:colorscheme <name>` / `system` は切替。`:set fontsize=<pt>` と `:set guifont=<name>:h<pt>` を扱う。先頭のcolonは入力表示だけが持つ。未知コマンド・オプション・テーマ・不正値は明示して拒否する。
   - 追補（2026-10-28・#847）: 行番号だけの命令 `:N`（10 進の数字だけ・先頭の 0 を許し・size_t を超えれば最大に飽和）・`:0`・`:$` は `evaluate_ex` が `ExResult::line`（`ExLineRequest`・`$` は空）に置き、controller の `jump_to_line` が engine の `vim_line_jumped` を鍵と同じ測り・写しの道（`stepped_vim`）で写す。着地は `{N}G` と同じ 1 本（最後の行に切り詰め・`:0` は 1 行目・最初の非空白・欲しい列）で、知らせも警告音も無い。`:N` は jump ではなく `''` を置かない（Vim 9.1 の `:help jump-motions` に `:N` は無い・probe と oracle の `ex-line-context-mark` で確認）。範囲 `:3,5`・相対 `:+3`・マーク `:'a`・`:3d` は今までどおりの失敗で、補完の候補に数字は出さない。
4. ptの文字列解析もFontSizeに集約し、既存settings codecから同じ経路を使う。guifontの名前は最後の`:h`より前を取り、空白入りの名前を受ける。フォント名は既存DisplayTextで検証する。保存形式と8〜40ptの範囲は変更しない。
5. `colorscheme` / `set fontsize=` / `set guifont=` の補完と、テーマ補完は純関数で生成する。テーマ一覧はBuiltinThemesの表を共用する。Tab巡回は最初のprefixと選択indexをCommandLine内に持ち、手入力/カーソル移動で解除する。候補は入力の上のpanelに表示する。
   - 追記（2026-10-17・#597・施主決定 D58）: `set guifont=` の補完は OS の字体の family 名を `set guifont=<名前>` の候補として後ろに足す（全件の一覧には出さない・`:h` は付けない）。一覧は application の型のある port `FontFamilyPort::list()`（失敗は閉じた `FontFamilyFailure`）で、実装は ui/win32 の `SystemFontFamilies`（描画と同じ DirectWrite・ADR 0114 の `TextLayoutPort` と同じ置き場）。controller は入力行の挿入・編集の後に core の `completes_font_family` が真のときだけ、プロセスで 1 回だけ読む。読めなければ候補は打った値だけ（知らせなし）。名前は各 family の全ロケールの名前（`BIZ UDゴシック` と `BIZ UDGothic` の両方が候補に出る・既定ロケールは読まない・ARC-007）で、重複は core の `FontFamilies::from` が除く。
   - 追記（2026-10-20・#696）: 候補の並びと引数の照合を Vim 9.1 に揃える。`colorscheme` の候補は組み込みと利用者のテーマを混ぜた名前順（core の `ascii_folded_before`＝ASCII の大文字小文字を畳んだ順・同じならバイト順）で `ThemeCatalog::names()` が返し（`system` は最後のまま・表の順は表示に使わない）、`set guifont=` の候補は adapters の `Win32FontCollationAdapter` が OS の照合順（既定ロケールの `CompareStringEx`・ARC-007）で並べた順を core の `FontFamilies::from` が変えずに重複だけ除き、引数（テーマ名・字体名）の前方一致は core の `ascii_prefix_ignoring_case` で ASCII の大文字小文字を無視する（命令名は区別のまま・Ctrl+P の `:` は点数順のまま同点だけ同じ名前順）。
6. 設定の保存はcontrollerの一つの `persist_settings` に集め、C2の相対サイズ変更とExが共用する。同値は保存しない。成功してから状態を変え、失敗時は元設定を保持する。表示高とOS背景の更新も設定変更後に同じUI経路へ送る。コマンド結果は次の利用者入力まで表示し、描画/レイアウト通知では消さない。
7. ステータス左側を入力または結果メッセージに置き換え、右の行/桁・encoding・line endingは維持する。コマンド領域と候補panelをcoreの配置から導き、狭い窓では幅を0以上に制限する。文字とcaretは左領域内にclipし、長い入力はcaretに追従する。本文のcaretは入力中に描かない。UI文字サイズは本文のptと独立。
8. この設定用ExはNORMALから始める。Vim範囲/回数付きEx、VISUAL範囲、パイプ、VimScript、`:w` / `:q`、履歴、Ctrl+Pは後続。範囲や未対応構文を黙って別コマンドとして実行しない。Ex中のIMEはNORMALと同じ閉状態を維持し、Unicodeフォント名はUTF-8入力/貼付で受ける。本文のIME経路へ流さない。

## 追補（2026-11-04・#1199）: Ex の解析は解析関数の表

1. 操作の表（ADR 0078 の追補 #1188）と同じく、core の Ex も表で引く。`colorscheme` と `set` のほかの命令は、`ExResult.cpp` の無名名前空間の `constexpr std::array<ExCommandParser, N> command_parsers` を `remaining_command(text)` が上から回し、最初に値を返した行の結果を返す。どの行にも当たらなければ `unknown_command`（開いた入力なので CPP-002 の `default` には当たらない）。
2. 行の型は `using ExCommandParser = std::optional<std::expected<ExResult, ExEvaluationFailure>> (*)(std::string_view);`（`using` なので CPP-011 の型を増やさない）。値なしは「この行の命令ではない」、`expected` の失敗は「この行の命令だが受けない」。
3. 行の順は `line_command`（数字だけ・`$` だけ）が先頭、`print_command`（`:ha[rdcopy]`）は `document_command` の前。`:noh[lsearch]` も 1 行 `nohlsearch_command` にし、`evaluate_ex` の名前と引数の切り出しを中に写す。束ねの関数（`document_command_or_print`）は置かない。
4. 網羅性の `static_assert` は置かない。無名名前空間の解析関数を表に書き忘れると `-Wunused-function`（`/W4` が含む・`/WX` で error）でコンパイルが落ち、単体試験 `verify_ex_command_table` が候補の全件が表のどれかの行に当たることと各行の境目の入力を守る。
5. 命令を足すときの差分は、解析関数 1 つと表に 1 行（と補完の候補）。候補の名前の表 `fixed_candidates` と解析関数の名前の 2 か所の統合は別 Issue。

## 追補（2026-11-12・#1526）: VISUAL の `:` と回数の `:` は範囲つきで開く

Vim 9.1 の実測（`-u NONE`・`:normal!` と `feedkeys(…, 'tx')`・窓のある形 `--not-a-term`）と source（`normal.c` の `nv_colon`・`ops.c` の `op_colon` / `do_pending_operator`）に揃える。それまで VISUAL の `:` は何もしない鍵で、続けて打った `set so=2` の `s` が VISUAL の置き換えになって本文を変えた（#1526）。NORMAL の `3:` は取消で、続く文字が NORMAL の鍵として流れた。

1. VISUAL・行単位・矩形の `:` は VISUAL を抜けて入力行を開き、行の先に `'<,'>` を置く（Vim の `op_colon`）。キャレットは Vim の `oap->start`（文字単位は選択の先の端・行単位は始めの端がその行の先なら行頭で、キャレットが上なら今の桁・矩形は左上）で、`d y` の戻り先と同じ `visual_restore` と矩形の `block_caret` の 1 本ずつ。前の選択（`gv`）と `'<` `'>` は VISUAL を抜ける鍵の出口（`visual_remembered`）が覚える。VISUAL の中の回数は使わない（Vim も `'<,'>` だけ）。`.` の記録は変えない（Vim の `op_colon` は redo に入らない）。
2. NORMAL の回数つき `N:` は行の先に `.,.+(N-1)`（`1:` は `.`）を置く（Vim の `nv_colon`）。
3. 効果は `VimOpenCommandLine` の 1 つで、`range`（置く文字・空なら何も置かない）と `caret`（VISUAL を抜けて置くキャレット・NORMAL では値なし）を持つ。controller の `perform` がキャレットを置いてから同じ `CommandLine` を開き、`inserted` で範囲を入れる。IME の構え（D57）と入力行の写しは `:` と同じ道のまま。
4. 範囲の解析は `evaluate_ex` の入口の 1 か所（`ranged_command`）。範囲は Vim の番地の部分集合（`.` `$` `%` 10 進・`'` と ASCII の 1 文字・`+N` `-N` と数字の足し・`,` `;` の区切り）で、数字だけ・`$` だけの行は今までどおり `line_command`（`:N`）。範囲の後ろが空の行は次のとおり。
   - `'<,'>` だけ: 何もしない（成功・知らせなし）。Vim は VISUAL の `:` で開いた行の `'<,'>` の確定でキャレットを選択の先の端に残す（桁も保つ・実測。NORMAL で打った `:'<,'>` も窓の Vim は動かない・#2048 の追補 5 で訂正）。
   - `.` と `.,.+N`: キャレットの行から N 行下へ `{N}G` と同じ着地（`ExRelativeLineRequest`・controller が `:N` の `jump_to_line` へ渡す・本文の外は最後の行）。
   - ほかの範囲だけの行（`'<,'>3` `1,5` `%` `'a` など）: `unsupported_argument`（「Not supported: <入力>」）。Vim は `line2` へ飛ぶ（残す違い）。
5. 範囲の後ろに命令がある行は、後ろを今の評価に通して、失敗ならその失敗（未知の命令は `Unknown command`）。成功した命令が Vim で範囲を取らない種類（設定・強調・incsearch・表示形式・言語・構文・クリップボード・ルート・LSP・`map`・保存の形＝ `:set` `:colorscheme` `:noh` `:nmap` 系・`:syntax`）なら新しい `ExFailure::no_range_allowed`（「E481: No range allowed」・Vim と同じ番号）、ほか（`:w` `:q` `:e` `:tabnext` `:only` `:hardcopy` `:tabs` など）は範囲つきの形を Nib がまだ持たないので `unsupported_argument`（Vim は E140 / E16 / E481 / 範囲の実行・残す違い）。`:s` `:d` など範囲を取る Vim の命令は Nib に無いので `Unknown command`（#1007 が範囲の命令を足すまで）。どの失敗も本文・選択・レジスタを変えない。
6. Ex の評価の失敗（`evaluate_ex` の失敗と設定の保存の失敗）は、知らせと警告音に加えて再生（`:normal!` の写しの fixture・`.`・マクロ）を打ち切る（`submit(CommandLine)` が `VimRepeatFailure::refused` を返す）。Vim の `emsg` が typeahead を捨てるのと同じで、入力行に打った後ろの鍵が本文の鍵として流れない。命令の要求の後の失敗（`:tabnext 9` の範囲の外など）は今までどおり知らせだけ（後続）。
7. 窓で打った Esc / Ctrl+C は入力行を閉じるだけで、モードは NORMAL（VISUAL へ戻らない・Vim の実測）。キャレットは決定 1 の位置。再生の中の `<Esc>` は今までどおり確定（Vim の `c_<Esc>`）。マクロの録画の道（`:` の行を録らない・#1528）は変えない。
8. 限界（Vim と違いを残した形・どれも本文・選択・レジスタを変えない失敗か無動作）:

   | 形 | Vim 9.1 | Nib |
   |---|---|---|
   | 範囲つきで実行する命令（`:'<,'>s` `:'<,'>d` `:3d`） | 範囲に実行 | `Unknown command`（#1007） |
   | 範囲だけの行の跳び（`:'<,'>3` `:1,5` `:%` `:'a`） | `line2` へ飛ぶ | `Not supported: <入力>`（#1540） |
   | NORMAL で打った `:'<,'>` | 動かない（#2048 の追補 5 で訂正・窓の Vim の実測） | 動かない（VISUAL の `:` の確定と同じ扱い） |
   | `:'<,'>w` `:'<,'>q` `:'<,'>e` `:'<,'>tabnext` | E140 / E16 / E481 / E16 | `Not supported`（番号が違う） |

9. fixture は接頭辞 `visual-colon-`（20 件）。fixture にしない形が 3 つある。マクロの中の VISUAL の `:`（fixture の再生がマクロを `q` で録って置くので、録画が `:` の行を録らない間・#1528）、`` `< `` `` `> `` `'<` `'>` の移動（ADR 0152 の限界のまま・置く値は前の選択 `gv` で確かめる）、再生の中の入力行の `<Esc>`（Vim の `:normal!` は行を実行するが、fixture の道は打った鍵の取消・ADR 0048 の決定 8）。Ex が失敗する鍵列は `-es` の Vim が終了コード 1 で終わり oracle が測れないので、窓のある形（`viewport`）で測る。窓のある形にしたのは、`-es` の Ex モードでは範囲だけの行が `'<,'>+`（`'>` の次の行）になる別の規則（`ex_docmd.c` の `use_plus_cmd`）だから。

10. 入力行の間の選択の色（2026-11-12・#1572・施主の試用）。VISUAL・行単位・矩形から開いた `:` の入力行が開いている間、frame は前の選択（`gv` が選び直す範囲）を VISUAL のときと同じ選択の区間（文字単位・行単位・矩形の行ごと・折り返す行・格子の画面行）として載せる。見た目だけで、モードは NORMAL・engine の状態・`'<` `'>`・前の選択・置換の対象は変えない。
    - 印は application の 1 つの値 `EditorState::visual_command_line`。立てるのは決定 3 の `perform(VimOpenCommandLine)` で、`caret` を持つ形（VISUAL から開いた行）だけが立てる。倒れるのは `with_command_input` の 1 か所で、入力行が閉じる（Enter・Esc・Ctrl+C・空の行の Backspace・クリック・タブの切り替え・通常 / Vim の切り替え）か Ex でない面（Ctrl+P・タブの一覧・検索の行）に置き換わったとき。同じ Ex の行の書き換え（打鍵・補完・履歴）では残る。NORMAL の `:`・`N:`・`d:`（#1549）は立てない。
    - 載せる 1 本は controller の `drawn_source`（frame の `PaneSource` を作る所）。印が立っている間だけ前の選択を `vim_last_visual_selection`（`gv` と共用の寄せ・core の `VimMarkEdits`）で選択に戻し、VISUAL と同じ `vim_visual_range` と `vim_block_range_for` で区間にする。renderer・色のトークン・Ctrl+C / Ctrl+X の範囲（`highlighted_range`）は変えない。印が倒れている間の費用は分岐 1 つ（`PaneSource` は値で受けて move で返すので、矩形の行の列を写さない・#1583 L1）。
    - Vim 9.1 の読み（`ops.c` の `do_pending_operator`・`ex_getln.c`）: `op_colon` は `VIsual_active` を倒して `redraw_curbuf_later(UPD_INVERTED)` を頼むだけで、入力行の間は本文を描き直さないので、反転は確定か取消の後の再描画まで画面に残る。入力行の `'<,'>` を消して別の範囲に書き換えても、範囲の文字を見て描き直す道は無い（残る）。ただし `incsearch` がオンで `:s/` `:g/` などの型が空でない型か `//`（前の型を使う形・`use_last_pat`）まで進むと、`may_do_incsearch_highlighting` の `update_screen` が本文を描き直して反転が消える（`-u NONE` は `noincsearch` なので消えない）。Nib は施主の要望どおり入力行が閉じるまで残す（`incsearch` の再描画で消える形は残す違い）。
    - 契約は scope `--ex-settings` の `verify_ex_visual_range_keeps_selection`（7 形）・`verify_ex_visual_range_selection_closes`（8 つの閉じ方）・`verify_ex_visual_range_selection_only_from_visual`（NORMAL の `:`・`d:`・`:'<,'>s` の確定の後・`gv`）。

## 追補（2026-11-12・#1549）: オペレータ待ちの `:` は Ex の命令を移動として使う

Vim 9.1 の実測（窓のある形 `viewport`・`set scrolloff=0`）と source（`normal.c` の `nv_colon`・`ops.c` の `do_pending_operator`・`ex_docmd.c` の `do_cmdline` の `DOCMD_KEEPLINE`）に揃える。それまでオペレータ待ちの `:`（`d:` `c:` `y:`）は取消と失敗で入力行が開かず、窓で続けて打った `set so=2<CR>` が NORMAL の鍵として流れて `o` から本文に文字が入った（#1549・V-1547 の L1）。

1. オペレータ待ちの `:`（全部のオペレータ・回数つき・`"x` の前置きつき）は、NORMAL の `:` と同じ効果 `VimOpenCommandLine`（範囲もキャレットも無し）の 1 本で空の入力行を開く。保留のオペレータ・回数・レジスタの名指しは engine の状態に残す。回数は範囲に写さない（Vim の `nv_colon` は `op_type == OP_NOP` のときだけ `.,.+(N-1)` を置く・`j2d:5<CR>` と `jd3:5<CR>` は `jd:5<CR>` と同じ・実測）。engine の入口は `acted` の 1 か所（保留中の `:` だけを `operator_command_line` へ）。
2. 確定（Enter）は controller の `submit(CommandLine)` が engine の待ちを見て `operator_command` へ分ける。Ex の答えが行へ跳ぶ形（`:N` `:$` と範囲だけの `:.` `:.,.+N`・`landing_line`）なら、跳ぶ道（`jump_to_line`）を通さずに行き先を `VimCommandMotion{typed, line}` で engine の `vim_command_operated` へ渡す。行き先は `:N` と同じ着地（`line_counted` → `document_last`・行の最初の非空白）で、範囲は Vim の `nv_colon` の `MCHAR`・`inclusive = FALSE` のとおり文字単位の exclusive を、検索の後ろのオペレータと同じ 1 本（`exclusive_range(characters_between)`・`:help exclusive-linewise`）に通す。`:.,.+N` の行は跳ぶ道と同じ `line_below_caret` が引く。移動の種類（実測）:

   | 起点 → 行き先 | 範囲 | 例（10 行 `lineNN abc`） |
   |---|---|---|
   | 行頭（字下げの中）→ 別の行の行頭 | 行単位（行き先の行を含まない） | `jd:5<CR>` は 2〜4 行目・`jjjd:2<CR>` は 2〜3 行目・`jd:$<CR>` `jd:9999<CR>` は 2〜9 行目・`jc:4<CR>` は 2〜3 行目を替える |
   | 行の途中 → 別の行の行頭 | 文字単位・前の行の末尾まで | `jlld:5<CR>` は `ne02 abc⏎…line04 abc`・`jlg~:3<CR>` は 2 行目の `ine02 abc` |
   | どこか → 字下げのある行（行き先が最初の非空白で桁 0 でない） | 文字単位の exclusive | `jd:4<CR>`（4 行目が `    line04`）は `    line02 abc⏎line03 abc⏎    ` |
   | 同じ行（`:.`） | 文字単位の exclusive（行頭へ戻る） | `jlld:.<CR>` は `li` |

3. 跳ばない命令（`:set …` `:noh` `:colorscheme` と、要求を出して成功する `:tabnext`（タブが 1 つ）・`:only` と空の行）は Ex を 1 回だけ評価した答えを、評価の写しの 1 本（`ran_ex_result`・`evaluate_command` と共用・#1526 の `refused` の形のまま）に通し、成功ならキャレットまでの空の範囲で閉じる（`VimCommandMotion{typed, 空}`）。空の範囲は検索の後ろのオペレータと同じ道で、`d` は何も消さず、`c` は INSERT に入り、`y` は空の文字単位を取り（`yyjy:noh<CR>p` は何も貼らない）、`g~` は何も変えず、`>` は 1 行を字下げする（Vim の `op_shift` は `line_count` 1 の行・`j>:set so=2<CR>`）。欲しい列は置き直す（`$d:set so=2<CR>jj` は 8 桁目・Vim の `w_set_curswant`）。Vim の実測（10 行・2 行目）: `d:set so=2<CR>x` `d:colorscheme blue<CR>x` `d:tabnext<CR>x` `y:tabs<CR>x` は空の範囲の後に `x` が 1 文字を消し、`c:noh` `c:colorscheme blue` `c:tabnext` `c:tabs` `c:only` `c:syntax on` `c:nmap a b` の後の `X<Esc>` は INSERT で入る。命令がタブを替えて engine の待ちが消えていれば閉じない。
4. 評価の失敗（未知の命令・E481・`Not supported`・設定の保存の失敗）と、命令の要求が後で断った形（`:tabnext 9` の範囲の外など、写し先が `reject` を通った・Vim の `did_emsg` の `clearopbeep`）は、知らせと警告音と再生の打ち切り（`refused`）に加えて、engine の `vim_interrupted` でオペレータを捨てる（Vim の `cmd_result == FAIL` の `clearop`）。要求の断りは `reject`（断りと警告音の唯一の口）を通った数（`refusals_`）の前後で読み、要求の写し先ごとに失敗を返す形にはしない。窓が後で行う要求（`:tabclose` の閉じる `close_request`・一覧から頼んだ操作 `operation_request`）は、要求を出して同じ `vim_interrupted` でオペレータを捨てる（閉じた後の位置へ空の範囲を閉じない）。Vim の実測: `c:tabnext 9<CR>x` `c:tabclose<CR>x`（最後のタブ・E784） `d:tabnext 9<CR>x` は本文が変わらず NORMAL のまま（`x` は流れない）。
5. 入力行が確定の外で閉じたら、オペレータごと捨てる（NORMAL）。Esc・Ctrl+C・空の行の Backspace に限らず、Ctrl+P の面・タブの一覧・操作の一覧・文字コードの一覧・通常モードの入力行・クリック・タブの切り替え・エクスプローラーへの焦点など、Vim の入力行（Ex の行と `/` `?`）を閉じるか別の面に置き換える入口の全部を、入口ごとに書かずに 1 か所で拾う: 入力行を開いた効果（`perform(VimOpenCommandLine)` と `perform(VimOpenSearch)`）が engine の待ちを見て印 `line_operator_` を立て、意図の出口（`apply` の終わりの `settle_transient` の中）と engine へ鍵を流す直前（`deliver_vim_key`・再生の中の取消の後の鍵）の `settle_line_operator` が、印が立ち・Vim の入力行が開いておらず・engine が待っていれば `vim_interrupted` で捨てる。欲しい列は保つ（`$d:<BS>jj` は行末・実測）。`vim_interrupted` はクリックなどの割り込みと同じ捨て方で、口を増やさない。検索の Esc は今までどおり `vim_cancelled_input`（欲しい列も捨てる・ADR 0032 の決定 1）で、`d/` → Ctrl+P → Esc で保留が残る前からの穴（V-1556 の F1）も同じ 1 か所で閉じる。再生の中の `<Esc>` は今までどおり確定（Vim の `c_<Esc>`・ADR 0048 の決定 8）。
6. `.` の記録は `:` までの記録（`d:`）に入力行に打った本文の文字と `<CR>` を鍵として足したもの（`command_motion_recorded` → 記録の 1 本 `vim_recorded`・Vim の `do_pending_operator` が redo に積む `repeat_cmdline` と NL）。再生は同じ入力行の口（`deliver_vim_key` → `command_key`）を通るので、`jd:4<CR>.` は同じ `:4` へ、`jd:.,.+1<CR>j.` は今の行から 1 行を消す（実測）。マクロの録画はこの PR では変えない（`:` の行を録らない）。#1528 の直し（#1552・`macro_recorded` が `VimOpenCommandLine` を除かず、入力行の文字と確定を録る）と一緒に積むと、録画中の `d:5<CR>` は `d:5<CR>` の全体が録られ、`@a` は `operator_command` で閉じる（`vim_command_operated` は `macro_recorded` を通らないので二重に録らない）。
7. 打った文字が本文の鍵にならないことは、窓の鍵の道（`VimKeyPress` で `d` `:`・入力行の `CommandText`・`SubmitCommand` / `CancelCommand` / Backspace・`OpenCommandPalette` `OpenTabList`・`PlaceCaret`・`SwitchTab`）の単体試験 `verify_ex_operator_colon_typed` `verify_ex_operator_colon_motion_and_cancel` `verify_ex_operator_colon_refused_request` `verify_ex_operator_colon_replaced_line` が守る（`--ex-settings`）。
8. 限界（Vim と違いを残した形・どれも入力行の文字を本文に入れない）:

   | 形 | Vim 9.1 | Nib |
   |---|---|---|
   | 範囲だけの跳び（`d:'a` `d:.+2` `d:1,5` `d:%` `d:'<,'>3`） | `line2` までの移動 | `Not supported`・オペレータを捨てる（#1540） |
   | NORMAL で打った `d:'<,'>` | 跳ばない・消さない（#2048 の追補 5 で訂正・窓の Vim の実測） | 跳ばない・空の範囲（#1526 の決定 8 の表のまま） |
   | 録画中の `d:5<CR>` の後の `@a`（#1552 を積むまで） | `d:5<CR>` を流す | 録画は `d` だけ（`:` の行を録らない）で、`@a` の後に `d` が待つ（#1528・#1552 を積めば消える・決定 6） |
   | タブや文書を替える命令（`c:tabnew<CR>` `d:tabnext<CR>`（タブが 2 つ以上）・`d:e x<CR>`） | 新しい窓の位置が本文の中なら閉じる（`1Gc:tabnew<CR>X` は新しいタブで INSERT・`2G` からは `clearopbeep`・実測） | 待ちが消え、何もしない（入力行の文字は本文に入らない） |
   | `c:tabs<CR>` | 一覧を出し、空の範囲で INSERT | Nib の `:tabs` はタブの一覧の面を開くので、決定 5 でオペレータを捨てる |
   | 最後のタブの `c:tabclose<CR>x` | E784 で断り、`x` は流れない | 窓を閉じる要求（施主決定 D20）を出してオペレータを捨てる。`x` は NORMAL の鍵 |

9. fixture は接頭辞 `operator-colon-`（40 件・#1547 と同じ窓のある形）。Esc・Ctrl+P・クリック・タブの切り替えの取消は fixture にしない（再生の中の `<Esc>` は確定・面とクリックは鍵ではない）ので単体試験で守る。

## 検証

### 固定済みSTLの参照追加

`FontSize::parse` の `std::from_chars` は、固定toolset 14.44.35207の `charconv:691` にある `const uint32_t _Large_power_data[578]`（十進べきの不変表）を参照する。`string_view::rfind` と候補数の `std::min(initializer_list)` は同toolsetの `xutility:106/132` の範囲走査 `__std_find_end_1` / `__std_min_8u` を参照する。この3シンボルだけをcoreの許可表へ完全一致で加える。C++ランタイムは既存の固定済み依存であり、新しいライブラリ・runtimeDependencies・platformLibrariesはない。

`std::format` を導入すると（文字列だけを渡しても）ロケール参照までcoreへ入ることを実ライブラリの検査で検出したため採用しない。Exの成功メッセージは固定文字列と検証済み入力を連結して表示し、保存時の数値表記は既存adapterが担う。locale・OS・threading・自由な外部呼び出しの拒否は維持する。許可した正例とロケール/未知関数の反例、実ライブラリのシンボルを確認する。

純関数の解析/補完/UTF-8編集、controllerの本文/履歴/レジスタ保持と保存失敗、NORMALからの入口、nativeの入力/取消/テーマ/サイズ切替/再起動を確認する。C2で成功した保存競合・codecの不変部分・無関係なVim oracle/ファイルI/Oは再利用する。対象のコードが変わった場合だけ関連する検証を更新する（ADR 0021）。

## 却下

- UIにコマンド解析と保存を持つ: 状態の正本と検証が分裂する。
- コマンド文字列を本文へ一度入力して戻す: undoと選択を壊す。
- 設定変更ごとに保存処理を複製する: C2と競合保護が分裂する。

## 追補（2026-11-12・#1525）`:set {name}&` と真偽の反転

Vim 9.1 の実測（道具 `D:/NeNeNib/scripts/20261111/c10/gen4.py`）: `{name}&` `{name}&vim` `{name}&vi` は既定値へ戻す。真偽の option の `{name}!` `inv{name}` `no{name}!` は反転する。数の option の `{name}!` は E488、`inv{name}` と `no{name}` と `no{name}&` は E474、`invno{name}` は E518、`{name}!?` `{name}&?` は E488。

1. `set_option` は読む前に `toggled_text`（反転）と `reset_text`（既定値）で今の読みの形（`wrap` / `nowrap`・`scrolloff=0` など）へ 1 段だけ写す。写した形は `&` `!` `inv` を持たない。
2. 真偽の option の表は 1 つ（`switch_options`・wrap guide ignorecase/ic smartcase/scs relativenumber/rnu minimap explorer lsp hlsearch/hls incsearch/is）で、名前と今の値を読む関数を同じ行に持つ（名前の列と値の if の列を分けない・レビュー V-1552 の L3）。今の値は `EditorSettings` の欄か、設定に無い hlsearch と incsearch は `evaluate_ex` の引数 `ExWindowState`（明暗と並べて controller が `VimState` の `highlight` `incsearch` を渡す・明暗だけの形では初期値）から読む。hlsearch は `:noh` の後（suspended）も立っている（Vim の no_hlsearch は別の旗）。
3. 既定値は保存する設定の正本 `default_editor_settings()` の 1 か所から読む（scrolloff・真偽の 8 つ・fontsize・guifont（字体と大きさ）・root（決めていない））。設定に無い hlsearch と incsearch は `ExWindowState` の初期値 `vim_default_highlight` `vim_default_incsearch`（`VimSearchHighlight.hpp`・VimState の始まりの形と共用・施主決定 D17 / D18 なので Vim の既定 off とは違う）で、短い名前の `hls&` `is&` も表から受ける（レビュー V-1552 の L4）、clipboard は外す。
4. 受けないもの（残る違い）: 文書の値（filetype / ft・fileencoding / fenc・fileformat / ff・display）の `&`（文書ごとの値で、Vim の既定の意味（空・unix）を Nib の閉じた値に写す決めが要る）。短い名前の `:set hls` `:set nohls` `:set is` と、Vim が受けて Nib が断るほかの行（レビュー V-1552 の F3・後続の Issue）。hlsearch と incsearch の反転 `hls!` `invhls` `nohls!` `is!` `invis` は受ける（Vim 9.1 の実測 `D:/NeNeNib/scripts/20261112/c10b/h.vim`・`map` の右辺によく書かれる形）。`:set` の複数の引数（`:set so=3 so&`）は今どおり受けない。
5. 窓の決め直し（ADR 0019 の #1524 の追補・`rechecks_window`）は、写した後の形で `with_window_recheck` が見る（まとめ枝 #1563 で #1524 と重ねた）。`so&` `hls!` `invwrap` `rnu&` も値を置く形なので決め直し、`ic!` `is&` は決め直さない（Vim の do_set は反転と既定値でも check_redraw を通る・契約 `verify_ex_window_recheck`）。

## 追補（2026-11-12・まとめ枝 #1563）断りは `refused` の 1 本・オペレータ待ちの `:` と INSERT の `Ctrl-o`

1. 命令の断りの読み方を 1 本にする。`ran_ex_result`（Ex の行とオペレータ待ちの `:` が共用する答えの写し）は、評価の失敗に加えて、命令の要求が後で断った（`reject` を通った・`:tabnext 9` `:tabnext 0` の E475 など）ときも `refused` を返す（`reject` の数 `refusals_` を要求の前後で比べる 1 か所）。#1525 の再生の打ち切り（`evaluate_command` の `refused`）と #1549 のオペレータの捨て方（`refused_operator_command` は返り値だけを読む）が同じ答えを読む。窓で打った鍵は今までどおり後ろを捨てない（`accept(SubmitCommand)` は返り値を捨てる）。振る舞いが変わるのは再生（`.`・`@a`・fixture の :normal!）の中で要求が断られた形で、今までは後ろの鍵が流れていた。Vim 9.1 の `-u NONE -es` の `normal! @a` は `:tabnext 9` `:tabnext 0` `3tabnext` `:tabclose` `:w` `:w!` の後ろの `j` を流さず、`:tabprevious 9` `:tabnext 1` は流す。無題の `:w` は `write_ex_document` が E32 で断るので、Vim と同じに打ち切る。最後のタブの `:tabclose`（Vim は E784）は Nib では窓を閉じる要求なので、下の #1569 の追補で打ち切る（道具 `D:/NeNeNib/scripts/20261112/1563-chain/e/e.py`・Vim に近づく向きだけ・契約 `--vim-macro` の `ex_replay_cases` と `verify_ex_failure_stops_operator_replay`）。
2. `submit(CommandLine)` は、待ちがあれば `operator_command`、無ければ `evaluate_command` を呼び、どちらの後にも `resume_vim_insert()` を通す（ADR 0182 の決定 8）。`vim_command_operated` は鍵の出口と同じ `insert_restart_noted` を確定の `<CR>` で通すので、`<C-o>d:5<CR>` `<C-o>y:5<CR>` は命令が終わって始め直し、打った `<C-o>c:5<CR>` は OP_CHANGE の KeyTyped で印を消し、:normal! の `c:5<CR>` は印を保って c の Esc の後に始め直す。`resume_vim_insert` は INSERT にいる間は始め直さない（印を保った `c` の INSERT を外から始め直さない）。Vim 9.1 の実測（oracle の viewport の形・道具 `D:/NeNeNib/scripts/20261112/1563-chain/measurev.py`）と契約 `--vim-insert-normal` の `verify_operator_lines`。

## 追補（2026-11-12・#1569）断られたオペレータ待ちの `:` は `Ctrl-o` の印を残し、再生の中の窓の要求は再生を打ち切る

まとめ枝 #1563 の横断レビュー V-chain の M1・M2・L1〜L4 を、1 つの commit で直す。

1. M1: オペレータ待ちの `:` が断られた（`refused_operator_command`）か、跳ばない命令が窓の要求を立てた（`operator_closed_in_place`）ときに保留のオペレータを捨てる口は、engine の `vim_operator_cleared`（`VimStep.hpp`）。割り込みと同じ組み立て中の入力を捨て、INSERT の `Ctrl-o` の印は残す（Vim の clearopbeep は restart_edit を消さない）。`vim_interrupted`（割り込み＝印も捨てる・ADR 0182 の決定 8）は、この口に印の消去を足した形のまま。`submit` の後の `resume_vim_insert` が INSERT へ戻す。Vim 9.1 の打った鍵（`2GaX<C-o>d:tabnext 9<CR>Y<Esc>` ほか 15 形・道具 `D:/NeNeNib/scripts/20261112/review-chain/t/t.py`）はどれも `lXYine02 abc`。契約は `--vim-insert-normal` の `verify_refused_operator_lines`。
2. M2: 再生（マクロ・`.`・:normal!・`map` の右辺。打った鍵でない＝`keys_typed` が偽）の中で、Ex の命令が窓の要求（`close_request`・`operation_request`・`closing`。controller が鍵の列の後で窓に頼むもの・`window_request_pending`）を新しく立てたら、`ran_ex_result` は要求を残したまま `refused` を返して再生を打ち切る。打った鍵では今までどおり後ろを捨てない。表（契約 `--vim-macro` の `window_request_cases`）:
   - 打ち切る: `:tabclose`（閉じる要求）・`jd:tabclose`・最後のタブの `:q`（窓を閉じる印）・`:hardcopy`（操作の要求）。
   - その場で行って流す: `:tabnext` `:only`（同じ文書）・`:tabnew`（新しいタブへ移り、後ろの鍵はそのタブに効く）。`:tabs` は面を開くので、後ろの鍵は面の入力に入る（Vim は一覧を出して流す・残る違い）。
   - タブが 2 つ以上のときの Vim の「`:tabclose` に成功して後ろの鍵を次のタブに効かせる」は合わせない（Nib の閉じる流れは未保存の問いを挟むので、鍵の列の後で行う・限界）。
3. L1: 録画中に打った `:` の行を、確定（`<CR>`）も Esc（`<Esc>`）も空の行の Backspace（`<BS>`）も無く捨てた（Ctrl+P・タブの一覧・F1 の一覧・クリック・タブの切り替え）ら、`:` から後の録画を戻す（`note_recorded_line` が行を開くときに `:` の前の録画を覚え、`settle_vim_line` が戻す）。Vim で測れない形なので、確定の無い行を残すより無かったことにする（ADR 0046 の #1528 の追補 2 の改め・契約 `verify_macro_list_closes_ex_line_unrecorded`）。
4. L2: 意図の出口の `settle_vim_line`（#1549 の `settle_line_operator` を Vim の入力行の全部に広げた 1 か所）は、`Ctrl-o` の `:` の行が別の面で置き換えられて始め直していない印が残ったときも、`d:` の形と同じく割り込みとして捨てる（契約 `verify_input_line_replaced`）。
5. L3: 設定の見せ方（`shown_settings`）も Ex の評価の 1 本 `evaluated_ex` を通す。F4: `normal_busy_` を外し、打った鍵かは `keys_typed` の 1 本で読む（:normal! は出どころが mapped）。

## 追補（2026-11-12・#1568）入力行の上限は 4096 バイト・あふれた行の確定は丸ごと断る

決定 1 の「1 行 256 bytes」は理由の書かれていない値で、表示の 1 行（`DisplayText::maximum_bytes`）と同じ数を入力にも使っていた。入力行は上限を超えた字を 1 字ずつ断り、鍵の列は止まらずに `<CR>` が切れた命令を実行していた（`:s/` ＋ `y` × 300 が `:s/y{254}` として走り、本文が意図と違う形に書き換わる・レビュー V-1564b の後続 2）。Vim の入力行に実質の上限は無い。

1. 上限は `core::input_line_limit`（4096 バイト・`InputText.hpp` の 1 か所）。入力行の全部（Ex の `:`・検索の `/` `?`・通常モードの「検索: 」「置換後: 」「行: 」・Ctrl+P の面）は `InputText` の純関数を共用しているので、同じ値と同じ規則になる（ADR 0023 決定 1・ADR 0032 決定 1・ADR 0174 決定 3）。`evaluate_ex` も同じ値で断る（`ExFailure::too_long`・文言は値から作る）。
2. 上限を超えた差し込みは断らず、行に持って「あふれた」行にする（`overflows` / `CommandLine::overflowed` / `SearchLine::overflowed`・application の `overflows_command`）。打っている間は超えた所で 1 行知らせ、Backspace などで上限の内へ戻れば知らせを消してふつうに確定できる。行が持てる最大は上限の 2 倍（`input_line_hold`）で、これを超える差し込みは字を変えずに印 `lost` を立てる。`lost` は Backspace などの編集では消えない（打った・流した文字と行が違うので、戻しても切れた命令になる）。履歴の Up で呼んだ行は履歴の完全な行なので `lost` を持たず（`InputHistory::shown`）そのまま確定でき、Down で打っていた行へ戻ると `lost` も戻る。
3. あふれた行の確定（Enter・再生の `<CR>`・再生の中の `<Esc>` の確定・Ctrl+Enter の全件置換・「検索: 」「置換後: 」の F3 / Shift+F3 / Ctrl+G / Ctrl+T（ADR 0174 の決定 6）・面の候補のクリック）は `refused_overflow` の 1 か所で丸ごと断る。取消と同じに入力行を閉じ（検索の preview の起点へ戻す・`/` の待ちを捨てる・INSERT の `Ctrl-o` を始め直す）、1 行知らせて鳴らし、`refused` を返して再生（`.`・マクロ・`map` の右辺・fixture の :normal!）を打ち切る。本文・レジスタ・マーク・未保存の印には触れない。あふれた行は履歴（#725）に足さないので、履歴の行はどれも上限の内（呼び出しても切れない）。
4. 入口ごとに書かない。打った鍵・再生の鍵・`map` の右辺は `deliver_vim_key` → `accept(CommandText)`、貼り付け（Ctrl+V）と IME の確定と F5 の日時も `accept(CommandText)` → `inserted_command` → `inserted_input` の 1 本を通る。入力行に `<C-r>` のレジスタの差し込みは無い（後続で足すときも同じ口を通す）。
5. 長い入力が知らせの 1 行（256 バイト）を作る所（`fontsize=` `guifont=` の値・`:N` と `.,.+N` の行・面の打った値の候補の名前）は `clipped_display_text`（末尾を code point の境目で落として「…」）で切る。`DisplayText` の生成経路は `parse` のまま。字体の名前（設定に持つ値）は 256 バイトを超えれば今どおり `invalid_font_family`。
6. 描画: 入力行は `write_status` の保持の外で毎 frame 文字組みする（ADR 0070 / 0079）。長い行で全部を組み直さないよう、`draw_command` はキャレットと変換の周りの窓（`input_line_window`・前 1024・後ろ 256 バイト・code point の境目）だけを組む。横の送りは前からある「キャレットが右端を越えたら左へずらす」で、窓の中のキャレットの位置から決めるので見え方は同じ。窓の端で切れた code point は `leading_continuations`（先頭）と `whole_code_points`（末尾）で落とす。1 打鍵の写しは行の複製（最大 8 KiB）が増える。incsearch の preview（と入力中の塗り・Ctrl-G / Ctrl-T）の照合の費用は pattern の長さに比例して増える（`*` を含む pattern は 1 文字ごとに原子の数だけ払う）ので、あふれた行では照合しない（`previewed_line` が値なしを返し、preview は消えて起点へ戻る・Esc の戻り先は変わらない）。上限の内の長い pattern の費用のうち、生きた状態が少ないときにも 1 文字ごとに原子の数だけ払っていた分は #1584 で除いた（ADR 0184 の追補 #1584）。生きた状態の数 × 本文の長さの費用は残る。
7. 設定に書く経路: `:map` の右辺は `settings.v4`（上限 16 KiB）に書く。4 KiB の右辺を 4 本書くと設定の上限（`Win32SettingsAdapter` の書く前の検査）に当たり、今の「Settings could not be saved」で断る（閉じた失敗・本文は不変・読みで、実機では確かめていない）。履歴（`history.v1`）と一覧（`session.v2`）は入力行を書かない。

### 追補の追補（2026-11-13・#1616）`:s` の道に残っていた 256 の上限

8. 上限を 4096 にした後も、`:s` の族（`:s` `:%s` VISUAL の `:'<,'>s` `d:s` `:&` `:~`）は `substitute_result` が命令の全体を `DisplayText::parse(text).value()` で知らせの文にしていた。257 バイト以上の `:s` の行の確定で `bad_expected_access` が抜け、製品は「保存しますか」を通らずに落ちた（未保存の本文は自動退避の最後の分だけ残る）。ここも `clipped_display_text` で切る（この文は表示にだけ使い、置換は `ExSubstituteRequest` の pattern / replacement の全文で流す）。置換の覚え（`:&&` `:~` `&` `g&` が使う前の置換）と最後の検索は切らずに全文を持つ。
9. 入力の文を知らせに入れる所の切り方は `clipped_display_text` の 1 本にする。E486 の「Pattern not found: <パターン>」（前は 256 バイトで `substr` し、切れた code point なら名を落としていた）と「Not supported: <命令>」（前は長いと名を落としていた）も同じ 1 本に替えた。監査の表（場所・入力の出どころ・上限の守り・判定の 16 行）は PR の作業木の `out/1616-impl/audit.md` にあり、穴は 1 か所だった。
10. 見落とした理由: #1568 の試験は補完の候補の列（`ex_command_candidates`）に長い引数を付けて評価したが、`:s` は候補の列に無い。`:s` 段 1（#1559）は前日に別の枝で入り、#1568 のレビューはその道を見ていなかった。以後は入口ごとの性質の試験（scope `--input-line-property`・固定 seed で 6 つの入口 × Enter / Esc / F3 に 0〜4,200 バイトの文を流す）が同じ形の穴を機械で探す。

## 追補（2026-11-13・#1561）`:set` の形は Vim 9.1 の実測の表に揃え、Nib が持てない値だけを断る

Ex の失敗は再生（`.`・マクロ・`map` の右辺）を打ち切るので、Vim が受けて Nib が断る `:set` の形は後ろの鍵を流さず結果を大きく変えていた（差分 fuzz FZ1 で 20 件）。Vim 9.1（`-u NONE`）で 362 形を測った（道具 `D:/NeNeNib/scripts/20261113/1561/measure.py`・`--not-a-term` の表は `tests/unit/ExSetFormTable.hpp` の生成物・`:normal! :{形}<CR>x` の x が流れたか）。窓のある Vim を正本にする（`-es` は `full_screen` が偽で `so=-1` `so-=1` を受けるが、窓のある Vim は E487 で断る・option.c の `p_so < 0 && full_screen`）。

1. 命令の名前は `:se[t]` `:setl[ocal]` `:setg[lobal]`（`is_set_command`）。Nib の option は値を 1 つしか持たないので局所と大域も `:set` と同じに読む。
2. 1 つの引数は `set_option` が読む前に 1 段だけ写す。名前（`no` `inv` の後ろも）の短い名前を長い名前へ（`canonical_option`・短い名前は真偽の表 `switch_options` と数の表 `number_options` の列、文字列の option は `value_aliases` の `cb` `gfn`）、名前の直後の `:` を `=` へ。数の `=` `+=` `-=` `^=` は今の値から計算して `name=<値>` へ（`number_assigned`・数の書き方は Vim の `vim_str2nr` の `0x` `0b` と 8 と 9 を含まない先頭 0 の 8 進・負と 32 ビットを超える値は E474 と同じ失敗・scrolloff の 999 を超える値は 999 に畳む（Vim は画面の半分で切り詰めるので振る舞いは同じ・`so?` は 999 と答える））。`clipboard+=` `^=` は `clipboard=`（`-=` は今の値を知らないので断る）。`{name}<` は今の値を置き直す形、`no{name}?` は `{name}?`、真偽の `no{name}&` は既定値（数の `no{name}&` は E474 のまま）。
3. 今までの読み（`read_set_option`）が名前を知らない形は `unknown_fallback` が読む: 真偽と数の表の問い（`{name}?`・数は名前だけでも・文言は `wrap=on` `shiftwidth=8` の Nib の形のまま）、`wrapscan`、値を変えられない行。
4. 値を変えられない行（表の 4 列目が偽）: `magic`（照合器は magic 固定）・`expandtab` / `et`（noexpandtab）・`shiftwidth` / `sw` と `tabstop` / `ts`（8）。今の値と同じ値を置く形（`magic` `magic&` `noet` `sw=8` `ts&` `sw=08`）は受けて何もせず、違う値（`nomagic` `et` `sw=4` `ts+=1`）は `unsupported_argument` で断って再生を打ち切る（後ろの鍵を予期しない状態で流すより安全）。値を変えられるようにするのは別の Issue。`number` / `nu` と `all&` は機能が無いので断り、文書の値の `ft&` は #1525 の決定 4 のまま断る（表 `nib_refused_set_forms` の 37 形は、362 形の表の中で Vim は流して Nib が断る形。表の外にも Vim が流して Nib が断る形がある: `invic!` `invic&`・今と同じ値の `noic<` `noet<`・Vim 9.1 の `0o` の 8 進（`so=0o10`）・32 ビットを超える `so=99999999999`（Vim は流す）・`sw=0`（Vim は `ts` を使う）・引数の無い `:set` `:set!` `:setg`・`|` で続ける `:set ic | set scs`（Nib は ic を置いて止まる）。どれも断る側で、誤って効く形は無い・#1622 のレビュー L3）。
5. `wrapscan` / `ws` は実装する。`VimState.wrapscan`（既定は真・incsearch と同じく保存しない窓の状態・`ExWindowState.wrapscan` と `ExResult.wrapscan`）を、検索の鍵（`search_from`）と incsearch の preview と Ctrl-G / Ctrl-T が `VimMatchRequest.wrapscan` に載せる。偽なら `vim_find_match` は本文の端で止め、前向きは `E385: Search hit BOTTOM without match for: <pat>`、後ろ向きは `E384: Search hit TOP without match for: <pat>`（Vim の searchit・回数の途中でも同じ）。`*` `#` は Vim の nv_ident と同じく探す前にキャレットを語の先頭へ置くので、見つからないときもキャレットは語の先頭に残り `''` も置く。モードと保留のオペレータに依らない（`word_start_kept` の 1 本）: NORMAL とオペレータ待ちはキャレット（オペレータは何もせずに消え、失敗なので再生は打ち切る・`G$d*` `G$c*` は本文不変で語の先頭）、VISUAL は選択の端が語の先頭へ動く（`G$v*` は (2,1)・#1622 のレビュー M2 の実測・fixture `ex-set-form-nows-ident-` の 10 件。VISUAL の選択の端は fixture が失敗の後の鍵を流さないので nv_ident の読み）。`wrapscan` なら語そのものに当たるので見えるのは `nows` のときだけ（FZ1 の 2 件）。incsearch の Ctrl-G / Ctrl-T の起点は、手前に当たりが無い `nows`（回数 1）なら本文の端にする（Vim の may_adjust_incsearch_highlighting は起点を当たりの 1 文字手前へ置くだけで手前の当たりを探さない・ex_getln.c の読み・oracle は incsearch を測れないので controller の契約 `verify_incsearch_nowrapscan`）。通常モードの「検索: 」は今どおり折り返す（D82）。
6. 複数の引数は空白で区切り（`\ ` は区切らない・`guifont=` と `root=` は空白入りの値を受ける Nib の形なので行の残り全部）、`set_command` が左から順に読む。次の引数は前の引数が置いた設定と窓の状態で読む（`:set ic ic!` は off）。答えは 1 つに重ね（設定・検索の強調・incsearch・wrapscan・表示形式・窓の決め直し・知らせは空白で並べる）、設定の保存は 1 回。誤りの引数で止まり、最初の引数なら今までどおりの失敗、2 つ目より後なら前の分の答えに `ExResult.stopped` を添え、controller が写した後に知らせて断る（`noted_ex_result`・Vim の do_set は誤りで止まって前の値は残す・実測 `:set ic bogus scs` は ic だけが立つ）。controller が今の値を知って答える要求（`lsp` `language` `clipboard` `filetype` `fileformat` `root=.` ほか）は 1 つの引数でだけ受け、複数の中では止まる（残る違い）。
7. 受けるが Nib の形のままのもの: 知らせの文言（`ignorecase=on`・Vim の `  ignorecase` / `noignorecase` ではない）、`:set` と `:setl` だけ（一覧の表示）は今どおり断る。
8. 契約: `--ex-settings` の `verify_ex_set_form_table`（362 形の受ける / 断るが実測の表と方針の表の通り）・`verify_ex_set_arguments`・`verify_ex_set_short_names`（短い名前はどの形でも長い名前と同じ答え）・`verify_ex_set_fixed_options`・`verify_ex_set_arguments_controller`（2 つ変えても保存 1 回）。fixture は `ex-set-form-` の 113 件（`register` 欄 9 件・`nows` × 行末の幅の無い当たり `ex-set-form-nows-eol-` の 8 件は #1606 の着地 `searched_landing` `first_match_past` と合わせて Vim と一致）。`--vim-search` の `verify_vim_search_messages` が E385 / E384 の文言を、`--vim-search-incremental` の `verify_incsearch_nowrapscan` が preview と Ctrl-G / Ctrl-T を守る。補完と Ctrl+P の `:` の候補に `set wrapscan` `set nowrapscan`。

あわせて #1607 の 1 つ目: `:s///n`（数えるだけ）の後、キャレットは今の行の最初の非空白へ（範囲がほかの行でも行は動かない・Vim の do_sub の末尾は `old_cursor` へ戻してから置き換えた道と同じ着地: `$` の後のパターンを省いた繰り返し（`:&&` `:~&` `:%&&` `:s`・`endcolumn`）なら `coladvance(MAXCOL)` で行末へ着いて欲しい列も行末、ほかは `beginline(BL_WHITE | BL_FIX)`。`g&` は `:%s//~/&` でパターンを持つので最初の非空白・#1622 のレビュー M1・fixture `ex-subn-caret-` の 22 件）。`;` の番地の 2 つ目は番地の解析（#1566）で扱う。

## 追補（2026-11-25・#2048）範囲だけの行は番地の列のまま engine へ渡し、最後の番地の行へ置く

#1526 の決定 4 が残した違い（範囲だけの行の跳び・`:+2` `:'a` `:1,3` `:1 2` `:%`）を塞いだ。Vim 9.1 の実測は `D:/NeNeNib/temp/x8-2048/`（`result.txt` `result2.txt` `result3.txt`・`-es` と `--not-a-term` の両方）、fixture は接頭辞 `ex-range-only-` の 80 件（うち viewport つき 39 件・VISUAL の `:` の後に打った数 `'<,'>3` は `'>` の 3 行下・#1540）。

1. **入口は 1 本。** 範囲の後ろが空の行は `range_only` が受け、`ExResult::line`（`ExLineRequest{ExRange}`）に番地の列を書いたまま置く。`line_command`（数字だけ・`$` だけ）と `ExRelativeLineRequest`（`.` `.,.+N`・controller がキャレットの行から足していた）は消した。`'<,'>` だけの行は番地の無い要求で、ほかの範囲だけの行と同じく `ran_ex_result` → `engine_source` → `stepped_vim` の道で engine へ渡り、engine の `vim_line_jumped`（オペレータ待ちは `vim_command_operated`）が番地の無い要求を動かさない 1 か所（#1526 の決定 4 のまま・R16 の R1）。`jump_to_line` は通常モードの「行: 」の口だけで、番地 1 つの同じ要求を渡す。
2. **行に解くのは engine の 1 か所。** `vim_line_jumped` が `detail::ex_line_resolved`（`VimStepSubstitute.cpp` の `landing_line`・番地の基点は `:s` `:d` と同じ `address_base`）で行に解き、`{N}G` と同じ着地（`document_last`・最初の非空白・欲しい列）へ置く。規則は Vim の `ex_range_without_command` の実測のとおり: 行き先は最後の番地の行（`:1,3` は 3・`:1,3,7` は 7・`:2,` はキャレットの行）・本文の行数を超えたら最後の行（`:+99` `:$+1` `:1,99`）・0 は 1 行目（`:-5` `:0,0`）・負で断るのは最後の番地だけ（`:-9` `:1-2` `:3,-9` は E16・`:-9,3` は 3 行目）・マークが無ければ E20・**逆向きは問わない**（`:3,1` は 1 行目・`:'b,'a`）・`;` の後ろは前の番地の行の上だけを本文の中へ寄せた行から（`:99;+1` は最後の行・`:-9;+1` は -3 なので E16・`d:-9;+1` も断る・Vim の `parse_cmd_range` は行が 0 より大きいときだけ `check_cursor` する・R16 の M1）。`''` は置かない（`:+2` `:'a` `:1,3` の後の `''` と `<C-o>` は前のまま・実測）。`.` と録画と undo には関わらない（`x:+2<CR>.` は `x` を繰り返す。前の版は `:N` の着地が `.` の直前の変更を捨てていて `x:7<CR>.` が何もしなかったので、`vim_line_jumped` が `last_change` を保つ形に直した・fixture `ex-range-only-number-then-dot` ほか 3 件）。
3. **断りは engine の報せと `refused`。** `E16: Invalid range` と `E20: Mark not set`（`:d` と同じ `VimSearchNoticeKind`）で、キャレットは動かず、再生を打ち切る（`ran_ex_result` が `stepped_vim` の答えを返す）。`%` の直後に区切りでない字が続く行（`:% 2` `:%+1` `:%%`）は Vim が命令として読んで E492 にするので、`range_only` が `unknown_command` で断る（`:%,5` `:1,%` は受ける・`percent_followed`）。
4. **オペレータ待ちの `:` も同じ要求。** `d:+2` `d:'a` `d:1,3` `d:3,1` は `VimCommandMotion.line` に同じ要求を渡し、`vim_command_operated` が同じ 1 本で行に解く。解けなければオペレータを捨てて断る（`d:'a` のマークが無い・`d:-9`）。#1549 の表の「範囲だけの跳び」の行はこれで消える。
5. **`-es` の Vim は Ex モードなので、2 つの行が違う範囲だけの行を `:print` として流す**（逆向きと本文の外は E16・`''` を置く）。本物の窓の Vim はそうしないので、番地が 2 つ以上の fixture と断りの fixture は viewport つき（`--not-a-term`）で測った。**NORMAL で打った `:'<,'>`（と `d:'<,'>` `y:'<,'>`）は、窓の Vim では動かない**（入力行がちょうど `'<,'>` のときは番地を評価せず、マークが無くても E20 を出さない・`d:'<,'>` は何も消さない・鍵の流し方と初期化を変えても同じ・R16 の実測 `D:/NeNeNib/temp/r16-2089/`）。`-es` は Ex モードの print で `'>` の次の行へ行く（決定 9 の `use_plus_cmd` の `'<,'>+`）ので、どちらも `'>` の行ではない。#1526 の決定 4・決定 8 の表と #1549 の表の「`'>` の行へ飛ぶ」「`'>` の行までの移動」はどの足場の Vim の答えとも合わないので訂正した（Nib の「動かない」が Vim と同じ・fixture `ex-range-only-visual-marks-typed-in-normal` ほか 2 件）。前に空白・Tab・`:` が付く（`: '<,'>`）か後ろに番地の字が続くと、Vim は普通の範囲として動く（Nib は評価の前に前後の空白を落とすので ` '<,'>` は動かない・残す違い）。
6. **入れなかった形**（検索の番地と、`;` の後ろで断ったときのキャレットは 2026-12-24 に入れた・#2084 #2343・ADR 0168 の追補）: 検索の番地（`:/pat/` `:?pat?` `:/pat/+1` `:\/` `:\?` `:\&`）。Vim は番地の中で `do_search` を丸ごと流し、直前の検索のパターン・向き・行の足し（`:/foo/+1` の後の `n` は当たりの 1 行下へ着く）・検索の履歴を書き換え、`wrapscan` と E486 / E385 / E384 / E35 / E33 に従う（実測）。番地の読み（`parsed_ex_range`）は `:s` `:d` `:g` と共用の 1 本なので、検索の番地は範囲を取る命令の全部に同時に効き、行に解く口が検索の状態を返す形に変わる。ADR 0168 の決定 1 の設計の判断が要るので、この段では足さず（今までどおり `Unknown command`）、別の Issue にする。ほかに残した違い: `;` の後ろの番地で断ったとき Vim はキャレットを前の番地の行に残す（`:8;-9` は 8 行目で E16・Nib は動かない）・大きすぎる足し（`:+99999999999999999999999`）は Vim が E1247、Nib は最後の行・先頭に空白のある ` '<,'>` は Vim が `'>` の行へ、Nib は動かない・`:+2|` は Vim が受け、Nib は `|` を断る。

## 追補（2026-12-07・#2213 の段 1）`:set whichwrap=` は判定の 1 本 `vim_wraps` と、保存しない窓の値

> 2026-12-09 から: 値は `settings.v8` の鍵 `whichwrap` に保存する（ADR 0196 の 2026-12-09 の追補・#1991）。下の決定 2 の「保存しない・窓の記憶」は段 1 の形の記録。

Vim の `'whichwrap'`（`ww`）を `:set` の族に足した。形と動きは Vim 9.1（`-u NONE`）の実測に合わせる（道具 `D:/NeNeNib/scripts/20261207/2213/` の `p1.vim` `p2.vim`・fixture は接頭辞 `ww-`・単体の表は `tests/unit/ExWhichWrapTests.cpp` の 36 形）。

1. **旗 → 行をまたぐかの判定は core の `vim_wraps(VimWhichWrap, VimWrapKey)` の 1 本。** 旗の字の表は `VimWhichWrap.hpp` の `vim_wrap_letters` の 1 つで、値の文字列から旗の組を作るのは `vim_which_wrap_of`。鍵ごとに旗の字を比べる所を作らない。NORMAL / VISUAL の左右の鍵は `vim_horizontal_action_for` が引き、旗があれば行をまたぐ `<Space>` `<BS>` の動作（`space_right` `space_left`）、無ければ `h` `l` の動作（文字の鍵は `normal_bindings` の行・特別な鍵は同じ表の行）。Vim の nv_left / nv_right は鍵によらず同じ道で、違うのは端で隣の行へ移るかだけなので、動作を新しく作らない。`x` `X` `s` `<Del>` は Vim の nv_optrans が `dl` `dh` `cl` と読み替えるので、`l` `h` の鍵の行を引いて同じ動作の範囲を通す（`<Del>` は `x` なので `l` の旗・#2213 のレビュー M1）。旗で動きが変わった `x` `X` は保留の `d` を立てて `dl` `dh` と同じ `operated` へ流し、exclusive の言い換え（範囲が 1 桁目で終われば前の行の終わりへ・行単位への読み替え）も同じ道で受ける（2 回目のレビュー M1・`G0X` は `"
"` の行単位）。旗が無いときは今までの `performed` の道のまま。`~` は `VimWrapKey::tilde`、INSERT の `<Left>` `<Right>` は `insert_left` `insert_right`。
2. **値は保存しない。** 字下げの値（ADR 0196）と同じ窓の記憶で、`EditorState` が文字列（`:set ww?` の答えと `+=` `-=` `^=` の計算に要る）と、置いたときに 1 回だけ解いた旗の組を持つ。`ExResult.whichwrap` は `settings` を立てないので `settings.v7` にも `session.v2` にも書かない。タブと split をまたいで 1 つ（Vim の global と同じ）。覚えさせるのは `settings.v8`（D124 の段 2）で、この段では足さない。
3. **既定は Vim の `b,s`。** 既定のままの動きは今までと同じ（`<BS>` `<Space>` だけが行をまたぐ）。`&` `&vim` は `b,s`、`&vi` は空。
4. **値の書き方は Vim の stropt_get_newval の形。** `=` `+=` `-=` `^=` は閉じた enum の `switch` で分け、最後に重なった旗を消す（stropt_remove_dupflags の P_ONECOMMA の形）。入口は今の `:set` の 1 本（`canonical_option` → `read_set_option` → `unknown_fallback` → `which_wrap_option`）。名前の字の判定は `ex_option_letter` の 1 本を共用する。補完と Ctrl+P の `:` の候補には載せない（空の値も Vim が受けるので、#1527 の規則では選ぶとすぐ空の値で実行され、旗が全部消える。値を取る設定の候補を差し込むだけにする形は ADR 0023 の決定 10 の書き直しが要るので別の Issue・2 回目のレビュー m1）。打った行 `set ww=h,l` は今までどおり打った行の候補として実行される。
5. **残る Vim との違い**: E539 は `E539: Illegal character` だけで、Vim の字と打った形（`<z>: ww=b,z`）を添えない（`ExFailure` は値を持たず、打った形は `canonical_option` で長い名前へ写した後にしか届かないので、添えるには失敗の和型と写しの両方を広げる。手引きの 03-vim に書いた）。`ww!` は Vim が値を表示してから E488、Nib は E488 だけ。REPLACE モードは Nib に無いので、`[` `]` の REPLACE の側は無い。Vim の `<C-h>` は Nib の Vim の鍵に無い（窓が Backspace として送る分は `b` で動く）。

## 追補（2026-12-28・#2196）知らない option の扱いは ADR 0207

Vim に在る option の名前を受ける・知らせる・断るの分けと、`E518: Unknown option: <引数>` の文は [ADR 0207](0207-set-takes-every-vim-option-name-from-one-measured-table.md)（#2336）の名前の表が決める。上の決定 3 と 2026-11-13 の追補（#1561）のうち「知らない option は断る」「`all&` を断る」「`tabstop` は 8 だけ」はその時の形の記録で、断った行がマクロと `.` を打ち切る決めは変わらない。

## 追補（2026-12-28・#2221）Ex の候補に、Nib が実行できる命令の名前を足す

`:` の補完と Ctrl+P の `:` の候補に、#2191 以降に足した命令の名前が無かった。

1. **足した名前**: `tabedit` `tabfirst` `tablast` `tabonly` `tabmove` `file` `bnext` `bprevious` `bfirst` `blast` `bdelete` `enew` `split` `vsplit` `new` `vnew` `close` `resize` `vertical resize` `grep` `registers` `jumps` `changes` `messages` `ascii` `pwd` `checktime`（表 `command_name_candidates`）。どれも引数なしで完結する命令で、面から選ぶと今の候補と同じく実行する（値を待つのは `=` で終わる候補だけ・ADR 0023 の決定 11）。
2. **並び**: 表 `command_name_candidates`（行は `ExCommandCandidate`）は `map` の後・文書の命令の前に読む。`b` `e` `m` を打ったときの先頭（`buffer` `edit` `marks`）は変わらない。`file` だけは `files` より前に置く（後ろに置くと `file` を全部打っても先頭が `files` になる。Vim の `:f` も `:file`）。
3. **足さなかった名前**: 同じ命令の別名（`tabNext` `tabrewind` `bNext` `brewind` `display`）、引数が無いと必ず断られる命令（`delmarks` `global` `vglobal` `move` `copy` `mark` `read` `setlocal` `setglobal`・選ぶと実行するので失敗しか出ない）、本文を変える命令（`substitute` `delete` `join` `put` `retab` `center` `left` `right` `sort`・候補の列は Ctrl+P の面と共用で、面から本文を変えない決定 10 に当たる）、本文は変えないが行やバイトの番地に働く命令（`yank` `goto`・選ぶだけでは番地を渡せない）。`edit!` `delmarks!` も載せない。
   - **面では前方一致のときだけ当てる**: `command_name_candidates` の行は、面で打った字を前方一致で持つときだけ候補になる（絞るのは `append_command_names` の 1 か所・表に載ることが印）。前から在る候補の当たり方（部分列）と並びは変えない。部分列で当てると、候補に無い `:delete` の先頭が `bdelete`、`:move` の先頭が `tabmove` になり、Enter で保存済みのタブが黙って閉じるため。
   - **取り下げた案**: 「前方一致の候補が無く、Ex の解析が候補に出さない命令に解く語は 0 件にする」。実測すると、前から出ていた候補が消えた: テーマの `kanagawa` `koehler` `kimbie`（`:k{x}` と読む）と `scarlet`（`:s` のフラグと読む）、`display` → `set display=grid`、`join` → `set joinspaces`、`read` → `set autoread`、`d` や `mo` のような打ちかけ。
4. **守り**: `tests/conformance/test_probe_candidates.py` が、`ExResult.cpp` と `Ex*Command.cpp`（`ExSetCommand.cpp` を除く）から、名前の表・`…_name = "…"`・`abbreviates(…, "…")` の形の命令の名前を字面で集め、候補にも `NOT_OFFERED`（理由つき）にも無い名前があれば落とす。**落ちない形**: その場で比べる名前（`name == "t"`・`k`・`>`・`<`・`colorscheme`）と、これらのファイルの外で読む命令。候補が解析関数のどれかに当たることは `verify_ex_command_table`、引数なしで受けることは `verify_ex_named_commands` が守る。
5. **測る道具**: 候補の無い入力の費用を測る `command-input-ex-short-1024` `command-input-palette-short-1024` `command-input-controller-ex-64` は、入力を `a`（`ascii` に当たるようになった）から、どの候補にも当たらない `z` に替えた（字数と測る操作は同じ）。面の見本は `:` の無い入力だが、probe の照合が入力行の補完も空であることを見るので同じく替えた。この 3 本は入力が変わったので、変更前の exe とは `compare-probes` で比べられない。
