# ADR 0150 — 面と補完の一覧は「選択が見えている範囲の中を動き、端を越えるときだけ送る」、配色の候補は保存せずに仮に当てて見せる

- 状態: 提案（設計席 2026-10-20・hide の要望を外からのチャットで受けた。merge は独立レビュー・CI の後、試用は hide）
- 日付: 2026-10-20
- Issue: #706（親）・#707（core と application）
- 施主決定: **D59**（hide 2026-10-20: 「`:` と Ctrl+P の補完の操作感を VS Code / Cursor / Neovim / zsh に寄せる」「colorscheme を選ぶとき、焦点の色に一時的になってプレビューで分かるように」「上で末尾に回り込んだ後に最下段に張り付いて一覧が送られるのを、よくある形に」）。SPECIFICATION.md の表に記入する。
- 規則: FR-010 / D28〜D32、ARC-001 / ARC-011 / CPP-002 / CPP-012、ADR 0020（設定の保存）/ 0022（`:` の補完）/ 0023（面の鍵）/ 0060〜0062（面の候補と frame）/ 0078（操作の表）
- 調査: `D:/NeNeNib/outputs/20261020/survey-palette-ux.md`（鍵の表・張り付きの原因 `PaletteLayout.cpp:66`・プレビューの置き場 `delivery()`・参考の動き）
- 実装: 決定 1〜4・6 の core と application は #707、ui の鍵の表・ホイールの写し・決定 5・`verify-window.py --palette` は #706。#707 の時点の実装の範囲は各決定の「#707 の注」に書く。

## 文脈

一覧の送りの先頭は「選択を最下段に置く」式 1 本（`first = max(selected+1, visible) − visible`）で、先頭を状態として持たない。上で末尾へ回り込んだ後は上を押すたびに選択が最下段に戻り、一覧だけが送られる。renderer とクリックも frame の値を読まずに同じ式で計算し直している。`:` の Tab は候補の全文を順に写すだけで、共通の接頭辞の埋めが無い。面では PgUp / PgDn / Ctrl+N が効かず、Ctrl+P は面を閉じる。配色は `settings` に保存した値からだけ決まり、候補に焦点を当てても見た目は変わらない。VS Code の Quick Pick・Neovim の補完窓と Telescope・zsh の menu-select・fzf はどれも「選択は見えている範囲の中を動き、端を越えるときだけ一覧を送る」。

## 決定

1. **送りの先頭は core の `CommandPalette` が状態として持つ（`first_`）。** 選択を動かしたとき、選択が `[first, first + visible)` の中ならそのまま、上に出るなら `first = selected`、下に出るなら `first = selected − visible + 1`。回り込みは両端で続ける（先頭で上 → 末尾の候補が最下段に・末尾で下 → 先頭が最上段に）。絞り直し（文字の入力）で `selected = 0` `first = 0`。見えている行数 `visible` は面を開くときと frame のたびに application が渡す（`palette_row_limit` と窓の高さの小さい方・今と同じ値）。**renderer とクリックは frame の `first` を読み、計算し直さない**（`palette_first_visible` と `first_row_of` を消す）。`:` の補完の面（上限 6 行）も同じ規則（`CommandLine` の候補の巡回に `first` を持たせる）。
   - #707 の注: 規則は core の `list_window_first` の 1 本で、面（`CommandPalette`）と `:` の補完（`CommandLine`）が共有する。窓は件数の末尾を越えて空の行を残さない（窓が広がったときも末尾の候補が最下段）。窓の寸法は `VisibleLines` の `window_width` / `window_height` で application に届き、行数は core の `palette_window_rows` と `command_layout` から決める（`fit_command_rows` の 1 か所・意図と鍵の後）。寸法が届く前は上限（8 行・6 行）。frame は面の `CommandPaletteView.first` と入力行の `InputLineView.completion_first` に載る。
