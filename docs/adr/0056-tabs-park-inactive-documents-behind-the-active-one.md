# ADR 0056 — 複数タブは、アクティブな文書を今の形のまま持ち、ほかの文書は不変の束として脇に置く

- 状態: 受理（設計席 2026-09-29・Issue #237 / #238 / #239 / #240・**施主決定 D20 / D21 / D22**。決定 2・4・13・14 は #237 の実装で、決定 8 の窓の最小の大きさは #238 の実装で設計席が補正）
- 日付: 2026-09-29
- Issue: #237（状態）・#238（帯とマウス）・#239（鍵と閉じ方）・#240（一覧と Vim の鍵）
- 影響する規則: FR-005 / FR-002 / FR-003 / ARC-001 / ARC-004 / ARC-005 / ARC-007 / ARC-010 / ARC-011 / CPP-002 / CPP-005 / CPP-011 / QLT-001 / QLT-012 / QLT-013 / QLT-014
- 前提: [ADR 0007](0007-first-slice-frameless-window-direct2d-line.md)（窓）・[ADR 0008](0008-adopted-look-tabs-titlebar-statusbar-mica.md)（タブの見た目・寸法）・[ADR 0009](0009-editing-slice-piece-table-and-editing-states.md)（`EditorState` と意図）・[ADR 0010](0010-file-slice-fileport-encoding-detection-atomic-save.md)（開く・保存・未保存の印）・[ADR 0012](0012-vim-engine-first-slice-and-oracle-fixtures.md)（`VimState`）・[ADR 0023](0023-command-palette-and-shared-input-session.md)（Ctrl+P の面）・[ADR 0035](0035-vim-visual-block-as-column-ranges.md)（Vim の鍵と OS の鍵がぶつかるときの先例）

## 文脈

Nib は 1 つの窓に 1 つの文書で、タブの帯にはタブが 1 本と「＋」がある（「＋」と × は押しても何も起きない）。FR-005 は複数タブ。見た目（幅 120〜200 DIP・高さ 32・アクティブは下線 2・帯は不透明の `title_bar`）は ADR 0008 と D16 で決まっている。

施主決定（2026-09-29・案の画は `docs/design/tabs/`・キャンバス https://claude.ai/artifact/PQgBzS3mYMtTxiUbqTQo2K ）:

- **D20**: タブが帯に収まらないときは、幅 120 DIP で止めて横へ送る。右の「∨」で開いているタブの一覧。
- **D21**: 閉じるボタン × は、アクティブなタブとマウスを載せたタブにだけ出す。
- **D22**: 最後の 1 つのタブを閉じたら窓を閉じる。

設計席が示して施主が異を唱えなかった挙動: ファイルは新しいタブで開く（今のタブが何も書いていない「無題」ならそのタブに開く）・同じファイルは既に開いているタブへ切り替える・Ctrl+T 新しいタブ・Ctrl+Tab / Ctrl+Shift+Tab 切り替え・Ctrl+W 閉じる（Vim モード中は閉じない。× か Ctrl+F4）・Vim のレジスタと「通常 | Vim」の切り替えは窓全体で 1 つ・未保存のタブを閉じるときは今と同じ「保存しますか」・ドラッグの並べ替えと前回のタブの復元は後回し。

現物（Sonnet の probe `out/probes/probe-tabs-2026-09-29.md`・main `c72e144`）:

- 「1 窓 1 文書」の前提は 3 か所に集中している: `EditorState` が本文・選択・履歴・文書の情報・スクロールを 1 つずつ持つ／`EditorFrame.document` が 1 つ／ui が `tab_count = 1` を固定で渡す。
- `EditorState` は不変の値で、`with_*` は次の状態を返す（ARC-005）。1 打鍵ごとに状態を写す。
- `core::TitleBarLayout` は既に `tab_count` を受け、2 タブの配置の契約がある。あふれ・∨・× の領域は無い。
- 「保存しますか」は ui（`EditorWindow::confirm_discard`）が出し、application に確認の意図は無い。
- マウスを載せた状態（hover）はどこにも無い。再描画の口は `invalidate()` の 1 か所で、renderer は `EditorFrame` だけを受ける。
- Ctrl+T は入力行が開いている間は incsearch の `SearchHop` に使っている。Ctrl+W・Ctrl+Tab・Ctrl+F4 は未使用。
- 起動引数の 2 つ目以降のファイルは黙って無視される。
- `tests/unit` は core と application だけに依存する。ui にだけある状態は単体テストで守れない。

## 決定

**アクティブな文書は `EditorState` が今の欄のまま持つ。ほかのタブの文書は、不変の束 `DocumentState` を共有の参照で脇に置く。タブを切り替えるときだけ、今の文書を束にして置き、相手の束を欄へ広げる。これで既存の編集の経路はどれも「アクティブな文書」に対して今のまま動き、1 打鍵の重さはタブの数に依らない。帯の送り量とマウスを載せたタブは application の状態で、ui は意図を送るだけにする。**

