# ADR 0199 — 窓の位置と大きさは閉じるときに `window.v1` へ記録し、起動で core の純関数 1 本が「記録どおり」か「初期値」かを決める

- 状態: 提案（実装席・2026-12-05 の下書き。**未決 2 点（下の「設計席に返す問い」）があり、実装の前に止まった**）
- 日付: 2026-12-05
- Issue: #2108
- 前提: ADR 0008（窓・決定 5 の整数の DIP → 物理画素・決定 7 の配置してから見せる）/ 0020（設定はファイル・codec の置き場）/ 0059（前回のタブの一覧・閉じるときに書く）/ 0063 / 0198（設定の隣の別ファイル）/ 0131 / 0132（最初の frame・`DeviceWarmup` と `CoverWindow`）/ 0133 の追補 #1340（`closing_steps`）/ 0135（一時ファイル）/ 0170（設定の面）/ 0196（設定に載せない窓の記憶 `ExWindowState`）
- 参考: NeNe Folio ADR 0108（#891・#904・#936）
- 規則: ARC-001 / ARC-006 / ARC-007 / ARC-010、CPP-002 / CPP-005、QLT-014（起動の速さ）

## 文脈

hide の願い（2026-12-02・2026-12-05）: 閉じたときの位置と大きさを覚え、次に開いたときに戻したい。覚えるかは切り替えられ、画面から外れた記録は適切に扱う。今の本窓は毎回 `CreateWindowExW(..., CW_USEDEFAULT, ...)` で作り、`place_at_screen_centre` が既定の 640×360 DIP を作業領域の中央へ置く（`src/ui/win32/EditorWindowLifecycle.cpp`）。

probe で分かった現物の形:

- 閉じる道は `leave` → `close_through(window_closes)` が `cancel_composition → hide_window → remember_session → release_session_block → destroy_window` を流す。OS の終了（`WM_ENDSESSION`）は `session_ends` で `remember_session` だけ。`EndSession` の値は列を流す**前**（`leave` と `WM_ENDSESSION` の受け手）で作られる。
- 設定の隣の別ファイルは `folders.v1`（#2102）が最新の手本。置き場は `beside_local_settings`、読み書きは `FilePort`（書きは `TemporaryFiles` の道）、codec は **adapters**（`BookmarkCodec`・ADR 0020「DTO と codec は adapters に置き」）。
- 画面の列挙と作業領域（`MonitorFromWindow`・`GetMonitorInfoW`）は今も `src/ui/win32` が読む。ARC-007 の「adapters だけ」は時刻・乱数・ロケール・環境変数・プロセス状態で、窓の系の状態は含まない。
- 設定の面（Ctrl+,）の行は `SettingsSubject = std::variant<EditorFeature, SettingsValue>` で、どちらも `EditorSettings`（`settings.v7`）の値。面は開いたときの写しを持ち、閉じるときに `write_settings` で 1 回だけ書く（下書き → 閉じて保存）。**設定に載らない行は今は無い。**
- `:set` には設定に載らない値の前例がある（`ExWindowState` の `shiftwidth` `expandtab` `shiftround`・ADR 0196）。
- `eng/window_driver.py` の `start` は自分の profile の `session.v2` `history.v1` `bookmarks.v1` `folders.v1` を消している。

## 決定（依頼書の答え 1〜6 と probe から）

