# ADR 0197 — Vim のマークは Ctrl+P の `'` で一覧にし、行番号の右の余白に字を見せ、閉じた後は `marks.v1` に残す。通常モードの行のブックマークは同じ表の空いている字

- 状態: 提案（下調べの席 A4・2026-12-01。見え方と鍵は hide が 2026-12-01 に見本の 5 問を全部おすすめで決めた（D128）。受理は段 M1 の実装の後）
- 日付: 2026-12-01
- Issue: #1932・関係 #1085（大文字のマーク）・#793（undo とマーク）・#1978（ADR 0198）
- 下調べ: `D:/NeNeNib/outputs/20261201/plan-marks-root-1932-1978.md`・Vim の実測 `D:/NeNeNib/temp/a4-marks/results.txt`・見本 `D:/NeNeNib/evidence/design-20261201/marks-root.html`
- 前提: ADR 0152（マークは文書の値）/ 0060（記号の表）/ 0062（候補の列は開くときに 1 回）/ 0063（ブックマーク）/ 0078（操作の表）/ 0189（プレビュー欄）/ 0172（起動画面の裏の読み）/ 0004（worker と port）
- 規則: FR-006・FR-026、D29 / D36 / D37 / D82 / D95 / D96 / D117、ARC-001 / ARC-003 / ARC-007 / ARC-010 / ARC-012、CPP-002 / CPP-005、QLT-014

## 文脈

hide の願い（2026-11-21・11-23）: Vim の `ma` などのマークを telescope のようにプレビューつきの一覧で管理して跳びたい。付けたマークを行番号の横に見せたい。決めは「常に見せる・閉じた後も残す・通常モードにも足す」（#1932 のコメント）。

今の Nib は `m{a-z}` `'{a-z}` `` `{a-z} `` `''` `'.` `'^` を持つ（ADR 0152）が、`:marks` `:delmarks`・一覧・行番号の横・残す仕組みが無い。マークは文書の値（`DocumentState::marks`・`core::VimMarks`）で、タブごとに 1 つ。

本物の Vim（9.1・oracle と同じ起動）の `:marks` は `'` → a〜z → A〜Z → 0〜9 → `"` `[` `]` `^` `.` `<` `>` の順に、行・0 始まりのバイトの桁・先頭の空白を飛ばした行の中身を並べる。絞り込み `:marks abc` に当たりが無ければ E283。

## 決定