1. **文書の束（application）**: `DocumentState { TextBuffer text; Selection selection; EditHistory history; Document document; LineNumber first_visible; std::optional<VimWantedColumn> wanted_column; std::optional<VimCount> scroll_lines; DocumentView view; }`（`src/application/DocumentState.hpp`・1 型）。`view` は置くときに 1 回だけ作るタブの表示値（題名・未保存の印）。束は置いた後は変えない。
2. **`EditorState`**: 今の欄（アクティブな文書と窓全体の値）はそのまま。足すのは `parked_`（`std::vector<std::shared_ptr<const DocumentState>>`・アクティブを除くタブを帯の順で）と `active_`（帯の上のアクティブの位置）と `tab_scroll_`（帯の送り量・DIP）と `title_bar_width_`（ui が知らせる帯の幅・DIP）と `hovered_`（マウスを載せている帯の要素・`std::optional<core::TitleBarTarget>`）。最後の 1 つのタブを閉じる意図の 1 回だけ立つ `closing_` も状態に置く（1 意図で消える `last_failure_` と同じ置き方・#237 の工程 1 の実装席の判断を受理）。`text()` `selection()` `history()` `document()` `with_edit()` などの既存の関数の意味は「アクティブな文書」のまま変えない。状態の写しが写すのは参照の列だけで、ほかのタブの本文と履歴は写さない。
3. **意図（`EditorIntent` に足す・帯の 3 つ `PointTitleBar` `ScrollTabs` `TitleBarWidth` は `VisibleLines` と同じく Vim の報せを消さない。マウスを動かすだけで E486 などが消えないように）**: `NewTab`（空の「無題」をアクティブの右に足して切り替える）・`SwitchTab { std::size_t index }`・`StepTab { core::TabStep step }`（`next` / `previous`・帯の位置の順で端は折り返す・使った順にはしない）・`CloseTab { std::size_t index }`・`PointTitleBar { std::optional<core::TitleBarTarget> target }`（マウスを載せた要素が変わったときだけ ui が送る）・`ScrollTabs { int notches }`（帯の上のホイール）・`TitleBarWidth { int dip }`（`VisibleLines` と同じく窓の寸法を 1 意図で知らせる）。閉じた和型なので写し漏れはコンパイルが落とす（CPP-002）。
4. **切り替え**: 今の文書を束にして `parked_` へ置き、相手の束を欄へ広げる。その前に、開いている入力行（`:` と検索）は取消・IME の変換中の文字列は捨てる・検索の preview は閉じる。Vim の状態は core の純関数 `vim_switched_document(state, wanted_column, scroll_lines)` を通す: 回数・保留のオペレータ・次キー待ち・選んだレジスタ・INSERT の入力の記録・組み立て中の `.` の記録を捨て、モードは NORMAL に戻し（「通常 | Vim」が Vim のとき）、`wanted_column` と `scroll_lines` は相手の文書の値に置き換える。レジスタ・マクロ・録画中の録画・直前の検索と文字検索・`.` の直前の変更・`hlsearch` `incsearch` は窓全体で 1 つのまま保つ。出ていく文書の選択はキャレットへ畳む（VISUAL の選択を持ち越さない）。undo の単位は切り替えの前後で閉じる。切り替えた後、Vim の NORMAL のキャレットは既存の寄せ（`settle_vim_caret`）を通す（INSERT の行末から出た文書へ戻ったとき用）。入ってきた文書は、覚えていた先頭行を今の窓の行数に収めるだけで、キャレットを追ってスクロールしない（通常モードでスクロールだけ動かした位置を文書ごとに保つ）。
5. **開く**: `OpenDocument` は次の順。(a) 同じファイルが開いていればそのタブへ切り替える（本文は読み直さない）。(b) アクティブが「パスが無く、本文が空で、履歴が空」の無題ならそのタブに開く（今の挙動）。(c) それ以外はアクティブの右に新しいタブを足して開く。同じファイルの判定は `FilePort::same_file(a, b)`（adapters が OS の規則で比べる・大文字と小文字を区別しない序数比較。テストの替え玉は文字列の一致）。開けなかったときはタブを足さず、今の「失敗の告知」のまま。
6. **閉じる**: `CloseTab` は確認をしない（確認は ui・今の `confirm_discard` のまま）。閉じた後のアクティブは、閉じたのがアクティブなら右隣（無ければ左隣）、そうでなければ今のまま。最後の 1 つを閉じる `CloseTab` は状態を変えず、`EditorFrame.closing` を立てる（D22・ui がそれを見て窓を閉じる）。ui の流れ: タブを閉じる操作 → そのタブが未保存なら切り替えてから「保存しますか」→ はい（保存できたら）/ いいえ → `CloseTab`、キャンセルは何もしない。窓を閉じる操作は、未保存のタブを帯の左から順に切り替えて同じ確認を出し、キャンセルが出たらそこで止める（それまでに保存したタブは保存されたまま）。
7. **表示値**: `EditorFrame` に `tabs`（`std::vector<DocumentView>`・帯の順）と `active_tab` と `tab_scroll` と `hovered` と `closing` を足す。今の `document` はアクティブなタブの表示値として残す（既存の契約 40 か所はそのまま通る）。未保存の印「● 」は今までどおり題名の先頭。
8. **帯の配置（core の純関数・`TitleBarLayout`）**: 入力は 1 つの値 `TitleBarInput { 帯の幅（物理画素）・DPI・タブの本数・アクティブの位置・送り量（DIP）・マウスを載せた要素 }`（引数の上限 4 つのため）。application は帯の幅と送り量を DIP で持ち、送り量の計算は 96 DPI の配置で行う（DIP と物理画素の写しは今までどおり整数演算の `to_pixels`）。タブの幅は「空きをタブの本数で割った値を 120〜200 DIP に収めた値」。全部が入らないとき（D20）はタブの幅を 120 に固定し、「∨」（幅 32）を出し、タブの並びを送り量ぶん左へずらして、タブの領域の外は描かない。送り量は `tabs_scrolled_into_view(...)` が「アクティブなタブの全体が見える」最小の動きで直す（切り替え・閉じる・開く・帯の幅の変化のたび）。ホイール 1 刻みはタブ 1 本ぶん（122 DIP）で、端で止まる。並びは左から `[タブの領域][∨][＋][掴む余白 40 以上][窓の操作 46 × 3]`。あふれていないときは「∨」を出さず「＋」は最後のタブの右。× の領域（24 × 24・タブの右端から 6）は、アクティブなタブとマウスを載せたタブにだけある（D21）。**窓の最小の大きさ**は幅 360 × 高さ 200 DIP（`core` の純関数が返し、ui が `WM_GETMINMAXINFO` に写す）。掴む余白 40 を数えると、帯の幅 340 DIP 未満ではタブが 1 本でもあふれ、380〜420 では 1 本のタブが幅 200 より縮む（#238 の工程 1 の実装席が気づいた）。最小の幅 360 で 1 本のあふれは起きず、360〜420 で 1 本のタブが 140〜200 に縮むのは受け入れる（掴む余白を優先する）。
9. **帯の hit test**: 要素の種類は今の閉じた enum `TitleBarHit` に `tab_close` と `tab_list` を足す。位置つきの結果は `TitleBarTarget { TitleBarHit hit; std::size_t tab; }`（`src/core/TitleBarTarget.hpp`・`tab` は `tab` と `tab_close` のときのタブの位置）で、`title_bar_target(layout, x, y)` が返す。ui は `WM_NCHITTEST` とクリックと `WM_MOUSEMOVE` で同じ 1 本の関数を呼ぶ。クリックの写し: タブ → `SwitchTab`・× → 閉じる流れ（決定 6）・「＋」→ `NewTab`・「∨」→ 一覧（決定 11）・タブの上の中ボタン → 閉じる流れ。マウスが窓を出たら `PointTitleBar{nullopt}`（`TrackMouseEvent` と `WM_MOUSELEAVE`）。**押した要素を覚える**: タブの切り替えは押したときに、× と「＋」と中ボタンは離したときに動かすが、離したときの要素が押したときの要素と同じ（種類もタブの位置も）ときだけ動かす。判定は core の純関数 `title_bar_released(pressed, released)` で、ui は押したときの結果を 1 つ覚えるだけ（見た目に出ない値なので application の状態にはしない）。右が欠けたタブを押すと切り替えで帯が左へ送られ、同じ点がそのタブの × の上に来る。覚えないと、離した瞬間にそのタブが閉じる（#238 の工程 2 の差分で設計席が気づいた）。本文で押して「＋」の上で離したときも何も起きない。**帯の配置の入力は表示値を作らずに読む**: `WM_NCHITTEST` と `WM_MOUSEMOVE` はマウスが動くたびに来るので、窓は `EditorController::title_bar_input(幅, DPI)`（状態の 4 つの値を読むだけ）を使い、見えている行を組み立てる `frame()` を呼ばない。renderer は表示値から同じ値を作る（`title_bar_input(frame, 幅, DPI)`）。2 つが同じ値を返すことは `--tabs` の契約で守る。
10. **鍵**: Ctrl+T は `NewTab`（入力行が開いている間は今までどおり `SearchHop`）。Ctrl+Tab / Ctrl+Shift+Tab は `StepTab`（**[ADR 0058](0058-ctrl-tab-walks-tabs-in-recent-order.md) が最近使った順の `WalkRecentTab` に置き換えた**・施主決定 D23）。Ctrl+F4 は閉じる流れ。Ctrl+W は、通常モードでは閉じる流れ、Vim モードでは何もしない（Vim の Ctrl-W は INSERT の語の削除と窓の命令の接頭辞で、押し間違えてタブが閉じると失うものが大きい。Vim の側の実装は後続）。Ctrl+1〜9 は後続。**鍵の表の形（#239）**: ui は OS の仮想キーを閉じた enum `core::TabKey`（`control_t` `control_tab` `control_shift_tab` `control_f4` `control_w`）に写すだけ（`src/ui/win32/TabShortcut.hpp`・`FontShortcut.hpp` と同じ形）。鍵とモードから命令を決めるのは core の純関数 `tab_command_for(TabKey, EditMode) -> std::optional<TabCommand>`（`TabCommand` は `open` `next` `previous` `close`）で、「Vim モードの Ctrl+W は何もしない」はここに 1 か所だけ書き、契約 `--tabs` が 5 つの鍵 × 2 つのモードを守る。窓はタブの鍵を Vim の Ctrl の表より先に引き、値なしの Ctrl+W（Vim モード）は後ろの表へ流し、Vim の Ctrl の表が engine の `Ctrl-w`（窓の命令の接頭辞）に写す（**[ADR 0148](0148-split-keeps-the-active-pane-path-and-parks-the-other.md) の決定 7 で変わった**・#684）。入力行（`:` と検索と Ctrl+P）が開いている間はタブの鍵を引かない。`close` は #238 の閉じる流れ（`close_tab`）の 1 本を通す。
11. **一覧（「∨」）**: 新しい面は作らず、Ctrl+P の面（`CommandPalette`）を「開いているタブ」の候補で開く。候補の表示は題名と場所、実行は Ex の `tabnext {N}`（N は 1 始まりの帯の位置）。`tabnext` `tabprevious` `tabnew` `tabclose` を Ex の表に足す（`:tabclose` は閉じる流れを通すため、controller は「閉じたい」を `EditorFrame` に載せて ui が確認する）。Vim の `gt` `gT` `{N}gt` は `g` の接頭辞の表に足し、効果 `VimStepTab` を controller が `StepTab` / `SwitchTab` に写す。**形（行き先の数え方・失敗・型）は [ADR 0057](0057-tab-destination-is-one-pure-function.md) が決める**（効果の名前は `VimSwitchTab`・`:tabclose` は Nib の閉じる流れを通す）。
12. **色**: `core::Palette` に `tab_hover`（マウスを載せた非アクティブなタブの面）を 1 つ足す。組み込みの 9 テーマは `title_bar` と `tab_active` の各成分の平均（切り捨て）を値として持ち（ダークの茄子色は #27071D）、ユーザーテーマは省略できる（省略時は `tab_active`）。× と「∨」と「＋」にマウスを載せたときの面は `toggle` を使う。ui に色のリテラルは書かない。
13. **起動**: 起動引数のファイルは全部を順にタブで開き、最後に開けたものをアクティブにする。`--measure <json>` の組の読み方は変えない。開けなかった引数はタブにしない。告知は最後に失敗した 1 件だけ（ui の起動の告知は表示値の失敗を 1 件読む・#237 の工程 2 で確認。全件の告知は後続）。引数が無ければ空の「無題」が 1 本。
14. **縦切り（4 本の Issue・どれも main を動く状態に保つ）**:
    1. **状態（#237）**: 決定 1〜7 と 13 の application と core。ui はタブを 1 本だけ描くままで、見た目は変わらない。ただし**窓を閉じるときに未保存のタブを帯の左から順に確かめる所（決定 6 の後半）だけは、この縦切りで ui に入れる**。2 つ目のファイルを開くと見えないタブができるので、入れないと見えないタブの未保存の変更が確認なしで失われる（設計席が工程 2 の差分で気づいて前倒しした）。選ぶのは application の純関数 `next_unsaved_tab` で、ui はその結果で回る。
    2. **帯とマウス（#238）**: 決定 8・9・12 と renderer。タブを複数描く・クリックで切り替える・× と「＋」が効く・hover・ホイール。
    3. **鍵（#239）**: 決定 10 と、`eng/verify-window.py` の検査。
    4. **一覧と Vim の鍵（#240）**: 決定 11。
