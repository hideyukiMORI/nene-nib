# R1 root のブックマーク（#2102・#1978 の段 R1）— 途中の状態

- 枝 `feat/2102-root-bookmarks`（起点 `64bc5861`）・作業木 `D:\NeNeNib\worktrees\root-bookmarks`・build は `build/`（Debug・Ninja）。
- 止まった理由: `D:\NeNeNib\temp\gate-hold` が出た（設計席の速さのゲート）。ビルドと試験を止めた。

## 済んだ事（WIP commit に入っている）

- 決定 1: `FolderBookmarks` / `FolderBookmarkPort`・`Win32FolderBookmarkAdapter`（`folders.v1`）。codec は `decode_bookmark_paths` / `encode_bookmark_paths` の 1 本に寄せ、
  ファイルの読み書きは `BookmarkFile.{hpp,cpp}` の 1 本（bookmarks.v1 と共用・第 2 の道なし）。付け外しは `paths_toggled` の 1 本。
- 決定 2: `PaletteOrigin::folder_bookmark`（scope は bookmarks・files にも出る・補足「フォルダ」）。`palette_entries` はフォルダを先頭に置く（kind は `land`・command は経路）。
- 決定 3: `EditorOperation::toggle_root_bookmark`（末尾・鍵なし・両モード）→ 意図 `ToggleRootBookmark`（variant の末尾）→ `toggle_folder_bookmark`。root が空なら 1 行。
  `bookmark_target` は `BookmarkTarget{path, BookmarkPlace}` を返し、`*` のフォルダの行の Ctrl+D はフォルダを外す。
- 決定 4・5: `choose_folder_bookmark` → `FilePort::folder_exists`（新しい純仮想・Win32 は GetFileAttributesW）→ `set_explorer_root`。無ければ 1 行・登録は残す。
- UiMessage 7 値（末尾・3 列）、README・manual 3 言語・`eng/window_driver.py` と `test_frame_capture.py` に `folders.v1`。
- 試験: `tests/unit/FolderBookmarkTests.cpp`（`--command-palette` と `--bookmarks` から呼ぶ）・`verify_quiet_paths` に folders の回数・adapter の試験・OperationsTests の表。

## 残り

1. `nib_tests` などのビルド（最後の失敗は gate-hold で止めた回。BookmarkTests の曖昧な呼び出しは直してある）。
2. `tests/performance/OperationChoiceProbe.cpp` の期待（expected_2/3/4 に行を足す・checksum の更新）。まだ触っていない。`ctest -R nib_probe_expectations` が落ちるはず。
3. 試験の実行（scope ごと）・conformance・symbols・format-check・`git diff --check`・draft PR。

## 設計席に見てほしい所

- フォルダを候補の列の先頭に置いたので、`*` を打たない Ctrl+P の空の一覧でもフォルダが先頭（選択 0 がフォルダ）になる。ADR は `*` の並びしか書いていない。
- `FilePort` に `folder_exists` を足した（ADR の「FilePort の 1 回」に当たる既存の口が無かった）。

## 2026-12-01 の 2 回目（設計席の答えの後）

- 答え 1 は案 A にした: `scored_positions` の点に出どころの段 `origin_tier` を足した（`*` はフォルダ以外に段、files はフォルダに段）。並べ替えは `in_score_order` の 1 回のまま。
  `location_only_penalty` は max/2 → max/4、段は max/2。空の Ctrl+P の最初の行はタブのまま（試験 `verify_folder_candidates`）。ADR の追補は要らない（`*` はフォルダが先のまま）。
- 答え 2: `verify_quiet_paths` の 3 つの道すべてで `folder_checks() == 0` を縛った。
- `tests/performance/OperationChoiceProbe.cpp` は commit していない: expected_2 / 3 に行を足し、checksum と expected_4 の位置を出す `DBG-REMOVE` の一時の印字を入れてある。
  ビルドして `nib_perf_probes --expectations` の標準エラーから値を写し、印字を消してから commit する。
- まだ gate-hold の間で、ビルドも試験も回していない。
