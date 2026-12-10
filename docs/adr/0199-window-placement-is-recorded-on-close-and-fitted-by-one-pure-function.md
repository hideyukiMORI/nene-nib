# ADR 0199 — 窓の位置と大きさは閉じるときに `window.v1` へ記録し、起動で core の純関数 1 本が「記録どおり」か「初期値」かを決める

- 状態: 提案（実装席・2026-12-05。下書きで返した 2 問は同じ日に設計席が答えた（codec は adapters・設定の面は段 2）。段 1 を実装した）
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

1. **置き場は設定の隣の別ファイル `window.v1`。** `session.v2` に入れない。起動の読みは 1 回（controller の構築の中・窓を作る前）。閉じるときと「覚えるか」を切り替えるときは読み直す（ほかの窓が書いた値に従う・2026-12-06 の追補）。書くのは閉じるとき（`EndSession` を受けたとき）と「覚えるか」を切り替えたとき。開く・切り替え・保存・打鍵では読まない書かない（`verify_quiet_paths` に port の回数を足す）。`WM_ENDSESSION` の道でも書く（今の `session_ending_steps` は `remember_session` を持ち、同じ `EndSession` を受けるので形がそろう）。書けなくても終了を妨げず、何も出さない（ADR 0059 の決定 3 と同じ）。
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
3. **選択「覚えるか」も `window.v1` の `restore` に持つ。** `settings.v7` に鍵を足さない（v7 は 1.3.0 で閉じる）。既定は on。off なら初期値で開き、閉じるときに記録を書き換えない（記録は残すが使わない・`restore=off` だけを保つ）。閉じるときは `window.v1` を読み直し、その `restore` に従う（ほかの窓が切り替えた後でも従う・読めなければ起動で読んだ値）。形として妥当でない記録（`window_placement_valid` に通らない）は書かず、前の記録を残す。切り替えはその場で「読む → `restore` だけ変える → 書く」（ほかの窓が書いた記録を失わない）。
4. **判定は core の純関数 1 本 `window_fit`。** 入力は記録・画面の列（各画面の作業領域の矩形と DPI）・最小の大きさ（`core::minimum_window(dpi)`）・つかめる帯の高さ。出力は閉じた和型で「記録どおり（矩形と最大化）」か「初期値（最大化の有無）」の 2 つだけ。寄せ直しはしない。整数演算だけ（`std::lround` を呼ばない・倍率の比は `width * 画面の dpi / 記録の dpi` を 64 bit の整数で）。初期値に戻すのは: 未記録 / off / 値が壊れている / 上端の帯の横 160 DIP 以上がどの作業領域にも入らない / 大きさが最小より小さい / 帯が入り大きさも合う画面が 1 つも無い。帯をつかめる範囲のはみ出しはそのまま戻す。
5. **画面の列挙は `src/ui/win32`（`WindowPlacementCalls`）。** `EnumDisplayMonitors` → `GetMonitorInfoW`（`rcWork`）→ `GetDpiForMonitor`。今も `place_at_screen_centre` が `GetMonitorInfoW` を ui で読んでおり、窓の系の状態は ARC-007 の対象（時刻・乱数・ロケール・環境・プロセス状態）でない。adapters へ移すと HWND の無い port を 1 つ増やすだけで得が無い。画面ごとの DPI の `GetDpiForMonitor` は `shcore` にしか無いので、ARC-002 の `eng/architecture.json` の `platformLibraries.ui_win32` に `shcore` を 1 つ足す（ほかの層には足さない・user32 だけで画面ごとの DPI を読む公開の道は無い）。`shcore` の追加は設計席が 2026-12-06 に受けた。起動の速さは速さのゲートで確かめる。
6. **起動の順。** controller が構築の中で `WindowPlacementPort::read` を 1 回呼んで記録を持つ。`EditorWindow::initialize` は `CreateWindowExW` の前に画面を列挙し、`window_fit` の答えの矩形で窓を作る（`CW_USEDEFAULT` と `place_at_screen_centre` は「初期値」の道だけ）。最大化は通常時の位置を検査に通してから `ShowWindow(SW_SHOWMAXIMIZED)` で見せる（通らなければ初期値で最大化）。作った後に実際の DPI が判定に通った画面の DPI（`FittedWindow.dpi`）と違えば大きさだけ合わせ直す（`SetWindowPos`・見せる前）。`DeviceWarmup` の post・`CoverWindow` の結び・`window_created` / `window_shown` の節目の順は変えない。起動で足す仕事は **`window.v1` の読み 1 回（1 KiB 以下）と画面の列挙 1 回**だけ。
7. **記録の取り方。** ui が `EndSession` を作る所（`leave` と `WM_ENDSESSION` の受け手・どちらも `hide_window` の前）で `GetWindowPlacement` を読み、`EndSession` に `std::optional<WindowPlacement>` を添える。通常時は `GetWindowRect`、最大化・最小化のときは `rcNormalPosition`（作業領域座標なので、その画面の `rcWork - rcMonitor` の差を足して画面座標に直す）。最小化のまま閉じたら通常時（`WPF_RESTORETOMAXIMIZED` なら maximized=yes）。DPI は `GetDpiForWindow`。96 DPI 単位に直さず物理 px と DPI で持つ（Folio の実測の 1 px のずれ）。
8. **複数の窓は最後に閉じた窓の記録が残る。** 2 つ目の窓は同じ位置に重なって開いてよい。
9. **層。** 値 `WindowPlacement` `ScreenArea` `FittedWindow` `DefaultWindow` と `window_fit`・`window_placement_valid` は core。port `WindowPlacementPort{read, write}` と値 `WindowMemory{restore, placement}`・失敗 `WindowPlacementFailure` は application。codec は前例どおり adapters の `WindowPlacementCodec`（ADR 0020 の「DTO と codec は adapters」のまま・範囲の検査は core の `window_placement_valid` の 1 本を読む）、ファイルは `Win32WindowPlacementAdapter`（`beside_local_settings("window.v1")`・`FilePort`）。
10. **切り替えの口（段 1）。** `:set` の名前は `restorewindow`（短い名前 `rsw`・Vim 9.1 の `-u NONE` で `:set restorewindow?` と `:set rsw?` がどちらも E518 未知のオプション・2026-12-05）。`:set restorewindow` / `norestorewindow` / `restorewindow!` / `restorewindow?`。値は `ExWindowState` に置き、効果は `ExResult.restore_window` で controller へ渡して port に書く（ADR 0196 の `indent` の形）。F1 の一覧の操作 `toggle_restore_window`「窓の位置と大きさを覚える」（鍵なし・両方のモード）は意図 `ToggleRestoreWindow` で同じ `set_restore_window` の 1 本を通る。書けなければ `settings_unsaved` の 1 行。
11. **段。** 段 1 = 決定 1〜10（`:set` と F1 の操作）。段 2 = 設定の面（Ctrl+,）のスイッチ。面の行は `EditorSettings` の値だけで、面は下書きを閉じるときに `settings.v7` へ書くので、`window.v1` へその場で書く行の道（`SettingsSubject` の 3 つ目の選択肢など）を段 2 で決める。`features=` の名前で `settings.v7` に持つ案は取らない（設計席・2026-12-05）。