15. **範囲の外（後続）**: タブのドラッグの並べ替え・窓の外へ切り離す・前回のタブの復元・Ctrl+1〜9・使った順の切り替え・同じ文書を 2 つのタブで見る・外で書き換えられたファイルの検知・Vim の Ctrl-W の実装。

## 強制

- 契約（application と core の純関数）: #237 の分（決定 1 の束・決定 2 の `parked_` `active_` `closing_`・決定 3 の `NewTab` `SwitchTab` `StepTab` `CloseTab`・決定 4・5・決定 6 の `CloseTab`（ui の確認の流れは #239）・決定 7 の `tabs` `active_tab` `closing`・決定 13）は **active**（scope `--tabs` 88 checks・`tests/unit/TabsTests.cpp`・`python eng/protected-diff.py` の scope ごとの checks 数）。帯の送り量・hover・帯の幅（決定 2・3・7 の残り）と決定 8〜12 は **planned**（#238〜#240 の実装で **active**）。
- 契約（#238〜#240 の分）: 決定 8・9（帯の配置・送り量・hit・押した要素と離した要素・配置の入力）と決定 10（鍵の表）は **active**（`tests/unit/TabsTests.cpp` の `verify_band_scroll` `verify_band_hover` `verify_band_pointer` `verify_band_release` `verify_band_release_after_scroll` `verify_band_input_from_state` `verify_tab_keys` と、`tests/unit/CoreTests.cpp` の `verify_title_bar_rectangles` `verify_title_bar_tab_widths` `verify_title_bar_scroll_clamp` `verify_title_bar_scroll_into_view` `verify_title_bar_wheel` `verify_title_bar_hits`・`nib_tests --tabs` と既定実行・`ctest -R nib_unit`）。決定 11 の契約は [ADR 0057](0057-tab-destination-is-one-pure-function.md) の「強制」、Ctrl+Tab の順は [ADR 0058](0058-ctrl-tab-walks-tabs-in-recent-order.md) の「強制」に書いた。
- 閉じた和型の写し漏れ: `EditorIntent`（`NewTab` `SwitchTab` `StepTab` `CloseTab`）は **active**（#237・`std::visit` の網羅性）。`EditorIntent` の残り（`PointTitleBar` `ScrollTabs` `TitleBarWidth`・#238）・`TitleBarHit`（`tab_close` `tab_list`・#238）・`VimEffect`（`VimSwitchTab`・#240）も **active**（`std::visit` と `switch` の網羅性）。`StepTab` は #248 で `WalkRecentTab` に置き換わった（ADR 0058）。
- 1 打鍵の重さがタブの数に依らないこと: **planned**（1 本目の Issue で、タブを 50 本開いた状態の打鍵のベンチを `eng/measure-speed.py` に足すかを実測して決める。足すまでは設計席が merge の前に手で測る・QLT-014）。
- 実機の確認（クリック・hover・鍵・閉じる流れ）: **planned のまま**（機械の必須 check ではない）。道具は入った: 鍵と閉じる流れは `eng/verify-window.py --tabs`（#239 / #248）。本物のキー入力を送るので CI では回さず、施主に確かめてから設計席が回す。クリックと hover とホイールと一覧は、設計席が 1 回限りの撮影で確かめた（gate-proofs の #238 と #240 の節・QLT-013）。
- core が OS に触れないこと・ui に色のリテラルが無いこと: **active**（既存の `eng/symbols.py` と conformance）。
- #924 の追補（帯の文字の layout の保持）: renderer はタブの題名を `DrawTextW` で毎 frame 作らず、Ctrl+P の面と同じ型 `PaletteRowLayouts` の別の実体 `tab_layouts_` に DirectWrite の layout を保持して `DrawTextLayout` で描く。鍵は書式の同一性（文字単位の省略記号を焼いた `tab_format_`）・焼き方 `plain`・題名・欄の幅と高さ・DPI で、原点・色（hover と未保存の印の色）は鍵に入れない。上限は `palette_row_limit` の 4 倍。書式と DPI の作り直しでだけ捨て、テーマと面を閉じたときは捨てない。「＋」「∨」と窓の操作は線なので対象外。画素は `DrawTextW` と同じ（`tests/ui` の `GutterLayoutTests` の省略記号つきの題名）、生成の数は `nib_window_tests --palette` の `verify_tab_titles` が守る（**active**）。
- #1250 の追補（本文のダブルクリックとトリプルクリック・決定 9 の押しの続き）: 本文の押しは新しい意図を増やさず、既存の `PointText` に続けて押した回数 `PointerClicks{single, double_, triple}`（`src/application/PointerClicks.hpp`・既定値なし）を足す。数えるのは ui の `EditorWindow::counted_clicks` の 1 か所で、`WM_LBUTTONDBLCLK`（面の上でなければ）を `double_`、その後に `GetDoubleClickTime()` 以内（押しの窓メッセージの `GetMessageTime()` の差）かつ `SM_CXDOUBLECLK` × `SM_CYDOUBLECLK` の升の中の押しを `triple`（4 回目以降も `triple`）にする。時刻は ui だけが読み、application は回数だけを受ける。帯の押した要素の覚え（`title_bar_released`）と面のダブルクリック（ADR 0162）は変えない。application は点の下の文字（位置解決の境目が点より右なら手前の Vim の 1 文字・結合文字を含む・ADR 0053）を `pointed_character` で決め、通常モードは `vim_text_object_range` の `iw`（ADR 0031・空白の上は空白の連なり・空行は改行）を `vim_visual_range` と同じ写しで半開区間の選択にし、`triple` は行頭から次の行の頭まで（最終行は本文の終わり）。Vim モードは鍵を流さず、`VimStepSource` の 3 つ目の出どころ `PointerSelection{Selection, VimMode}` を core の `vim_pointer_selected` が受けて `VimSelect` で VISUAL の種類（語は `visual` で `iw` と同じ選択・行は `visual_line` で押した文字に両端）を直に置く（gvim の `do_mouse` が Visual を直に始めるのと同じ）。`vim_recorded` と `macro_recorded` を通らないので `.` の記録（`last_change`）とマクロの録画に入らない。待ち・回数・オペレータ・レジスタの名指しは捨て、INSERT は回数の反復なしで離れ（`vim_interrupted` と同じ捨て方・矩形の `I` `A` も写さない）、前が VISUAL なら前の選択を `visual_remembered` の 1 か所で `gv` に残す。gvim は INSERT からのダブルクリックの VISUAL を抜けると INSERT へ戻る（`(insert) VISUAL`）が、Nib は NORMAL へ戻る（受ける違い）。INSERT から押して離れたときは `'^`（`gi` の行き先）を書かない（単打の `interrupt_vim_insert` と同じ扱い・gvim は INSERT のままなので比べる相手が無い・受ける違い）。語と行を選んだ押しはドラッグを始めない（語単位に広げるドラッグは後続）。契約は `nib_tests --pointer`（既定実行にも載る・語・右半分・空白・行末・空行・全角・結合文字・行・最終行・Vim の VISUAL の種類と `y` と `gv`・VISUAL と INSERT から・`.` が残る・`vi` と INSERT の `<C-r>` の待ちの途中・`3ifoo` の途中・マクロの録画中）で **active**。実機は `eng/verify-window.py --double-click`（押しは `window_driver.double_click` の投函・Ctrl+S の 1 回だけ最前面）で、機械の必須 check ではない。マクロの録画中に押しても録らない（Vim はマウスの鍵そのものを録るが、Nib は鍵の外の押しを録らない）。
- #1464 の追補（決定 9 は窓の操作の 3 つにも効く）: ＿ □ × も帯の要素と同じく、押した要素と離した要素が同じときだけ動かす。事実（2026-11-11・#1449 の再現・配布の beta.9 と Debug ASan）: `press_caption` は `WM_NCLBUTTONDOWN` を飲み込むだけで押したボタンを覚えず、`WM_NCLBUTTONUP` で無条件に実行していたので、client の捕まえない押し（ミニマップ・Vim モードの本文）から上へ引いて × の上で離すと、未保存が無ければ箱なし・終了コード 0 で窓が消えた（使う人には「落ちた」に見えた。□ は最大化・＿ は最小化）。直しは第 2 の覚えを作らず、帯と同じ `left_pressed_` に押した窓の操作を覚え（`WM_NCLBUTTONDBLCLK` は 2 回目の押しとして同じ扱い）、離しの判定は `core::title_bar_released` の 1 本（写しは `src/ui/win32/CaptionPress.hpp` の `caption_step`）。押した後は窓が捕まえる（`SetCapture`・OS の既定処理が窓の操作で捕まえるのと同じ）ので、離しは窓の外でも `WM_LBUTTONUP` で届き、ボタンから外れて離すと取り消し・外で押してボタンの上で離しても何もしない（Windows の標準・D82）。覚えは離したとき・`WM_CAPTURECHANGED`・ほかの非クライアントの押し・client の押しの入口（`click_client`）で消える。client の押しに捕まえを足す形は取らない（境と選択のドラッグの捕まえの道に触れる）。捕まえられなければ覚えない。起動画面の行の押し（`start_pressed_`）も非クライアントの押しと離しで消す。機械が守る範囲: `nib_window_tests --caption`（既定実行にも載る）は `caption_step` の列の規則（同じボタン・違うボタン・外して離す・捕まえを失う・ほかの押しと縁の押しで消える・タブの押しは残す）だけを守る（**active**）。窓の手続きへのつなぎ（`press_caption` が覚えて捕まえる・`release_left` の先頭の `release_caption`・`click_client` と `press_start_entry` の後の離し）は `eng/verify-window.py --caption`（投函したメッセージだけ・前面を取らない・17 件・直す前の `press_caption` に戻した exe では 12 件落ちる）で確かめるが、CI の必須 check ではない。本物のマウスの 7 形（× で押して × で離すと閉じる・□ の最大化と元に戻す・＿ の最小化・× から本文と窓の外へ外して離すと閉じない・ミニマップから × で閉じない・未保存なら離した後に「保存しますか」）は 2026-11-11 に Debug の exe で 1 回ずつ実機で確かめた（`D:/NeNeNib/evidence/1464-caption/`）。タッチとペン・Snap Layouts・最大化の途中の DPI の変化は確かめていない。
- #1498 の追補（縁は窓の操作より先に勝つ）: `WM_NCHITTEST` の答えは ui の `window_hit`（`src/ui/win32/WindowHit.hpp`）の 1 本。最大化していない窓では縁（8 DIP・8 方向・`border_hit`）が帯の要素より先に勝ち、右上の角（HTTOPRIGHT）・× □ ＿ の上端（HTTOP）・× の右端（HTRIGHT）で大きさを変えられる（施主の試用 2026-11-12「右上の角が閉じるボタンに奪われる」・Windows の標準・D82）。最大化した窓（`IsZoomed`）は縁を引かず、隅の画素まで帯の要素（× など）を返す（直す前は最大化でも縁 8 DIP が 4 辺に残り、上端はタブと caption の上で HTTOP、左・右・下は HTLEFT / HTRIGHT / HTBOTTOM で、本文の左端・ミニマップの右端・ステータスバーの最下段の 8 DIP が押せなかった。直した後はどれも client と帯の要素になる。施主の試用の項目: 最大化してステータスバーの最下段とミニマップの右端を押す）。縁の幅は 8 DIP（標準の窓の伸縮の枠 `SM_CYSIZEFRAME` + `SM_CXPADDEDBORDER` は 96 DPI で 4 + 4 = 8 画素）で、窓の操作（46 × 40 DIP）の上だけ半分の 4 DIP（`border_over`・`window_hit` の 1 本の中）。理由: 標準の窓と Windows Terminal は右と角の伸縮の帯を見えない外側の枠に持ち、Windows Terminal の `_dragBarNcHitTest` は窓の操作の上では x だけで HTCLOSE などを先に返す（上端は drag bar の上の 1 画素ほどの枠だけが伸縮・ソースの読み 2026-11-12）。Nib は client が窓全体で外側の帯を持たないので、角・上端・右端の伸縮は内側に取るしかなく、8 DIP のままだと × の高さの 2 割が押せなくなる。施主の求め（角・上端・右端で変えられる）を保ったまま削る幅を半分にした（VS Code と Windows 11 の標準の窓を当てる実測はしていない）。縁の帯の押しは HTTOP などなので `caption_step` は覚えず `DefWindowProcW` の大きさ変更になる（#1464 の規則は帯の内側のボタンだけ）。× で押して捕まえた後は離しが client の `WM_LBUTTONUP` で届き、要素は `title_bar_target`（帯の配置）から引くので、押したまま × の上端の縁の帯へ出て離しても × として閉じる（ボタンの矩形の中・標準と同じ）。縁の幅は辺ごとの値（`RECT` の left / top / right / bottom）で、決めるのは純関数 `resize_borders(margin, zoomed, 窓の矩形, モニターの矩形)` の 1 本（最大化は 4 辺とも 0・最大化していなくてもモニターの端に接した辺は 0・レビューの後続 F1）。モニターの矩形は `hit_test` の中で `MonitorFromWindow` ＋ `GetMonitorInfoW` の `rcMonitor`（作業領域ではなく物理の端。マウスが止まる壁はモニターの端なので）を読み、取れなければ「どの辺も接していない」として 4 辺とも 8 DIP。接するかは「窓の辺 >= / <= モニターの辺」の等号つきの不等号で見る（Snap の窓は見えない枠の分だけ外へはみ出すことがある）。理由: 右半分に Snap した窓で画面の右上の角や右端へマウスを投げると、縁 8 DIP のままでは HTTOPRIGHT / HTRIGHT になって × に当たらない。標準の窓は伸縮の帯が見えない外側の枠にあって画面の外へ出るので、端へ投げると × に当たる（D82）。限界: 複数のモニターの間の辺もモニターの端として扱う（単純な 1 本の規則）ので、隣のモニターに接した辺では内側から大きさを変えられない。上端に接した窓（Snap でなく置いただけの窓も）は上の縁が無く、上端からは伸ばせない（下・左・右の縁と角は残る）。Snap の形の実機の確かめはしていない（施主の試用）。契約は `nib_window_tests --caption` の `verify_window_hits`（純関数・本物の帯の配置・期待値は定数の表・DPI 96 / 120 / 144 / 168 / 192 × 1000 × 700 と最小の 360 × 200 DIP × 19 点 × ふつう・モニターを取れない・最大化・右半分と左半分の Snap の 5 形、`resize_borders` の 14 行（中ほど・1 画素内側・Snap とはみ出し・上端・4 隅の四分の一・2 枚目のモニター・取得の失敗・最大化）・**active**）、窓の手続きは `eng/verify-window.py --caption` の `hit:` の 10 件（`WM_NCHITTEST` を送って答えを読む・CI の必須 check ではない・この PR では回していない）。
- #1789 の追補（タブの札・下書き＝実装席・受理は設計席）: マウスをタブ（本体か ×）に載せたまま OS の載せの待ち時間（`SPI_GETMOUSEHOVERTIME`・既定 400 ms）たつと、タブの下にフルパスの札を出す。どのタブかは載せた要素 `hovered` の 1 つが持ち、札の段は `EditorState::tab_tip()`（`TabTipPhase` の hidden / waiting / shown）だけで、第 2 の覚えを作らない。載せたタブ（`core::tab_tip_tab`・本体と × は同じタブ）が変わったときだけ `accept(PointTitleBar)` が waiting にして配達に `TabTipTimer::start` を載せ、ui がタイマーを張り直す（数え直す）。切れたら ui が合図 `TabTipTick` を 1 回送り、controller はまだ待っていて面も入力行も開いていなければ shown にする（何も変えなければ描き直さない）。`TabTipTick` は `detail::is_signal` の 1 本に載るので、`not_user_operation` を経て `keeps_tab_walk`・`begin_intent`・`map` の待ち・`keeps_wanted_x` の側になり、歩き・Vim の待ち・録画・`.`・undo を動かさない。消すのは apply の入口の `settle_tab_tip` の 1 か所で、`not_user_operation` でない意図（押す・鍵・帯のホイール・面や入力行を開く・モード）は写す前に hidden にして `stop` を載せる。合図・窓の寸法・外観・帯と面の hover では消さない。消えた後に同じタブに載ったままなら出し直さず、離れて載せ直すまで待たない（Windows のツールチップと同じ）。窓が非アクティブになると ui が `WM_KILLFOCUS` で hover を外す（`PointTitleBar{nullopt}`・帯の hover の見た目も消える）。非アクティブの窓では合図 `TabTipTick{window_active}`（ui が `GetActiveWindow` で読む）が偽なので出さず、待ちを終える（Windows の標準のツールチップと同じ・D82・V-1802 の L2）。帯の × と中ボタンは押した時点で `PointTitleBar{target, pressed}` を送って札を消す（離すのを待たない・L3）。帯と札の描画は `Direct2DRendererTitleBar.cpp`（同じクラスの別の翻訳単位・CNF-014）。右クリックのメニュー（#1051）を開く意図は使う人の操作なので札を消し、メニューが開いている間は合図が来ても出さない（`context_menu_active`・V-1802 の L4）。renderer は札を面の上・メニューの下に描く。札の文は `core::tab_tip_text`（区切りは `\`・無題は `ui_text` の「無題」）で、まだ読んでいないタブも `DocumentView.path` から作り、`reach_tab` を呼ばない。未保存の印は札に出さない。幅の上限は窓の幅 − 16 DIP − 左右の余白で、超えるパスは core の `middle_clipped`（Vim の 1 文字＝`vim_character_end` で歩き、code point と結合文字を割らない・後ろ側を 1 文字多く残す）で真ん中を「…」に替える。収まる最も少ない切り方は ui の `TabTipLayout`（保持の上限 1）が DirectWrite で測って二分探索する。置き場は `core::tab_tip_rect`（タブの左端・帯の下 4 DIP・右の端 8 DIP からはみ出すなら左へ寄せる）、見た目は地 `panel`・縁 1 DIP `panel_border`・角丸 6 DIP・UI の字体 12 DIP・`text`・余白 10 / 6 DIP・影と動きなし（`paint_tab_tip` の 1 本を renderer と画素の試験が通る）。OS のツールチップ（`TOOLTIPS_CLASS`）は使わない（窓は `WS_EX_NOREDIRECTIONBITMAP` で子窓の重ね合わせが効かない）。待ち時間は ui が起動と `WM_SETTINGCHANGE` で読む（ホイールの行数の `read_wheel_setting` と同じ形）。