2. **面の鍵（通常モードと Vim で同じ・ADR 0023 決定 1 の追補）**: Up / Down と Ctrl+P / Ctrl+N は前・次（回り込む）。PgUp / PgDn は 1 画面（`visible` 行・端で止まる）。Home / End は入力欄のキャレット（今のまま）。Ctrl+Home / Ctrl+End は一覧の先頭・末尾。Tab / Shift+Tab は次・前（今のまま）。Enter は確定。Esc は取消。**Ctrl+P で面を閉じる今の動きはやめる**（閉じるのは Esc・zsh / Vim の Ctrl+P は「前の候補」）。ホイールは**一覧だけを送る**（選択は動かさず、見えなくなったら端に寄せる・VS Code と同じ）。
3. **`:` の補完（ADR 0022 決定 2 の追補）**: 最初の Tab は候補の**共通の接頭辞**まで入力欄を埋める（zsh の `menu-complete` の前段・Vim の `wildmode=longest`）。候補が 1 つなら全文を埋める（評価はしない・Enter が要る・今のまま）。共通の接頭辞が入力と同じ（これ以上埋まらない）なら候補を順に写す巡回に入る（今の Tab の動き）。Shift+Tab は巡回の逆（巡回の外で押した最初の Shift+Tab も先に共通の接頭辞を埋める）。巡回の末尾の次は**巡回を始めたときの入力（接頭辞を埋めた後の文字）に戻る**（Vim の `wildmenu` の一拍・zsh の menu-complete と同じ・#709 のレビュー I-1 で文を実装に揃えた）。`:` の行の Up / Down は入力の履歴を歩く（ADR 0022 決定 2 の追補・#725）。
4. **プレビューは「見えている設定」と「保存した設定」を分ける 1 か所で、状態を足さない。** `EditorController::delivery()` が frame と ui に渡す設定は `shown_settings()`: 面か `:` の行で焦点の候補が設定の命令（`colorscheme <名前>`・`set fontsize=<N>`）なら、その候補を純関数 `core::evaluate_ex` で評価した `settings`（保存しない）。それ以外は `state_.settings()`。焦点が動く・Esc・面を閉じる・文字を打つと自然に元に戻る。Enter で確定したときだけ今までどおり `SettingsPort` に保存する（ADR 0020）。**最初の段は `colorscheme` と `fontsize` だけ**。`guifont=` のプレビューは書式の作り直しと見えている本文の文字組みのやり直しが候補を動かすたびに起きるので、速さを測ってから次の段で決める（限界に書く）。
   - #707 の注: 実装したのは `colorscheme` だけ（評価した設定から配色 `theme` だけを保存した設定に重ねる）。`fontsize` は保留: application の位置解決と文字組みの問い（`VisualTextView`・`screen_rows_of` の `TextLayoutRequest`）と行高の幾何は保存した設定を読むので、見えている設定の字の大きさだけを替えると frame の行と ui の字体が食い違う。字の大きさのプレビューは、その読み手も見えている設定を読むかを決めてから入れる（設計席の判断待ち）。
5. **ui は毎回の配達で前後を比べる。** 字体・字の大きさ・明暗（DWM の `apply_backdrop`）の変化を 3 つの意図のときだけ見る今の形（`EditorWindow.cpp:1453`）をやめ、`deliver` の終わりで前回の `delivery` の該当の欄と比べて変わっていれば適用する（プレビューで配色が変わる道を 1 本にする）。
6. **契約**: core の `CommandPalette`（送りの表: 上で回り込んだ後に上を 3 回 → 選択が 3 つ上がり `first` は動かない・下端を越える → `first` が 1 進む・PgDn・Ctrl+Home）・`CommandLine`（共通の接頭辞・1 つ・巡回・元に戻る一拍）・application（`shown_settings` が焦点の候補の配色を返し Esc で保存した設定に戻る・Enter で保存・`verify_quiet_paths` は候補の移動で `SettingsPort` を呼ばない）・ui（`press_command_key` の表・ホイール）・`verify-window.py` の面の節（PNG で焦点の候補の配色が本文に出ること）。

## 却下した選択肢

| 選択肢 | 却下の理由 |
| --- | --- |
| プレビュー用の状態 `preview_theme` を `EditorState` に足す | 消し忘れの穴ができる。焦点の候補から導けば状態は要らない |
| ホイールで選択を動かす（今のまま） | VS Code / ブラウザの一覧と違い、長い一覧を眺められない |
| Ctrl+P で面を閉じる（今のまま） | zsh / Vim / Neovim の Ctrl+P は「前」。閉じるのは Esc の 1 つ |
| 送りの先頭を renderer が決める | 描画とクリックと application で 3 回計算して食い違う（ARC-001） |