1. **一覧は Ctrl+P の出どころ `marks`。記号は `'`。** `palette_marks` に `{'\'', PaletteScope::marks, UiMessage::palette_mark_marks, PaletteMarkHint::always}` を 1 行、`PaletteScope::marks` と `PaletteOrigin::mark` を 1 値ずつ（落ちた switch を直す）。`palette_previews(marks)` は true。Ex の `:marks [字の列]` は `palette_names` に `{"marks", 5, PaletteScope::marks}` を足し、引数を検索の文字として渡す（`:marks abc` は `'abc`）。
2. **候補は今の文書のマークだけ。面を開くときに 1 回作る。** 並びは Vim と同じ（`'` → a〜z → `^` → `.`。Nib が持つ物だけ・大文字は #1085 で a〜z の後ろに入る）。1 行は「字・行・行の中身（先頭の空白と Tab を飛ばす）」、補足は `行:桁`。候補は `CommandChoiceKind::land`、command は控えの表 `palette_vim_marks_`（型 `PaletteVimMark{core::TextPosition at; PreviewAnchor anchor; char name;}`）の位置。診断の候補（#1939）と同じ形で、新しい道を作らない。絞り込みは `listed_positions` の 1 本（字と中身の両方が当たる）。
3. **プレビューは今の文書の手元の窓。** `preview_target` は今のタブの位置を返し、`preview_anchor_of` はマークの行と桁の 1 字を返す（ADR 0189 の決定 4 の「開いているタブは port を呼ばない」のまま）。
4. **選ぶと `` `{字} `` と同じに桁まで跳ぶ。** `set_context_mark()` → `PlaceCaret`（`land_palette_diagnostic` と同じ）。一覧の上の `toggle_bookmark`（通常 Ctrl+D / Vim Ctrl+Shift+D）は、選んだ行がマークなら**そのマークを消す**（`bookmark_target` の隣に `mark_target` を置き、`run_operation` の 1 本が分ける）。
5. **`:delmarks`** は Ex の命令として足す（`:delm[arks] {字・範囲}`・`:delmarks!` は a〜z を全部）。字の無い・範囲の逆は Vim と同じ E475。fixture は消した後の `` `a `` の結果で縛る（`-es` で測れない形は viewport つき）。
6. **行番号の欄の右の余白に、その行のマークの字を 1 つ `accent` で描く。常に見せ、設定の鍵を足さない。** 2 つ以上なら字の右肩に `accent` の点（全部は一覧で）。巨大な行の印 `»` と同じ所なので、両方の行ではマークを描く。frame に `LineView.mark`（`std::optional<char>` と「ほかにもある」の真偽）を足し、application が見えている行ごとに引く（frame ごとに 26 本を行で並べた表を 1 回作る）。字の layout は欄の保持 `gutter_layouts_` に入る。クリックは 1 段目では何もしない。（見本の Q2=A・施主の決め D128）
7. **通常モードの行のブックマークは、同じ表の空いている字。** 操作 `toggle_line_mark`「この行のマーク」を `EditorOperation` の末尾に足し、Ctrl+F2 で両モード。行にマークが無ければ a から空いている最初の字を付け、あれば（Vim で付けた字も含めて）その行の字を全部外す。26 本が埋まっていれば 1 行知らせる。跳ぶのは Ctrl+P の `'`。F1 の「次のマーク」「前のマーク」（鍵なし・行の順）を足す。F2 は名前の変更（D117）なので使わない。（見本の Q3・次と前は鍵なし・施主の決め D128）
8. **閉じた後は `marks.v1` に残す。** 置き場は設定の隣（`beside_local_settings("marks.v1")`）。中身はファイルのパスごとの a〜z（行・桁）で、最近閉じた 100 ファイルまで（Vim の viminfo の既定 `'100`）。書くのはタブを閉じるときと窓を閉じるとき（履歴の `remember` と同じ所・読む → 足す → 書く・ほかの窓の分を失わない）。読むのは最初の frame の後に裏で 1 回（新しい port `MarkStorePort{request(), collect()}`・ADR 0172 の起動画面の読みと同じ形）。届いた表は application が持ち、開いている文書と後から開く・読む文書（`vim_marks_opened` を呼ぶ 4 か所の後）に当てる。当てるのは、その文書の名前つきのマークがまだ空で、開いてから本文を変えていない（`EditHistory::revision()` が開いた時のまま）ときだけ。行が本文の外のマークは捨てる。起動・開く・切り替え・保存・打鍵の道では port を呼ばない（`verify_quiet_paths` は最初の frame の後の 1 回を数える）。`'` `.` `^` は残さない。
9. **費用。** 面を開くときに ≤30 行を足す・frame ごとに見えている行のマークを引く・最初の frame の後に 1 回読む・閉じるときに 1 回書く。打鍵の道は 6 だけで、`key-to-frame-single` の悪化なしを段 M2 で示す（QLT-014）。
10. **段。** M1 = 決定 1〜5。M2 = 決定 6。M3 = 決定 7。M4 = 決定 8。

## 強制

- 記号の表と出どころの switch: **active**（CPP-002・既存）。
- `:marks` の並び・先頭の空白・E283: 契約 `--vim-marks`（Vim の実測の文字列を写す・oracle の測定コードは変えない）。
- `:delmarks`: fixture（oracle）。
- 静かな道: `verify_quiet_paths`（数を 1 つ足す）。
- 色はトークンだけ: **active**（ADR 0008 決定 8）。

## 結果

- 一覧・行番号の横・残し方が Vim のマークの 1 つの表に乗る。通常モードの使う人も同じ一覧で跳べる。
- 限界: ほかのタブのマークは一覧に出ない（Vim の `:marks` と同じ・#1085 で大文字を足すときに広げる）。外のエディタでファイルが変わっても残した行は追わない。undo はマークを戻さない（ADR 0152・#793）。26 本を超える行のブックマークは持てない。

## 却下した選択肢

| 案 | 理由 |
|---|---|
| 通常モードに字の無い別のブックマーク | 表・一覧・行番号の横・残す置き場がもう 1 つずつ要る（ARC-001） |
| `session.v2` に残す | 開いていたタブの分しか残らない（「閉じた後も残す」に足りない） |
| `history.v1` の行に足す | 1.0.0〜1.2.0 の読みを壊す |
| 開くたびに同期で読む | 開く道でファイルに触れない約束（ADR 0060 の決定 8・ADR 0159 の決定 10） |
| 行番号の左に札 | 5 桁の行で欄に入らず、欄を広げると本文が横にずれる |
| `:marks` を Vim の表の形で出す | 画面の文の表が 1 つ増える。Ctrl+P の一覧が同じ情報を持つ |

## 2026-12-01 の追補（実装での実測）