## 結果

得られるもの: 1 つの窓で複数の文書を開ける。既存の編集・Vim・保存の経路は「アクティブな文書」に対して今のまま動くので、fixture 1844 件と既存の契約は触らずに済む。1 打鍵で写すのは参照の列だけ。帯の送り量と hover が application の状態なので、単体テストで守れる。
失うもの・残る穴: `EditorState` が「アクティブな文書の欄」と「脇に置いた束」の 2 つの形で文書を持つ（切り替えの 1 か所だけが両方を知る）。マウスを載せた要素が変わるたびに意図が 1 つ流れる（動くたびではない）。同じファイルの判定は大文字と小文字だけで、短い名前（8.3）とリンクは別のファイルとして開く。Vim モードでは Ctrl+W でタブを閉じられない。タブを切り替えると VISUAL の選択と組み立て中の命令は消える。一覧は Ctrl+P の面なので、「∨」の真下に出る小さい面（案の画）とは位置が違う。

## 縦切りを切るときの条件

どの縦切りの後でも、main に「使う人が書いたものを確認なしで失う道」が無いこと。縦切りの順を決めるときは、各段階の後の姿で、見えない状態（描かれないタブ・届かない鍵）が未保存の変更を持ちうるかを確かめる。持ちうるなら、その変更を守る所（確認・保存）を同じ縦切りに入れる。