## 下書きで返した問いと答え（2026-12-05・設計席）

1. codec の置き場（依頼書は core・現物と ADR 0020 は adapters）→ adapters。依頼書の「codec は core」は取り消し。
2. 設定の面のスイッチ（面の行は `settings.v7` の値だけ）→ 段 1 は `:set` と F1 の操作だけ。面は段 2（決定 11）。

## 2026-12-06 の追補（レビュー）

独立レビューは「直すべき不具合なし」。設計席が受けた直しのうち、決定を変えるものを書く。

1. **反転と問いはファイルの今の値から（決定 1・3・10）。** `:set restorewindow!`（`invrestorewindow` `norestorewindow!`）・`:set restorewindow?`・`restorewindow<` と F1 の操作 `toggle_restore_window` は、起動で読んだ値ではなく `window.v1` を読み直した値を反転する・答える（窓 A で `:set norestorewindow` の後の窓 B の反転が「off を書き直す」にならない）。読む所は controller の `reread_window_memory` の 1 本（起動の構築・閉じるとき・切り替えのとき）。Ex の評価は命令の形を読まず、答えの印 `ExResult.reads_restore_window`（core が長い名前へ写した引数で立てる）を見て、命令を実行する道だけが 1 回読み直してから評価し直す（`guifont=` の字体の一覧と同じ形・ADR 0150 の 2026-12-01 の追補の決定 7）。入力中のプレビューの評価は読まない。値を置くだけの `restorewindow` / `norestorewindow` は今のまま。静かな道（起動・開く・切り替え・保存・打鍵）の読みは増えない（`verify_quiet_paths`）。
2. **決定 4 の例外: 最大化の記録は、帯の掛かる画面があればその画面で最大化する。** 最大化したまま閉じた画面の解像度や拡大率が変わって通常時の大きさが収まらなくても、上端の帯が縦に作業領域へ入り横に 160 DIP 以上重なる画面が繋がっていれば、その画面で最大化して始める。答えは `FittedWindow{その画面の既定の矩形, その画面の DPI, maximized=true}`（既定の矩形は core の `default_window_bounds`・640 × 360 DIP を作業領域の中央）で、和型は 2 つのまま、ui は今の `FittedWindow` の道（矩形で作って最大化で見せる）を通るだけで判定を持たない。帯の掛かる画面が無いときは今のまま `DefaultWindow{maximized=true}`（主画面で最大化）。最大化でない記録に例外は無い。
3. ui の「初期値」の置き方（`place_at_screen_centre`）も `default_window_bounds` の 1 本を読む（既定の大きさの定数は core の `DefaultWindow.hpp`）。作業領域が既定の大きさより小さいときは左上を作業領域の左上に揃える（中央に置くと帯が作業領域の上へ出るため）。