1. **置き場は設定の隣の別ファイル `window.v1`。** `session.v2` に入れない。読むのは起動の 1 回（controller の構築の中・窓を作る前）、書くのは閉じるとき（`EndSession` を受けたとき）と「覚えるか」を切り替えたとき。開く・切り替え・保存・打鍵では読まない書かない（`verify_quiet_paths` に port の回数を足す）。`WM_ENDSESSION` の道でも書く（今の `session_ending_steps` は `remember_session` を持ち、同じ `EndSession` を受けるので形がそろう）。書けなくても終了を妨げず、何も出さない（ADR 0059 の決定 3 と同じ）。
2. **形（UTF-8・書きは LF・読みは CRLF と BOM も受ける・鍵は閉じる）**:
   ```
   version=1
   restore=on|off
   placed=yes|no
   x=<符号つき十進>   y=<符号つき十進>          ← 物理 px の画面座標（通常時の左上）
   width=<正の十進>   height=<正の十進>         ← 物理 px
   dpi=<正の十進>                                ← 記録したときの窓の DPI
   maximized=yes|no
   ```
   `placed=no` のときは x 以下を持たない。未知の版・未知の鍵・重複・欠落・範囲外は全体を拒む（`std::expected` と閉じた enum `WindowPlacementFailure`）。読めない・壊れた・未知の版は起動を止めず初期値で開き、`restore` は既定（on）として扱う。次に書くときに正しい形で書き直す。上限は 1 KiB。
3. **選択「覚えるか」も `window.v1` の `restore` に持つ。** `settings.v7` に鍵を足さない（v7 は 1.3.0 で閉じる）。既定は on。off なら初期値で開き、閉じるときに記録を書き換えない（記録は残すが使わない・`restore=off` だけを保つ）。切り替えはその場で「読む → `restore` だけ変える → 書く」（ほかの窓が書いた記録を失わない）。
4. **判定は core の純関数 1 本 `window_fit`。** 入力は記録・画面の列（各画面の作業領域の矩形と DPI）・最小の大きさ（`core::minimum_window(dpi)`）・つかめる帯の高さ。出力は閉じた和型で「記録どおり（矩形と最大化）」か「初期値（最大化の有無）」の 2 つだけ。寄せ直しはしない。整数演算だけ（`std::lround` を呼ばない・倍率の比は `width * 画面の dpi / 記録の dpi` を 64 bit の整数で）。初期値に戻すのは: 未記録 / off / 値が壊れている / 上端の帯の横 160 DIP 以上がどの作業領域にも入らない / 大きさが最小より小さい / 帯が入り大きさも合う画面が 1 つも無い。帯をつかめる範囲のはみ出しはそのまま戻す。
5. **画面の列挙は `src/ui/win32`。** `EnumDisplayMonitors` → `GetMonitorInfoW`（`rcWork`）→ `GetDpiForMonitor`。今も `place_at_screen_centre` が `GetMonitorInfoW` を ui で読んでおり、窓の系の状態は ARC-007 の対象（時刻・乱数・ロケール・環境・プロセス状態）でない。adapters へ移すと HWND の無い port を 1 つ増やすだけで得が無い。
6. **起動の順。** controller が構築の中で `WindowPlacementPort::read` を 1 回呼んで記録を持つ。`EditorWindow::initialize` は `CreateWindowExW` の前に画面を列挙し、`window_fit` の答えの矩形で窓を作る（`CW_USEDEFAULT` と `place_at_screen_centre` は「初期値」の道だけ）。最大化は通常時の位置を検査に通してから `ShowWindow(SW_SHOWMAXIMIZED)` で見せる（通らなければ初期値で最大化）。作った後に実際の DPI が記録と違えば大きさだけ合わせ直す（`SetWindowPos`・見せる前）。`DeviceWarmup` の post・`CoverWindow` の結び・`window_created` / `window_shown` の節目の順は変えない。起動で足す仕事は **`window.v1` の読み 1 回（1 KiB 以下）と画面の列挙 1 回**だけ。
7. **記録の取り方。** ui が `EndSession` を作る所（`leave` と `WM_ENDSESSION` の受け手・どちらも `hide_window` の前）で `GetWindowPlacement` を読み、`EndSession` に `std::optional<WindowPlacement>` を添える。通常時は `GetWindowRect`、最大化・最小化のときは `rcNormalPosition`（作業領域座標なので、その画面の `rcWork - rcMonitor` の差を足して画面座標に直す）。最小化のまま閉じたら通常時（`WPF_RESTORETOMAXIMIZED` なら maximized=yes）。DPI は `GetDpiForWindow`。96 DPI 単位に直さず物理 px と DPI で持つ（Folio の実測の 1 px のずれ）。
8. **複数の窓は最後に閉じた窓の記録が残る。** 2 つ目の窓は同じ位置に重なって開いてよい。
9. **層。** 値 `WindowPlacement` と `window_fit` は core。port `WindowPlacementPort{read, write}` は application。ファイルは `Win32WindowPlacementAdapter`（adapters・`beside_local_settings("window.v1")`・`FilePort`）。codec の置き場は下の問い 1。
10. **切り替えの口。** `:set` の名前は `restorewindow`（短い名前 `rsw`・Vim 9.1 の `-u NONE` で `:set restorewindow?` と `:set rsw?` がどちらも E518 未知のオプション・2026-12-05）。`:set restorewindow` / `norestorewindow` / `restorewindow!` / `restorewindow?`。値は `ExWindowState` に置き、効果は ExResult の新しい欄で controller へ渡して port に書く（ADR 0196 の `indent` の形）。設定の面のスイッチは下の問い 2。