## 却下した選択肢

| 選択肢 | 却下の理由 |
| --- | --- |
| `EditorState` をタブの数だけ持つ | 窓全体の値（テーマ・設定・モード・Vim のレジスタ）がタブごとに複製され、どれが正かを決める同期が要る（ARC-001） |
| 全部のタブの文書を `EditorState` の中に値で並べる | 状態は 1 打鍵ごとに写すので、写す量がタブの数と履歴の長さに比例する。速さのゲート（QLT-014）に乗る |
| 既存の `text()` `with_edit()` などにタブの位置の引数を足す | 編集・Vim・保存の全部の経路（`accept` のほぼ全部）を書き換えることになり、fixture と契約の全部が揺れる。アクティブな文書だけが編集の対象である間は要らない |
| hover と送り量を ui の一時の値にして、renderer に 2 つ目の引数を渡す | ui にだけある状態は単体テストで守れない（tests は core と application だけに依存）。renderer の入力が 2 本になる |
| 「保存しますか」を application の状態と意図にする | 今の確認は ui の 1 か所で動いている。確認の面を Direct2D で描く仕事が増え、タブの縦切りの外 |
| ~~Ctrl+Tab を使った順（MRU）にする~~ | **この却下は誤り**（仕様の D6・FR-005 は最初から「最近使った順」で、設計席が施主に確かめずに上書きした）。施主決定 D23 で使った順に直す。形は [ADR 0058](0058-ctrl-tab-walks-tabs-in-recent-order.md) |
| 「∨」の一覧のために新しい面を作る | Ctrl+P の面が既に候補の一覧・絞り込み・鍵の操作を持っている。面を 2 つ作らない（ARC-001） |
| Vim モードでも Ctrl+W でタブを閉じる | Vim の INSERT の Ctrl-W（語の削除）の手癖で、未保存の確認つきとはいえタブが閉じる。施主に説明したとおり Vim の鍵を優先する |