段 M1（#2100・PR #2101）の実装で Vim 9.1 を oracle と同じ起動で測り直した（`D:/NeNeNib/temp/marks-list/delmarks-results.txt`・道具 `D:/NeNeNib/scripts/20261201/marks-list/measure_delmarks.py`）。決定の本文は書き換えず、実装は次の実測に合わせた（設計席が受理）。

1. **`:delmarks` の誤りは 3 つ。** 引数の無い `:delmarks` は E471: Argument required、`!` と引数の両方（`:delmarks! a`）は E474: Invalid argument、範囲の逆・両端の種類の違い・端の無い範囲・表に無い字は E475: Invalid argument: {そこから後ろの字面}。E475 は左から読んで止まり、止まる前の字はもう消してある（実測 `:delmarks b x-a` は b を消して E475）。範囲つきの `:1delmarks` は E481。決定 5 の「字の無い・範囲の逆は E475」は、この 3 つに読み替える。
2. **`:delmarks!` は Vim の clrallmarks と同じ範囲。** a〜z・`.`・`^`・変更の列（`g;` は E664 になる）を消し、`''` と `gv`（前の選択）は残す（実測 `bang` `bang-gsemi` `bang-gv`）。決定 5 の「a〜z を全部」より広い。
3. **限界: `:delmarks <` `>` は断る（unsupported_argument）。** Vim は前の選択の片方の端だけを消すが、Nib は前の選択を 1 つの値で持つため、片方だけは消せない。
4. **限界: `:marks {字の列}` の引数は `'` の一覧の検索の文字のまま（決定 1）。** Vim の `:marks abc` は「a・b・c の字のマーク」という字の集合だが、Nib の絞り込みは題名と行の中身の部分列なので、`abc` が a の行に当たらないなど Vim と結果がずれることがある。当たりが無いときの E283 だけは Vim の意味（引数の字の集合に置いてあるマークが 1 つも無い）で判定し、一覧を開かずに断る。
5. **決定 4 の分け方の読み替え。** 一覧の上の `toggle_bookmark` は、ui が今までどおり `ToggleBookmark` を送り（`press_bookmark_key` と `run_toggle_bookmark`）、controller の `accept(const ToggleBookmark &)` の入口が「一覧が `'`（marks）ならマークを消す（`delete_listed_mark`）」と分ける。`mark_target` は置かず、`run_operation` でも分けない。ui に判断を置かない分この形を正とし、段 M3 の `toggle_line_mark` もこの入口の形に合わせる（#2101 のレビュー R3）。
6. **`:delmarks` の注釈（#2101 のレビュー R1・実測 `quote-mid` `quote-first` `quote-escaped` `escaped-then-a` `quote-then-caret`）。** Vim の `:delmarks` は `\` の付かない `"` から後ろを注釈として捨てる（`:delmarks a"b` は a だけを消す・`:delmarks "a` は引数が空で E471・`:delmarks A 1 "[]^` の `^` は残る）。`\"` は `"` の印で、Nib は持たないので何もしない。字 → 消すマークの対応は core の `vim_mark_deletion_marked` の 1 本で、`:delmarks` の字面と一覧の上の Ctrl+D の両方が通る（ARC-001・レビュー R4）。`:delmarks a|b` の `|` は Vim では命令の区切りだが、Nib の Ex は `|` で続けて流さない（今までどおり断る）ので限界のまま。

## 2026-12-16 の追補（状態を見るだけの命令・#2193 の段 2）

マークの一覧と同じ面に、状態を見るだけの Vim の命令を載せる。出力の字面は Vim 9.1 を oracle と同じ起動（`-u NONE -es`・`language messages C`・'columns' 80・`:redir`）で測った（`D:/NeNeNib/temp/2193-stage2/`・道具 `D:/NeNeNib/scripts/20261216/2193-stage2/measure.py`）。`:reg` は必ず名前を並べて測り、oracle の Vim に `"+` `"*` を読ませていない。