## 設計席に返す問い（実装の前に止まった所）

1. **codec の置き場が依頼書と現物で食い違う。** 依頼書は「形の読み書き（codec）は core」。現物は設定・テーマ・一覧・履歴・ブックマーク・自動退避の codec が全部 `src/adapters/win32/*Codec.*` にあり、ADR 0020 が「DTO と codec は adapters に置き」と決めている。
   - 案 A（おすすめ）: 前例どおり adapters（`WindowPlacementCodec`）。core は値と `window_fit` だけ。ARC-001 の「1 つのやり方」を保つ。
   - 案 B: 依頼書どおり core。純関数なので層の規則には反しないが、codec の置き場が 2 通りになるので ADR 0020 に追補が要る。
2. **設定の面（Ctrl+,）のスイッチに、設定に載らない行の道が無い。** 面の行は `EditorSettings` の値（`EditorFeature` か `SettingsValue`）だけで、面は下書きを持ち閉じるときに `settings.v7` へ 1 回書く。`window.v1` の `restore` は「その場で書く」ので、どちらの仕組みにも乗らない。
   - 案 A: `SettingsSubject` に 3 つ目の選択肢（例 `LocalChoice::restore_window`）を足し、値は controller の持つ `restore` から読み、切り替えは面の下書きに入れずその場で `window.v1` へ書く（面を閉じても戻さない）。`settings_value_text` などの読み口に状態を渡す変更が要る（中くらい・面の契約の試験が増える）。
   - 案 B: この段では面に載せず、`:set restorewindow` と F1 の一覧の操作（`EditorOperation` に 1 値・鍵なし）で切り替える。面は次の段。いちばん小さい。
   - 案 C: 依頼書の答え 2 を見直し、`features=` の名前（例 `restorewindow`・版を上げずに足せる族）で `settings.v7` に持つ。面のスイッチと `:set` は既存の機能の行の道がそのまま使える。`window.v1` は記録だけ。ただし「切り替えたらその場で書く」は面の下書きの決まりに従う形に変わる。
   - 実装席のおすすめは B（小さく出して面の道は別に決める）。C は答え 2 を変えるので設計席と hide の判断。

## 強制

- `window_fit` の出力は閉じた和型で、読む所は `std::visit`（CPP-002）。
- 契約: core の単体（形の往復・未知の版・欠落・範囲外・判定の全分岐）・application（読めないファイルで初期値・off では記録しない・切り替えで書く）・`verify_quiet_paths`（起動の読み 1 回のほかに port を呼ばない）・adapter（往復・壊れた入力・書けない）。
- `eng/window_driver.py` の `start` が自分の profile の `window.v1` を消す（試験の窓が前の位置を継がない）。

## 結果

- 良い点: 起動で足す仕事が小さく（読み 1 回と列挙 1 回）、判定が純関数 1 本で試験できる。`settings.v7` を触らない。
- 悪い点: 窓の状態のファイルが 1 つ増える（PRIVACY.md の表に足す）。