## 追補 2026-12-08（#2202）: 脇のタブを切り替えずに保存する口と、`:wa` `:wqa` `:xa`

- 状態: **提案**（下書き＝設計の文書の席・2026-12-08。hide が決める問いが 3 つ残っている: 採用案 [docs/design/2026-12-08-write-all.md](../design/2026-12-08-write-all.md) の §5。答えの後に設計席が仕様に D 番号を書いて受理する）
- Issue: #2202（親 #2189）。前の席が止めた所は `D:/NeNeNib/worktrees/2190-zz-wa/out/reports/done-2190.md`
- 照らした現物: まとめ枝 57（`origin/chore/2222-integration-57` の `29263ac1`。#2166 段 1 の保存の時の確かめと #2190 の `:qa` が入っている）
- 前提: 本文の決定 1・2・4・6（脇の束・切り替えの 1 か所・閉じ方）・[ADR 0010](0010-file-slice-fileport-encoding-detection-atomic-save.md)（保存・未保存の判定）・[ADR 0059](0059-session-remembers-tabs-and-loads-them-on-view.md)（まだ読んでいない文書・一覧）・[ADR 0133](0133-window-exit-contract.md)（`exit_plan`・`leave`）・[ADR 0137](0137-autosave-every-30-seconds.md)（退避番号・`autosave_plan`・追補 #1625 の最後の砦）・[ADR 0179](0179-the-transient-tab-is-one-window-mark-replaced-by-opening-in-place.md)（プレビューのタブ）・[ADR 0181](0181-vim-change-mark-is-one-engine-effect.md)（`content_position`）・[ADR 0202](0202-outside-file-changes-are-checked-by-stamp-and-reloaded-as-one-edit.md)（`guarded_save`・`FileStamp`・D134）

### 文脈

保存の道は今、アクティブな文書だけを書く。`save_document` → `write_document` は `state_.text()` `state_.document()` `state_.history()` を読み、保存時点の置き直しも `state_.with_history(...).with_document(...)` でアクティブだけに効く。脇の束（`ParkedTab` の `DocumentState`）を書いて保存時点を置き直す口は無い。タブのメニューの「保存」（#1051）はタブを切り替えてから保存する形で、切り替えは使った順・帯の送り・`reach_tab`・Vim の状態の捨て方（決定 4）を動かす。`:wa` が名前のある未保存のタブを全部書くには、切り替えずに脇の束を書いて「保存済み」に置き直す口が要る。

**本文の「編集の経路が触るのはアクティブな文書だけ」とは両立する。** 保存は本文を変えない。脇の束を切り替えの外で置き換える口は前例が 2 つある: 診断を置く `with_parked_diagnostics(position, ...)`（ADR 0161）と、まだ読んでいない文書を読んだ束に替える `with_loaded(position, bundle)`（ADR 0059 の決定 5）。どちらも本文・選択・履歴に触れず、使った順・帯の送り・アクティブを動かさない。この追補の口も同じ形にする。

Vim の振る舞い（`:help :wa` `:help :wqa` と `vim.exe -es` での実測・2026-12-08・表は採用案の §3）: `:wa` は変更のあるバッファだけを順に書き、書けないもの（名前が無い E141・`readonly` の E45・読み取り専用の属性の E505・書けない E212）は飛ばして**残りを書き続ける**。エラーが 1 つでもあれば `-es` の終了コードは 1。`:wqa` と `:xa` は同じ命令で（`:help` の見出しが同じ・実測でも同じ）、書けないものが 1 つでもあれば**書けたものは書いたまま、終わらない**。今のバッファは変わらない。外で書き換わったファイルは、そのファイルを書くときに 1 つずつ y/n を聞き、n はそのファイルを書かない（`:help timestamp` の節・`-es` では問いで止まって測れなかった）。外で消えたファイルは黙って作り直す（実測）。

### 決定（提案）