## 2026-12-06 の追補 2（拡大率の違う画面をまたいだ窓・#2207）

hide の机の実測: 画面 A（作業領域 `0,0 – 3840,2100`・120 dpi）と画面 B（`3840,0 – 7680,2160`・168 dpi）をまたいで `x=3190 y=80 1000 × 640 dpi=120` で閉じた窓（65% が A の上）が、次の起動で `3190,80 – 4590,976`（168/120 倍）で戻った。記録は正しく、`window_fit` が画面の列を先頭から見て、置ける最初の画面（この机では B）の DPI に大きさを直していた。決定 4 は置ける画面が 2 つ以上あるときの選び方を決めていなかった。

1. **置ける画面が 2 つ以上あるときは、DPI が記録の DPI と同じ画面を先に採る。無ければ今のまま列の順で最初。** 記録の DPI は閉じたときの窓の DPI なので、同じ DPI の画面に置けば大きさは記録のまま（比の直しが掛からない）。決定 4 の「初期値に戻す」条件と「寄せ直しはしない」は変えない（選ぶ画面の順だけ）。「列の順」は 2026-12-07 の追補 3 で「最も広く重なる画面・同じなら列の順」に改めた。
2. 最大化の例外（追補 1 の 2）で帯の掛かる画面を選ぶときも同じ規則。選び方は `WindowFit.cpp` の `chosen_screen` の 1 本で、記録どおりの道（大きさと帯を見る）と最大化の例外の道（帯だけを見る）が置けるかの判定を渡して同じ 1 本を読む（ARC-001）。
3. ui の画面の列挙（`screen_areas` の順）と `window.v1` の形は変えない。DPI が記録と同じ画面が 2 つあってどちらにも置けるときは列の順で最初を採る（記録どおりの道では矩形も DPI も同じ答えになる）。「列の順」は 2026-12-07 の追補 3 で「最も広く重なる画面・同じなら列の順」に改めた。
4. 試験は `nib_tests --session` の `verify_fit_straddled`: 上の数字を列の順 A,B と B,A の両方で入れ、逆の載り方（`x=3490`・`dpi=168`）と、同じ DPI の画面が無いとき（列の順で決まる）と、最大化の例外の選び方も入れる。「列の順」は 2026-12-07 の追補 3 で「最も広く重なる画面・同じなら列の順」に改めた。

## 2026-12-07 の追補 3（同じ DPI の画面が無いときは最も広く重なる画面・#2207 のレビュー m1）

追補 2 の 1 と 3 の「列の順で最初」を、次のとおり改めた（追補 2 の文は記録として残す）。

