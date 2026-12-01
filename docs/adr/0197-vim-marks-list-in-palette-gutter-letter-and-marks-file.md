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