1. **`EditorState` の口は 1 本: `[[nodiscard]] EditorState with_parked_saved(AutosaveId tab, Document saved) const`。** 退避番号 `tab` の脇の束（読み込み済みの `DocumentState`）の `document` を `saved` に置き換え、表示値 `view` を置き直す（題名と未保存の印は `parked_active` と同じ式 `core::tab_title_for(saved.path, save_state_of(saved, bundle.history.content_position()), display_language_)`・`transient` は偽のまま）。本文・選択・履歴・スクロール・マーク・診断・語の表・Vim の値は変えない。アクティブの番号・帯に無い番号・まだ読んでいない文書を指されたら何も変えない（`with_parked_diagnostics` と同じ）。`active_`・`recency_`・`tab_scroll_`・`hovered_`・`autosave_ids_`・`tab_switches_`・`transient_` に触れない。
   - 名指しは帯の位置ではなく退避番号（ADR 0137 の決定 3・CLAUDE.md の自動退避の節・`OutsideQuestion` と同じ）。帯の位置 → 番号の写しは `autosave_ids()` の 1 か所で、位置 → 脇の列の写しは今の `parked_index_of` の 1 か所のまま。
   - 履歴は封じ直さない。脇の束の履歴は置くときに `parked_active` が `history_.sealed()` で封じてあり、置いた後は変わらない。保存時点は `bundle.history.content_position()`（呼び手が `saved_document` に渡す）。
   - 「保存済みにする」以外の置き換え（パスを変える・外の様子だけを置く）にこの口を使わない。パスが変わると言語と題名の出どころが変わり（`with_document` の言語の引き直し）、脇の束では面倒を見る所が無い。名前を付けて保存は今までどおりアクティブだけ。
   - 読みの口は足さない。controller は帯の位置ごとに今の `parked_bundle_at(position)`（アクティブ・まだ読んでいない文書は `nullptr`）と `autosave_ids()` を読む。

2. **controller の道は `write_tabs`（仮の名・grep で衝突なし）の 1 本。** `:wa` の族と、問い 3 で足すなら通常モードの「すべて保存」の両方がここを通る。手順:
   - 帯の位置を左から順に歩く（アクティブも自分の位置で。Vim のバッファの順に当たるのは、`:b {N}` が帯の位置を番号にしている #2191 の形）。歩く間にタブは増えも減りもしないので、位置はずれない。各位置で、そのときの `state_` から束を読み直す（前の位置の保存で `state_` が替わるため）。
   - **未保存でないタブは飛ばす**（判定は `save_state_of` の 1 か所）。まだ読んでいない文書は未保存になり得ないので、読まない・書かない（`reach_tab` を呼ばない・読みの port を頼まない）。プレビューのタブ（ADR 0179）は保存済みでしか居られない（決定 4-1 の不変条件）ので、ここに来ない。
   - **パスが無い**（無題）→ 書かずに失敗を 1 つ数える（文は Vim の `E141: No file name for buffer {N}`・N は帯の位置の 1 始まり）。
   - **アクティブなタブ** → 今の道 `guarded_save` → `save_document` をそのまま通す（プレビューの固定・言語サーバーの `didSave`・`replay_save_unsure_` は今の 1 か所のまま）。問いが立ったら決定 4。
   - **脇のタブ** → 決定 4 の確かめ → 本文のバイト列は `encoded_parts(bundle.text, bundle.document.encoding, save_line_ending_of(bundle.document, bundle.text.line_ending()), held)` の 1 本（今の `write_document` を「本文と文書を引数に取る形」にして、アクティブの道と共用する）→ `ports_.files.write(path, parts, FileWriteMode::replace)` → 成功したら `state_ = state_.with_parked_saved(id, stamped_as(saved_document(bundle.document, path, bundle.document.encoding, bundle.history.content_position()), stamp))` → そのタブの言語サーバーの `didSave`（今の `language_server_saved` はアクティブの番号で文書を引くので、番号と本文を受ける形に開く。リンクに無いタブなら何もしない）。
   - **失敗しても止めずに次へ進む**（Vim と同じ）。書けなかったタブの束は変えない（元のファイルは adapters が守る・ADR 0010 の決定 6）。
   - 切り替えない: `with_switched`・`leave_document`・`enter_document`・`reveal_active_tab`・`settle_vim_caret`・`reach_tab` を呼ばない。帯の送り・使った順・マウスを載せた要素・Ctrl+Tab の歩きは変わらない。
   - 終わりの知らせは 1 行（`:` の行の報せ・Vim の報せは訳さない）。書けたものが 1 つ以上で失敗が無ければ `Written`（`:w` と同じ字）、書くものが無ければ何も出さない（Vim と同じ）。失敗があれば帯の左から最初の失敗の文（`E141` か、今の `ex_write_failure` の文）を `reject` で出す（鳴る・`refusals_` が進むので、マクロと `map` の再生の中なら残りを打ち切る。Vim のエラーが写像の残りを捨てるのと同じ）。決定 4 で書かなかったタブがあれば、その知らせ（`ui_text`・問い 2 の答えで文を決める）を優先する。

3. **Ex の名前（core）**: `ExDocumentVerb` に 4 値 `write_tabs`（`:wa[ll]`）・`write_tabs_force`（`:wa[ll]!`）・`write_quit_tabs`（`:wqa[ll]` と `:xa[ll]`）・`write_quit_tabs_force`（`!` つき）を足し、`document_names` に 3 行（`wa` `wqa` `xa` と省略の長さ）。`write_all` の名前は adapters の翻訳単位の中の関数（`Win32FileAdapter.cpp`）にあるので使わない。`document_request_closes` の `switch` に 4 つの `case` を足す: `write_tabs*` は書いて偽を返す。`write_quit_tabs*` は書いて、失敗・書かなかったタブ・問いが 1 つも無いときだけ `:qa` と同じ閉じ方（今は `close_every_tab`・問い 1 の答えで決定 7 の道）へ進む。1 つでもあれば閉じない（書けたものは書いたまま・Vim と同じ）。
   - `!` の意味: Nib には `readonly` の設定が無い。読み取り専用の属性のファイルは、今の `:w!` と同じく書けずに失敗する（Vim の `:wa!` は属性を越えて書く・実測 S6。Nib の `:w!` が属性を外さないのに合わせる受ける違い）。`!` が外の変更の確かめを飛ばすか（`:w!` と同じか）は問い 2 の 2 つ目。

4. **外で書き換わった・消されたファイルに当たったタブ（問い 2・おすすめの形）**: 脇のタブは **書かずに残し、最後に 1 行で知らせる**（束は変えない・`diverged` / `missing` の印も段 1 では置かない。印は ADR 0202 の段 2 の `WindowActivated` の確かめが置く）。アクティブなタブは今の `:w` と同じく問いを立てる（`ask_save` の箱が `deliver` の後に出る。答えの道は今のまま）。`:wqa` `:xa` はどちらが 1 つでもあれば閉じない。
   - 確かめは今の `guarded_save` の判定の部分を「本文・履歴・文書を引数に取る」形に分け、アクティブと脇で共用する（`FilePort::stamp` の 1 回・印が違えば中身を 1 回比べる・`saved_text_of` で保存時点の本文を作る・64 MiB 超は比べずに「違う」）。問いを立てる所（`ask_outside`）はアクティブの道にだけ残す。脇のタブで印だけが違い中身が同じなら、そのまま書く。
   - 外で消えたファイルを黙って作り直さない（D134 の (3)）。Vim は黙って作り直す（実測 S13）が、仕様の決定が優先する。
   - 1 つずつ聞く形・そのタブへ切り替えて聞く形は採用案の §5 の問い 2 に並べた。

5. **自動退避の台帳**: 新しい道を作らない。保存したタブは次の `AutosaveTick` で `autosave_plan` の `step_of` が `discard` にする（帳面に番号があり、保存済みなら消す・今の表のまま）。窓を閉じるときは `clears_autosave` が全部保存済みを見て消す。`write_tabs` は `AutosavePort` を呼ばない。
   - 最後の砦（ADR 0137 の追補 #1625 の決定 5）: この口は脇の束の本文と改訂番号（`history.revision()`）を変えない。`:wa` の途中で落ちても、保存を終えたタブは保存済み（ディスクに同じ本文があるので退避を消してよい）、まだのタブは未保存のまま本文も同じ（退避は正しい）。規則「切り替えの回数が同じ ⇒ アクティブでないタブの本文に触れていない」はそのまま成り立つ。追補 #1625 の列挙（アクティブでないタブを意図の途中で書き換える道は無い）に「`:wa` の口は本文に触れない」を 1 行足す。