1. **置ける画面のうち、DPI が記録の DPI と同じ画面を先に採る。同じ DPI の画面が 2 つ以上なら、その中で記録の矩形が最も広く重なる画面。同じ DPI の画面が無ければ、記録の矩形が最も広く重なる画面。広さが同じなら列の順で先。** 「置ける」の判定（記録どおりの道は大きさと帯・最大化の例外の道は帯だけ）と、どの画面にも置けないときの道は変えない。
2. 重なりは記録の矩形（閉じたときの `x y width height`・物理画素）と各画面の作業領域の重なりの面積で、整数の演算だけ（辺の長さを 64 bit にしてから掛ける・`std::lround` と浮動小数を使わない）。各画面の DPI に直した矩形では比べない（画面ごとに大きさの違う矩形を比べることになるため）。
3. 訳（レビュー m1 の例）: 記録 `3190,80 1000 × 640 dpi=144`（閉じた後に A の拡大率を 144 から 120 に変えた、など）で列が B,A のとき、追補 2 では B（168）の大きさ `1166 × 746` に直して `3190–4356` に置いていた。その矩形は A に 650 px・B に 516 px 掛かり、窓は 120 の画面に 168 用の大きさで出る（#2207 と同じ形）。記録の矩形は A に 650 px・B に 350 px 掛かるので、追補 3 では列の順によらず A（`833 × 533`）を採る。
4. **確かめていない事**: Windows（Per-Monitor V2）が作った直後の窓の DPI を最も広く重なる画面で決めることは、実機では確かめていない（一般の振る舞いからの推し量り）。ui の作り方（`CreateWindowEx` の後の `WM_DPICHANGED` の扱い）は変えない。
5. 選び方は今も `WindowFit.cpp` の `chosen_screen` の 1 本で、記録どおりの道と最大化の例外の道が同じ 1 本を読む（ARC-001）。試験は `nib_tests --session` の `verify_fit_straddled`（同じ DPI の画面が無いとき A が広い・B が広いの両方を列の順 A,B と B,A で）と `verify_fit_same_dpi_overlap`（同じ DPI の画面が 2 つで広く重なる方・広さが同じなら列の順・最大化の例外の道で答えが分かれる）。追補 2 の実測の数字の行は変えずに通る。

## 2026-12-10 の追補（全画面表示・#2234 の段 1）

hide の感想（2026-12-09）「全画面表示に対応したい」。F11 でモニターを覆い、F11 で戻る。帯・ステータスバー・エクスプローラーはそのまま残る（帯やステータスを隠す Zen は 1.5.0 で、この段では作らない）。新しい ADR は立てず、窓の置き方の正本のここに書く。

