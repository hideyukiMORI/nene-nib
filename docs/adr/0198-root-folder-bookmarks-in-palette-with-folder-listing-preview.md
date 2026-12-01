# ADR 0198 — root（開いたフォルダ）をブックマークし、Ctrl+P の `*` で選ぶ。プレビュー欄はフォルダの直下の一覧を出す

- 状態: 提案（下調べの席 A4・2026-12-01。記号と無くなったフォルダの扱いは hide が 2026-12-01 に見本の 5 問を全部おすすめで決めた（D128）。受理は段 R1 の実装の後）
- 日付: 2026-12-01
- Issue: #1978・関係 #1932（ADR 0197）
- 前提: ADR 0063（ブックマーク）/ 0060 / 0062（`FolderPort`）/ 0162（エクスプローラー・`set_explorer_root`）/ 0189（プレビュー欄）/ 0161 の追補（言語サーバーの root の上限）/ 0167（全文検索の root）
- 規則: FR-006・FR-010・FR-022、D29 / D36 / D37 / D85 / D95 / D96、ARC-001 / ARC-007 / ARC-010、CPP-002 / CPP-005

## 文脈

hide の願い（2026-11-23）: root をブックマークし、Ctrl+P でブックマークの一覧を出し、焦点を動かすとそのフォルダのファイルの一覧をプレビューに出したい。今の root は設定 `root` の 1 つで、変える道は `set_explorer_root` の 1 本（`:set root=`・Ctrl+Shift+R・D85）。ファイルのブックマークは `bookmarks.v1`（1.0.0 から読み書き）。

## 決定

1. **フォルダのブックマークは別のファイル `folders.v1`。** `bookmarks.v1` に混ぜない（1.0.0〜1.2.0 はフォルダの行をファイルとして開こうとする）。形・上限・読込失敗で上書きしないことは `bookmarks.v1` と同じ（ADR 0063）。port は `FolderBookmarkPort{read, write}`、値は `FolderBookmarks{std::vector<core::FilePath> folders}`。
2. **一覧は `*` に混ぜる。** `PaletteScope::bookmarks` のまま、フォルダの候補に `PaletteOrigin::folder_bookmark`（補足は「フォルダ」）。並びはフォルダが先、次にファイル（どちらも登録順）。`*` を打たない files の検索にもフォルダの候補は出す。読むのは Ctrl+P を開くとき（`bookmarks.v1` と同じ時・同期）。（見本の Q4・`*` に混ぜる・施主の決め D128）
3. **付け外し。** 操作 `toggle_root_bookmark`「今のフォルダのブックマーク」を `EditorOperation` の末尾に（鍵なし・F1 の一覧）。root が空なら 1 行知らせる。`*` の一覧でフォルダの行を選んで `toggle_bookmark`（Ctrl+D / Ctrl+Shift+D）なら外す（`bookmark_target` がフォルダの候補も返す）。
4. **選ぶと `set_explorer_root` の 1 本で root を切り替える。** 新しい設定の鍵は要らない（`root` は v1 からある鍵）。変わる物: エクスプローラーの木・`!` の範囲・言語サーバーの root の上限（次に決める文書から・動いているサーバーは止めない）。変わらない物: 開いているタブ・`/`（今のファイルのフォルダ）。
5. **無くなったフォルダは残して 1 行（D37 と同じ）。** 選んだときに `set_explorer_root` の前に有るかを確かめ（`FilePort` の 1 回・使う人の操作の道）、無ければ切り替えずに 1 行知らせる。（#1978 の本文の「外す」は履歴の D30 の形で、ブックマークの D37 と食い違っていた。見本の Q5 で hide が D37 と同じ「残す」に決めた・D128）
6. **プレビューはフォルダの直下の一覧。** `PreviewSnippet` に `listing`（`std::vector<PreviewListingRow{std::string name; bool folder;}>` と「ほか N 件」）を足し、`lines` と `listing` と `notice` のどれか 1 つだけが値を持つ。読むのは `FolderPort` の `entries`（隠しは出さない・並びは `listed_before`・最大 `finder_preview_line_limit`）。port は 1 つで新しい要求が前をやめるので、エクスプローラーと `/` の譲り合い（`folder_live_`・`folder_busy`）に 3 人目として入る（面を開いている間はエクスプローラーより先・`/` の読みが終わってから）。直近 8 つを `FinderPreviews` と同じ数だけ持ち、面を閉じたら捨てる。届くまで空。描くのは `PreviewPanePainter`（フォルダの絵はエクスプローラーの形・新しい色のトークンは足さない）。
7. **段。** R1 = 決定 1〜5。R2 = 決定 6。

## 強制

- 出どころの switch: **active**（CPP-002）。
- 契約: `--command-palette`（フォルダの候補・並び・Ctrl+D）・`--finder-preview`（券・保持・届くまで空・エクスプローラーの読みを捨てない）・adapter の読み書き（読込失敗で上書きしない）。
- 静かな道: 起動・開く・切り替え・保存・打鍵で `FolderBookmarkPort` を呼ばない（`verify_quiet_paths`）。

## 結果

- ファイルとフォルダのブックマークが 1 つの一覧で選べ、root の切り替えは今の 1 本の道を通る。
- 限界: Ctrl+P を開くときの同期の読みが 1 つ増える（小さなファイル・D の HDD の profile では数 ms 増え得る。`key-to-frame-palette-5000` で悪化なしを示す）。フォルダのプレビューは直下だけ。

## 却下した選択肢

| 案 | 理由 |
|---|---|
| `bookmarks.v1` に混ぜる | 旧版がフォルダの行をファイルとして扱う |
| 設定に root の列を足す | settings.v6 は閉じた。設定の値でもない（ADR 0063 と同じく登録はファイル） |
| プレビュー専用の port を作る | 同じフォルダの読みの道が 2 本になる（ARC-001） |
| 選ぶとそのフォルダのファイルを開く | 願いは「root を切り替える」 |