## 限界

- `guifont=` のプレビューは次の段（速さを測ってから）。
- `fontsize` のプレビューは #707 では入れていない（決定 4 の #707 の注）。
- #706 の注: 面で Ctrl+P を押したときに閉じる動きはやめた（ui の鍵の表が「前」に写し、application の `OpenCommandPalette` も開いている面では前の候補）。`:` と検索の行の Ctrl+P は今までどおり面を開く。
- `:` の行の Up / Down は履歴を歩く（ADR 0022 決定 2 の追補・#725）。履歴の永続化と面の履歴は後続。
- 面の一覧の `scrolloff`（端の手前で送る余白）は置かない（VS Code / Neovim と同じ 0）。

## 追補（2026-10-28・#737）: 面の一覧のホイールも delta を累積する

決定 2 の「ホイールは一覧だけを送る」の 1 刻みは、本文のホイール（#499）と同じ純関数 `wheel_turned` / `wheel_lines_per_notch`（`src/ui/win32/WheelTurn.hpp`）を通す。ui の `scroll_palette` は面の余り `palette_wheel_remainder_`（本文の余りとは別の欄・単位は同じ「delta × 1 刻みの行数」）に delta を足し、行数が 0 でないときだけ `ScrollPaletteList{lines}`（正が下・今と同じ向き）を送る。1 刻みの行数は OS の設定（1 画面の設定なら `core::palette_window_rows`）。向きが反転したら余りを捨てる（`wheel_turned` の中）。面が閉じている間のホイールと、OS の設定の値が変わったときに余りを 0 に戻す。application の `ScrollPaletteList` の意味は変えない。契約は `nib_window_tests --wheel`（小さな delta 40 の 3 回で 1 行・反転で余りを捨てる・`WHEEL_DELTA` 1 回で設定の行数）。

## 追補（2026-10-29・#1048・D71）: Ctrl を押したホイールは字の大きさ

Ctrl を押したままのホイールは、`wheel_turned` の累積（#499 / #737 の形・1 刻み = `WHEEL_DELTA`）を操作 `font_larger` / `font_smaller` に写し、`EditorWindow::run_operation` の 1 本で実行する（1 刻みで 1 段・通常 / Vim の全モード・面（Ctrl+P）とプレビューと帯の上でも同じ）。Ctrl の無いホイールの意味（本文・面・帯・プレビューの送り）は変えない。Vim の鍵の表は通らない（ホイールは鍵ではない）。累積の変数は Ctrl の有無で 1 つのまま（Ctrl を離した瞬間に残りは捨てる）。契約 `--wheel` に Ctrl つきの 2 checks（上で 1 段大きく・下で 1 段小さく・刻みの途中では変わらない）。見た目の判断は要らない（段は Ctrl+＋ / − と同じ）。

## 追補（2026-12-01・#1731・D93・D121）: 字の大きさと字体も同じ 1 か所で見せる

決定 4 の「最初の段は `colorscheme` と `fontsize` だけ」「`guifont=` は次の段」と #707 の注の保留を、施主決定 D93（大きさと字体の両方にプレビューを入れる）で閉じる。真似るのは決定 4 の形そのもの（焦点の候補から導く・状態を足さない・Enter のときだけ `SettingsPort` に書く）で、違うのは「字の幾何を読む application の読み手」も見えている設定を読むことだけ。