1. **操作 `toggle_fullscreen`**（`EditorOperation` に 1 値・F1 の一覧の「全画面表示の切り替え」・通常と Vim の両方）。鍵は修飾なしの **F11**（`OperationKey::f11`・Shift と Ctrl つきは値なし）。F1 と F5 と同じ `press_function_key` の道を通るので、入力行（`:`）・Ctrl+P の面・F1 の一覧・補完の面が開いていても効き、長押しの反復では出入りを繰り返さない。設定の面・右クリックのメニュー・リンクの札が開いている間は、F1 と同じくそちらが先に鍵を飲む（`take_face_key`）ので効かない。Esc では戻らない（Vim の Esc を奪わない）。
2. **状態は ui の窓が持つ**（最大化と同じく OS の窓の状態・application の状態に入れない）。`src/ui/win32/FullscreenWindow` の 1 つの型が出入り・合わせ直し・窓のメニュー・閉じるときの置き方と、窓の手続きが読む判定（縁 `borderless`・client の寄せ `insets_client`・帯の押し `take_caption`・□ `take_maximize_button`）を持ち、`EditorWindow` は `fullscreen_` を 1 つ持って各所から 1 行で呼ぶ。実行は `runner_of` の表の 1 行と `run_toggle_fullscreen`（controller には送らない）。
3. **入る**: 入る前の窓の矩形（最大化なら最大化の矩形）と置き方（`window_placement_of`・最大化かどうかも・読めなければ入らない）を覚え、窓の居るモニターの `rcMonitor` の全部を覆う（全画面の矩形はモニターの矩形そのもので、計算は無い）。枠の style は **`WS_CAPTION` と `WS_THICKFRAME` だけを外す**（影・Snap・縁の伸縮・帯を OS に持たせない・`WS_MINIMIZEBOX` と `WS_SYSMENU` は残してタスクバーのボタンで最小化して戻せる）。`WS_EX_NOREDIRECTIONBITMAP` と DirectComposition の絵・最初の frame の子窓（ADR 0132）・描画の作り直し（`recover`）には手を入れない（大きさが変われば今の `WM_SIZE` の `resize` が子窓と swap chain を合わせる）。動かすのは `SetWindowPos`（`SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED`）だけ。
4. **戻る**: 戻り先は core の純関数 **`fullscreen_return(入る前の置き方, 今の画面の列, 今の画面)`** の 1 本（`src/core/WindowFit.hpp`・2026-12-10 のレビュー M1）で決める。規則は起動の `window_fit` と同じで、別の規則を作らない: 入る前の置き方が今の画面にそのまま置けるなら空（外した 2 つの印を足し戻し、入る前の矩形へ `SetWindowPos` で戻す）。置けない（入る前のモニターが外れた・解像度が下がった）なら、`window_fit` が別の画面へ寄せた矩形か、それも無ければ今の画面の既定の矩形（`default_window_bounds`）へ通常の窓として置き直し、最大化だったならその画面で `ShowWindow(SW_MAXIMIZE)` する（使う人の操作の後で窓はもう前にあるので、前に出しても害が無い）。**最大化の印（`WS_MAXIMIZE`）は入る間は触らず、戻るときに入る前の値へ揃える**（全画面の間に最小化して「最大化」された・m2）。最大化から入ったなら最大化のまま戻り、通常時の位置（`rcNormalPosition`）も残る。そのまま戻す道で `SetWindowPlacement` と `ShowWindow(SW_SHOWMAXIMIZED)` を使わないのは、窓を前に出す（試験の窓も前に出る）から。
5. **全画面の間**:
   - 縁でつかめない（`hit_test` は `resize_borders` に「最大化」と同じ印を渡す・窓の矩形がモニターと同じなので 4 辺とも 0）。帯の空きの押しは既定の処理へ渡さず（動かす輪が始まらない）、帯のダブルクリックと □ は全画面をやめる。窓のメニュー（`WM_SYSCOMMAND`）の移動と大きさの変更は捨て、最小化していない窓の「最大化」と「元に戻す」は全画面をやめる。最小化と閉じるは今のまま。
   - `calculate_client` は最大化から入っても内へ寄せない（client ＝ モニターの全部）。
   - `WM_DPICHANGED` は勧めの矩形の代わりに、その矩形の載るモニターの全部（`dpi_bounds`）。`WM_SIZE`（最小化を除く）・`WM_MOVE`・`WM_DISPLAYCHANGE` では、窓の居るモニター（`MonitorFromWindow`）の矩形とずれていれば合わせ直す（`refit`・ずれていなければ動かさない・合わせ直しの中から届いた呼び出しは印 `refitting_` で動かさないので入れ子は 1 段で止まる）。`WM_SIZE` は合わせ直しの後も `resize` を呼び（位置だけ直して中の `WM_SIZE` が来ない道でも本文が合う）、`WM_MOVE` と `WM_DISPLAYCHANGE` は前と同じく既定の処理へも渡す。Win+Shift+矢印でほかのモニターへ移された・画面の構成が変わった・最小化から戻した、のどれもこの 1 本を通る。
   - 最小化して戻しても全画面のまま（最小化から戻す「元に戻す」は既定の処理へ渡し、戻った後の `WM_SIZE` が合わせ直す）。
6. **記録**: `window.v1` の形は変えない（全画面の状態は入れない・版を上げない）。全画面のまま閉じた（`leave` と `WM_ENDSESSION`）ときは、`EndSession.placement` に**入る前の置き方**を渡す（`FullscreenWindow::placement_of`・モニター全体の矩形を記録しない）。次の起動は全画面で始まらない。
7. **画面の文**: 操作の名前「全画面表示の切り替え」・説明「窓をモニターの全部に広げるか、元の大きさに戻します」（表のほかの行と同じ「〜します」・句点なし。英語 "Toggle Full Screen" / "Spread the window over the whole monitor, or put it back as it was"・中国語「切换全屏显示」/「将窗口铺满整个显示器，或恢复原来的大小」）。`ui_text` の表の 3 列に 2 行（CNF-016）。最大化のボタンの絵は今のまま。