1. **一覧は Ctrl+P の面の出どころ 4 つ。** `:reg`（`:di`）は `"`、`:ju` は `<`、`:changes` は `>`、`:mes` は `|`（どれも Windows のファイル名に使えない字で、記号の表 `palette_marks` に 1 行ずつ・案内の行には出さない）。行は Vim の出力の 1 行をそのまま題名にし、Vim の見出し（`Type Name Content` など・訳さない）は面の下の欄（`palette_subject`）に出す。選んでも跳ばずに面を閉じる（`:ju` の行から跳ぶ操作は作らない）。候補は参照の一覧と同じく、その記号を見せるときに `settle_view_lines` が 1 回だけ作り、打鍵・起動・開く・保存の道では作らない。
2. **`:reg {名前…}` は Vim の字の集合。** 並びは `"` → `0`〜`9` → `a`〜`z` → `-` → `*` → `+` → `:`、空のレジスタは出さない、大文字は当たらない。中身は 80 桁から見出しの 11 桁を引いた幅で切り、制御文字は `^J` `^M` の形、行の種類は末尾に `^J` を付ける（core の `vim_register_lines` の 1 本）。`"+` `"*` は使う人が `:reg` `:di` を打ち、名前が空か `+` `*` を含むときだけ `ClipboardPort` から読む（`vim_step` の直前の写しと同じ `clipboard_register` の 1 本・ADR 0051）。Ctrl+P で `"` を打った一覧はクリップボードを読まない。
3. **`:ju` `:changes` は `vim_jumps_cleaned` の後の列を Vim の書式で写す。** 行の中身は先頭の空白と Tab を飛ばし、80 桁から欄の幅を引いた所で切る。行が無ければ `-invalid-`。
4. **`:f` と `Ctrl-G` は `noruler` の形（`"名前" [Modified] line L of N --P%-- col C[-V]`）。** 未保存の印は `save_state_of` の 1 か所、無題は `[No Name]`、空の本文は `--No lines in buffer--`。回数（`{N}Ctrl-G` のフルパスの形）は読まない。オペレータの後ろの `Ctrl-G` は打ち消して断る（Vim の checkclearop・実測 `d<C-g>x` は本文を変えない）。VISUAL の `Ctrl-G` は Vim では選択モードへの切り替えで、Nib は選択のまま何もしない。
5. **`:as` と `ga` は二重字を出さない。** Vim は二重字のある字に `Oct …, Digr …` を出すが、Nib は二重字を持たないので、どの字も `Octal` の形。DEL は Unix の Vim と同じ `^?`（Windows の Vim は DEL を生のまま出す）。桁の数え（#1119）は Windows 版を正本のまま変えず、一覧と 1 行の知らせでは見えない字を見える形にする方を取る（#2313 のレビュー 2 の裁定）。行末は `NUL`。結合文字は Vim と同じに空白を前に置いて続ける。
6. **`:mes` の履歴は意図の出口の 1 か所で集める。** 知らせを立てる口は `with_command_message` の 1 本だが呼ぶ所が多いので口を増やさず、いちばん外の意図の出口（`settle_after`）でステータスに出ている知らせを積む。同じ知らせが意図をまたいで残る間（合図の意図は知らせを消さない）は数え直さず、使う人の意図が知らせを消したら次の同じ知らせを新しく数える。上限は Vim の 200、窓を閉じるまで持ち、ファイルに書かない。`:mes clear` は消す。`:{N}mes` は持たない。限界: 構築の中で意図の外に立てる知らせ（前回のタブの一覧が読めないなど・`restore_session`）は意図の出口を通らないので載らず、最初の使う人の意図が消す。入れ子の意図の中で出て同じ意図の中で上書きされた知らせも載らない。`:reg` の `":` は Nib では打った行を実行の前に持つので、`:reg` の一覧には今の `:reg` の行が載る（Vim は 1 つ前の命令の行・実行の後に入れ替える）。`@:` と `":p` の今の意味を変えないため、この差は限界として残す。
7. **`:pw` は全文検索と同じ root を答える。** Nib は作業のフォルダを持たないので、設定の root か文書のフォルダ（`project_search_root`）を出し、どちらも無ければ 1 行知らせる（`notice_no_working_folder`）。`:f {名前}` の名前の付け替えは作らず、Vim の字面のまま断る（E488）。
8. **INSERT の `Ctrl-g` は前置き（#2313 のレビュー 1）。** `<C-g>` を鍵の名前にしたので、`map` の右辺（defaults.vim の定番 `inoremap <C-u> <C-g>u<C-u>` など）・`:normal`・再生の BEL が INSERT に届く。本文に BEL を入れず、`Ctrl-r` と同じ入力の待ち（`VimPrefix::insert_control_g`）で次の鍵を読む。`u` は undo の区切りで、INSERT の中の移動と同じ道（今のキャレットへの `VimMoveTo` を controller が単位を切って写す）に乗せ、入力の記録（`.` と回数）と始めの位置は変えない（Vim の ins_ctrl_g は Insstart_orig を動かさない・実測 `insert-ctrl-g-`）。`U`（次の左右の移動で区切らない）・`j` `k`（始めの桁へ上下）・ほかの鍵は作らず、次の鍵ごと捨てる。`U` を捨てても区切りが 1 つ増えるだけ。Esc は待ちを取り消して INSERT のまま（Vim と同じ）。窓で INSERT の Ctrl+G を押したときは今までどおり ui が送らない。