1. **重ねる欄を 3 つにする。** `shown_settings()` は焦点の候補を `evaluated_ex` で評価した設定から、配色 `theme` に加えて字の大きさ `font_size` と字体 `font_family` を保存した設定に重ねる（字の 2 欄は決定 3 の候補の行のときだけ）。重ねた値は `previewed_settings()`（見せる候補が無ければ値なし）が貸し、`shown_settings()` はそれか保存した設定。値は `refresh_preview()` がいちばん外の意図の出口と frame の入口（`framed_scroll`）で作る覚えで、鍵（焦点の候補の命令・焦点が生成した字の値の候補か・作ったときの保存した設定）が同じなら作り直さない（R19 の R2・マウスの道は覚えを読むだけ・時計は読まない）。作り直す回は評価が 1 回と設定の写しが 2 つ（見せる値と鍵の保存した設定）、鍵が同じ回は `same_settings` の比べだけ。意図が例外で抜けて深さが戻らなかった後は、出口では作り直さず frame の入口だけが作り直す（配達と frame の間は前の値・R19-2 の K3）。字体の一覧を読んだかは鍵に要らない（生成した字体の候補に焦点があるのは一覧を読んだ後だけ）。プレビュー用の状態は使う人の状態としては足さない（覚えは焦点の候補から導く写しで、入力行が閉じれば捨てる・却下の表の 1 行目）。設定の版と鍵は触らない（保存しない）。
2. **字の幾何を読む application の読み手も見えている設定を読む（#707 の注の保留を解く）。** 文字組みの問い（`visible_lines` の `screen_rows_of`・`VisualTextView` の `request` と格子の `cell`・`grid_visible_rows`・もう 1 つの枠の `ScrollPane` と `clamp_other_scroll`）とミニマップの配置と ui へ出す口 `font_size()` は `previewed_settings()` を借りる（`VisualTextView` は写さず参照で持つ）。意図の途中の位置解決は前の配達の覚えで解くので、前の行高と前の字の組のまま（窓が新しい行高の `VisibleLines` を送ってから新しい字で組む・R19 の C4）。行高は今日どおり ui が delivery の字の大きさから `body_view` を作って `VisibleLines` で送る（決定 5 の `follow_look` が字体の鍵の変化を見て送り直す）。保存と Ex の評価の比較元（`evaluated_ex`・`persist_settings`・`affects_line_height`）は `state_.settings()` のまま。こうして frame の行・application の位置解決・renderer の書式・`BodyTextLayouts` の書式（ADR 0114）が同じ字で組む。ミニマップの段の数は本文の帯から決まり字の大きさに依らないので、ミニマップが見せる字を読むことは試験で縛れない（読む値をそろえておくだけ）。
3. **効かせる時は配色と同じ「焦点が動いた時」。止まるまで待たない。字を見せるのは生成した字の値の候補の行だけ（R19 の M1・R19-2 の N1）。** 字の大きさと字体を重ねるのは、焦点の行が生成した字の値の候補（`FontValueCandidates` の 65 段・字体の一覧の名前）のときだけ。面では `font_choices` が生成した行に印 `CommandChoice::previews` を付け、`:` の行では巡回の焦点が生成した列にある値（`core::listed_font_value`・ASCII の大小は区別しない）のとき。どちらも命令の形は読まず、候補の出どころで決める。面の先頭の打った値の行（一覧の候補と同じ綴りでも）・`:se fontsize=` `gfn=` `:set ic fontsize=…` のような形・`:h` つきの打った値では字を重ねず、打つたびに見せたり戻したりしない（配色の重ねは今までどおり）。`key-to-frame-palette-5000` の道（`files` の出どころで 1 文字打つ）は焦点の候補が `open` の種類で `focused_of` が値なしを返し、評価もせず字も変わらない。`BodyTextLayouts` を捨てて組み直すのは `:` の出どころで生成した字の候補へ焦点が動いた 1 打鍵だけで、その 1 回の費用は Ctrl＋ホイールの 1 段（追補 #1048・1 刻みで 1 段の組み直し）と同じ大きさ。描くのは今日どおり `WM_PAINT` で、続けて来た鍵の間の描画は 1 frame に畳まれる。時計も合図も足さない（ARC-007）。速さのゲート（QLT-014）は設計席が回す。
4. **字の大きさの候補は段の格子。** `set fontsize=` を打つと、Ex の補完（`command_completions`）と面の候補に 8〜40 pt の 0.5 pt 刻み（D121・`core::font_size_steps` の 65 段・段の数え方は `adjusted_font_size` と同じ）を `set fontsize=<値>` の形で小さい順に並べ、打った値で前方一致に絞る（`set fontsize=1` は 10〜19.5）。値を並べるときは値の無い命令 `set fontsize=` そのものは並べない。面では打った値が先頭（字体の候補と同じ `font_choices` の形）。全件の一覧には出さない（字体の候補と同じ・D58）。字体の候補の出し方は変えない。`:` の行の `:set fontsize=<Tab>` は Vim の数の option と同じく最初に今の値を入れ（巡回の位置は今の値の段・段の上に無い値（`13.3`）はその下の段なので、続く Tab は上の段 13.5 へ、Shift+Tab はさらに下の 12.5 へ行き、一覧の強調はその下の段 13 を指す・R19-2 の K2）、次の Tab から段を巡回する（R19 の R4・今の値は controller が編集の直前に `CommandLine::with_font_size` で置く）。
5. **描画を失った時・DPI が変わった時に特別な戻しを置かない。** 見えている設定は焦点の候補から毎回導くので、作り直した renderer は frame の設定（見えている値）で書式を作り（`set_font`）、`body_view` も同じ delivery を読む。配色のプレビューと同じ形で、保存した値へ戻してから作り直す道は要らない。
6. **契約**: core（`set fontsize=` の補完が段の格子で前方一致・面の候補は打った値が先頭）・application（候補で delivery の字の大きさと字体と文字組みの問いの字が変わる・Esc と面の外のクリック（どちらも `CancelCommand`）で保存した値に戻る・面の Ctrl+P は前の候補へ動いて見せ直す・Enter で 1 回だけ書く・候補の移動と取消では `SettingsPort` を呼ばない・`:` の行の巡回でも同じ）。
7. **`:set guifont=<名前>` は `:h<pt>` を省くと、名前が字体の一覧にあるときだけ今の大きさで受ける（設計席の裁定 2026-12-01・#2097・R19 の M1 と R19-2 の N2 で締めた）。** 評価の 1 本 `set_gui_font` が、`:h` の無い値を窓の読んだ字体の一覧（`ExWindowState::fonts`・補完と同じ読み口の列・ASCII の大小は区別しない）と照らし、ある名前なら字体を一覧の綴りで置いて大きさは評価に渡した設定（保存した設定）の `font_size` のまま受ける。確定する命令（`evaluate_command` とオペレータ待ちの `:`）の評価 `executed_ex` は、一覧をまだ読んでいなくて字体で断られたら、補完と同じ読み口（`list_font_families`・`FontFamilyPort`）で一覧を 1 回だけ読んでから評価し直す（`gfn=` `:se` も同じ・起動の中で一覧を読んだかで答えが変わらない）。読むのは使う人が確定した命令の道だけで、起動・開く・打鍵・プレビューの道では読まない。一覧に無い名前（打っている途中の `Cons`）と、`:` を含むのに `:h` の無い形・空の値は今までどおり断る。一覧の候補 `set guifont=<名前>` は確定もプレビューも同じ評価を通るので、Enter で断られず、焦点を置けば今の大きさでその字体を見せる。候補の出し方は変えない。`:h` を持つ形の扱いは今のまま。契約: core（一覧の名前は大きさを保って字体だけ・一覧に無い名前と一覧を渡さない評価は断る・`:h` つきは今どおり・`Consolas:b` と空は断る）・application（打っている途中の名前と短い名前の形は見せない・一覧の字体の候補が今の大きさで見え、Enter で字体だけ書き大きさは保つ・保存した大きさを変えると見せる字も作り直す・`:set gfn=Consolas` の確定で一覧を 1 回読んで受け、起動と打鍵では読まない）。

### 限界（この追補の時点）

- 見せている間は字の行高で `VisibleLines` が送り直され窓の先頭を収め直すので、Esc で戻った後の最初の行が見せる前と違うことがある（Ctrl＋ホイールで大きさを往復したときと同じ性質・この追補では直さない）。
- 見せている字で窓の行数が変わると、Vim の `scroll`（`5<C-d>` で覚えた行数）が半画面に戻り、Esc の後も戻らない（Vim も窓の高さが変われば `scroll` を半分の高さに戻すので同じ性質・R19 の R1・この追補では直さない）。