### 限界と確かめていない事

- **遊びの演出（ADR 0203）**: Nib 自身が全画面の間に `Win32IdleWatch` の `fullscreen_busy()`（`SHQueryUserNotificationState` が `QUNS_BUSY` など）が真になるかは、席では測っていない（試験の窓は見せず前に出さないので、OS の「全画面のアプリが前にある」の判定に乗らない）。`QUNS_BUSY` は前面の窓がモニターを覆うときに返る値なので、真になる見込みが高い。真なら「Nib 自身の全画面の間は演出が出ない」が限界になる（直さない・1.5.0 の Zen で見直す）。実機で設計席が確かめる。
- OS が全画面と扱う（タスクバーが前から消える）かは、前に出した本物の窓でしか分からず、席では確かめていない（試験の窓は前に出さない）。
- 全画面の間にほかのモニターへ移してから戻ると、入る前のモニターがまだあれば入る前の矩形へ戻る（移った先の画面へは置き直さない）。入る前のモニターが外れた・解像度が下がって置けないときは `fullscreen_return` が置き直す（`SetWindowPos` は画面の外の座標を拒まず、後から OS が寄せることも無いため）。規則が起動と同じなので、作業領域より大きい窓（2 つの画面にまたがる大きさ・タスクバーまで覆う高さ）から入ると、戻るときに既定の大きさへ置き直される。
- 全画面の間に Win+↓ などで最大化の印が外れた後に戻ると、印は入る前の値（最大化）へ揃うが、全画面の間に通常時の位置（`rcNormalPosition`）がモニター全体の矩形で上書きされているので、その後に □ で元に戻すとモニターの大きさになる（実機で起きるかは確かめていない）。
- Snap した窓（左半分など）から入ると、戻った窓は Snap の矩形の普通の窓になり、OS の覚える「Snap の前の大きさ」は Snap の矩形で上書きされる（`SetWindowPos` が通常時の位置を書き換える）。閉じたときの記録は Snap の前の置き方（直さない）。
- IME の変換中に F11 が `WM_KEYDOWN` で届けば、変換の途中で全画面に出入りする（`run_toggle_fullscreen` は controller を通らず、変換中の守りは掛からない・IME が F11 を通すかは確かめていない・直さない）。
- 試験は見せない窓で `FullscreenWindow` のメンバーを通して判定を縛る。`EditorWindow` の窓の手続きがそのメンバーを呼ぶ 1 行そのものは試験の外（本窓を試験で作らない・`DeliveryStepsTests` と同じ限界）。

## 強制

- `window_fit` の出力は閉じた和型で、読む所は `std::visit`（CPP-002）。
- 契約: 判定の全分岐と controller の読み書き（`nib_tests --session` の `verify_window_placement_contracts`・ほかの窓が書き換えた後の反転と問い・閉じるときの読み直し・最大化の例外）・`verify_quiet_paths` と `verify_quiet_start_with_files`（起動の読み 1 回のほかに port を呼ばない）・codec と adapter（CTest `nib_window_placements`）。
- ARC-002: `shcore` は `ui_win32` だけ（`eng/targets.cmake` の `nenenib_system_link` が表の外を構成で落とす）。
- `eng/window_driver.py` の `start` が自分の profile の `window.v1` を消す（試験の窓が前の位置を継がない）。
- 全画面表示（2026-12-10 の追補）: 戻り先は `fullscreen_return` の 1 本（`nib_tests --session` の `verify_fullscreen_return`・モニターが無くなった・小さくなった・そのまま・最大化・DPI の違い）。F11 の写しと出入り・最大化から入って戻る・全画面の間の縁と client の寄せと帯の押しと □ と合わせ直しと窓のメニュー・最小化の間の「最大化」の後の印・全画面のまま閉じたときの置き方（`nib_window_tests --fullscreen` の `verify_fullscreen_window`・見せない試験の窓で前に出さない）。操作の表の件数（`nib_tests` の `--operations` ほか・`nib_probe_expectations`）。

## 結果

- 良い点: 起動で足す仕事が小さく（読み 1 回と列挙 1 回）、判定が純関数 1 本で試験できる。`settings.v7` を触らない。
- 悪い点: 窓の状態のファイルが 1 つ増える（PRIVACY.md の表に足す）。