6. **undo と `content_position`**: 保存時点は束の履歴の `content_position()`。脇の束の履歴は封じてあるので、保存で単位は増えない。後でそのタブへ切り替えて `u` で戻すと位置が変わり、`save_state_of` が未保存にする（● が戻る・今の保存と同じ）。再生の中の保存の `replay_save_unsure_`（#1672）はアクティブの本文の畳みの話で、再生は脇の束に触れないので、脇の保存では立てない。

7. **`:qa` `:wqa` `:xa` の後の次の起動（問い 1）**: 2 つの形のどちらかを hide が決める。
   - **(A) × と同じく戻す**: controller は 1 意図だけの印（仮の名 `quit_window`・`close_request` と同じ置き方）を立て、ui は `deliver` の終わりで × と同じ `end_window` を通す。`:qa` `:wqa` `:xa` は未保存 0 を controller が確かめた後なので `exit_plan(user_close, 0)` が `leave_now` を返し、`leave(SessionEnd::window_closed)` が一覧を書く。`:qa!` は未保存を捨てて閉じるので、`ExitCause` に 1 値（仮の名 `forced_quit`）と `ExitPlan` に 1 値（仮の名 `leave_discarding`・`EndSession.unsaved_discarded` を立てる）を足す（ADR 0133 の決定 2 の表に 1 行）。履歴への記録は `window_closed` の形（使った順の古い方から全部）になり、タブを 1 本ずつ閉じる今の形の「閉じるたびに履歴を 1 回読み書き」が消える。
   - **(B) 今のまま**: `close_every_tab`（脇のタブを右から `CloseTab`・最後に `closing`）。次の起動でタブは戻らず、閉じたタブは 1 本ずつ履歴に入る。ui と `exit_plan` に触れない。
   - どちらでも、`:q` を最後のタブまで続けたときは今のまま（D22・一覧は空）。

8. **通常モードの「すべて保存」（問い 3）**: 足すなら `EditorOperation` に 1 値（仮の名 `save_all`・grep で衝突なし）、`operation_texts` に名前・読み・説明、ui の `runner_of` の表に 1 行（ADR 0078）。実行は意図 1 つ（仮の名 `SaveEveryTab`）を `send` して controller の `write_tabs` を通す（知らせは Vim の報せではなく `ui_text` の文にする）。鍵は今の `KeyChord` が Alt を持たないので、メモ帳の Ctrl+Alt+S（実機で確かめていない）を足すなら `KeyChord` に欄を足す仕事が別に要り、欧州の配列では Ctrl+Alt が AltGr と同じに扱われる（AltGr+S で字を打つ配列がある）。おすすめは F1 の一覧とタブの右クリックのメニュー（#1051）だけで、鍵は後。

### 段の切り方（提案）

| 段 | 入れる物 | 後にする物 |
|---|---|---|
| **1** | 決定 1〜6（`with_parked_saved`・`write_tabs`・`:wa[ll][!]` `:wqa[ll][!]` `:xa[ll][!]`・外の変更は問い 2 の答えの形・脇のタブの `didSave`）。`:wqa` `:xa` の閉じ方は今の `close_every_tab`。手引き 3 言語の「まだできないこと」から 3 つを外し、対応表と「使える `:` の命令」に足す | 問い 1 で (A) を選んだときの ui の道（段 2）・通常モードの操作（段 3） |
| **2** | 問い 1 が (A) なら決定 7 の (A)（印・`ExitCause` と `ExitPlan` の 1 値ずつ・`leave(window_closed)`）。`:qa` `:qa!` も同じ道に移す | — |
| **3** | 問い 3 が「足す」なら決定 8 | 鍵（`KeyChord` の Alt）は求められてから |

### 強制（提案・受理するまで全部 planned）

| 守る事 | 契約（scope） | 状態 |
|---|---|---|
| `with_parked_saved` が `document` と `view` だけを替え、本文・履歴・アクティブ・使った順・帯の送り・退避番号・切り替えの回数を変えない。アクティブ・帯に無い番号・まだ読んでいない文書では同じ状態 | `--tabs`（仮の名 `verify_parked_saved`） | planned |
| `:wa` の後、名前のある未保存のタブが全部保存済み（● が消える）で、アクティブ・使った順・帯の送りが変わらない。無題は E141 で残り、残りは書かれる。1 つの書き込みの失敗の後も残りを書く。書くものが無ければ何も出さない | `--ex-document`（`ExDocumentTests.cpp` に `verify_write_tabs`） | planned |
| `:wqa` `:xa` は全部書けたら閉じる（段 1 は `closing`）。1 つでも書けなければ閉じず、書けたものは保存済み | `--ex-document` | planned |
| 外で変わった脇のタブは書かれず、束は同じ参照のまま。アクティブは今の問いが立つ。消えたファイルを作り直さない | `--outside-changes` | planned |
| まだ読んでいないタブを読まない・書かない（読みの port の要求の数・`FilePort` の読みと書きの数が増えない）、`:wa` が履歴・自動退避・時計・起動画面の一覧に触れない、`FilePort::stamp` は印のある未保存のタブの数だけ | `--history` の `verify_quiet_paths` に 1 行（`:wa` を流す） | planned |
| 保存した脇のタブは次の `AutosaveTick` で退避が消える | `--autosave` | planned |
| `:wa` の途中で落ちたときの最後の砦の計画（保存済みのタブは `discard`・まだのタブは書く） | `--last-resort` | planned |
| 保存の後に脇のタブへ切り替えて `u` で戻すと未保存になる | `--saved-state-property` | planned |
| 脇のタブの `didSave`（リンクにあるときだけ・本文つきの形も） | `--language-server` | planned |
| `ExDocumentVerb` の 4 値の写し漏れ | `switch` の網羅性（CPP-002） | planned（段 1 で active） |
| (A) を選んだとき: `:qa` `:wqa` `:xa` の後に一覧が書かれ、次の起動でタブが戻る。`:qa!` は未保存を捨てたことにする | `--exit-plan`（表の 1 行）・`--session` | planned（段 2） |

### 却下した選択肢（提案）

| 選択肢 | 却下の理由 |
|---|---|
| タブのメニューの「保存」と同じく、1 本ずつ切り替えて保存して最後に元のタブへ戻る | 使った順・帯の送り・Vim の状態（決定 4 の捨て方）・プレビューの追従・`reach_tab` が動く。戻っても使った順は元に戻らない。最後の砦の「切り替えの回数」が進み、`:wa` の途中で落ちたときに何も退避しなくなる |
| `save_document` にタブの位置の引数を足し、アクティブと脇を 1 本で書く | 本文の却下（既存の関数に位置の引数を足す）と同じ。保存の後始末（プレビューの固定・`replay_save_unsure_`・言語サーバー）はアクティブにしか意味が無いものが混ざる |
| 脇の束の `Document` を何でも置き換えられる口（`with_parked_document`） | パスの変更・外の様子の置き直しまで切り替えの外でできてしまい、題名・言語の出どころが 2 つになる。今要るのは「保存済みにする」だけ |
| `:wa` で書けないタブがあったら、そこで止める | Vim は続ける（実測 S1・S4・S5・S7）。止めると、どこまで書けたかが使う人に見えない |
