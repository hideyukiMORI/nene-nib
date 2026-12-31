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
    - **追補（2026-12-08・#2194）**: Vim モードの INSERT の間の Ctrl+T は engine の `Ctrl-t`（字下げを 1 段深く・Vim の i_CTRL-T）へ送る（施主決定 D71「Vim と被るショートカットは Vim を優先」）。窓はタブの鍵より先に ui の表の関数 `vim_insert_key`（`src/ui/win32/VimSpecialKeys.hpp`・#1845 の `vim_completion_key` と同じ形）を引き、変換中は何も送らない。NORMAL / VISUAL と通常モードの Ctrl+T は `NewTab`、入力行の Ctrl+T は `SearchHop` のまま。`tab_command_for` は変えない（INSERT かどうかは core の `EditMode` に無い）。
11. **一覧（「∨」）**: 新しい面は作らず、Ctrl+P の面（`CommandPalette`）を「開いているタブ」の候補で開く。候補の表示は題名と場所、実行は Ex の `tabnext {N}`（N は 1 始まりの帯の位置）。`tabnext` `tabprevious` `tabnew` `tabclose` を Ex の表に足す（`:tabclose` は閉じる流れを通すため、controller は「閉じたい」を `EditorFrame` に載せて ui が確認する）。Vim の `gt` `gT` `{N}gt` は `g` の接頭辞の表に足し、効果 `VimStepTab` を controller が `StepTab` / `SwitchTab` に写す。**形（行き先の数え方・失敗・型）は [ADR 0057](0057-tab-destination-is-one-pure-function.md) が決める**（効果の名前は `VimSwitchTab`・`:tabclose` は Nib の閉じる流れを通す）。
12. **色**: `core::Palette` に `tab_hover`（マウスを載せた非アクティブなタブの面）を 1 つ足す。組み込みの 9 テーマは `title_bar` と `tab_active` の各成分の平均（切り捨て）を値として持ち（ダークの茄子色は #27071D）、ユーザーテーマは省略できる（省略時は `tab_active`）。× と「∨」と「＋」にマウスを載せたときの面は `toggle` を使う。ui に色のリテラルは書かない。
13. **起動**: 起動引数のファイルは全部を順にタブで開き、最後に開けたものをアクティブにする。`--measure <json>` の組の読み方は変えない。開けなかった引数はタブにしない。告知は最後に失敗した 1 件だけ（ui の起動の告知は表示値の失敗を 1 件読む・#237 の工程 2 で確認。全件の告知は後続）。引数が無ければ空の「無題」が 1 本。
14. **縦切り（4 本の Issue・どれも main を動く状態に保つ）**:
    1. **状態（#237）**: 決定 1〜7 と 13 の application と core。ui はタブを 1 本だけ描くままで、見た目は変わらない。ただし**窓を閉じるときに未保存のタブを帯の左から順に確かめる所（決定 6 の後半）だけは、この縦切りで ui に入れる**。2 つ目のファイルを開くと見えないタブができるので、入れないと見えないタブの未保存の変更が確認なしで失われる（設計席が工程 2 の差分で気づいて前倒しした）。選ぶのは application の純関数 `next_unsaved_tab` で、ui はその結果で回る。
    2. **帯とマウス（#238）**: 決定 8・9・12 と renderer。タブを複数描く・クリックで切り替える・× と「＋」が効く・hover・ホイール。
    3. **鍵（#239）**: 決定 10 と、`eng/verify-window.py` の検査。
    4. **一覧と Vim の鍵（#240）**: 決定 11。
15. **範囲の外（後続）**: タブのドラッグの並べ替え（**2026-12-22 の追補・#2437 で入れた**）・窓の外へ切り離す・前回のタブの復元・Ctrl+1〜9・使った順の切り替え・同じ文書を 2 つのタブで見る・外で書き換えられたファイルの検知・Vim の Ctrl-W の実装。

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
- #2188 の追補（Vim のモードのドラッグ・Alt+ドラッグ・Shift+クリックの選択と Ctrl+Z / Ctrl+Shift+Z・施主決定 D162 の (1)・FR-003）: 意図は増やさず、通常モードのドラッグと同じ `PointText` の 1 本を通す。ui はドラッグの動きと自動の送り（#1903 の `selection_timer`）で `PointText{extend, 押しの回数, 形}` を送り、押しの回数（`drag_clicks_`）と押したときの Alt（`PointerShape{characters, block}`・`src/application/PointerShape.hpp`・既定値つきの欄）を覚えるだけで、Vim のモード（NORMAL / INSERT / VISUAL）を見ない。`begin_selection_drag` の「通常モードだけ」の条件を外し、Vim のモードでは 2 回目・3 回目の押しの後もドラッグを始める（通常モードは今までどおり始めない）。application は `EditMode::vim` で `anchoring == extend` の `PointText` を `extend_pointed_visual` の 1 か所で受ける: 点の下の文字（`pointed_character`・行の外は行末の改行・本文の終わりより先は最後の文字）を求め、NORMAL と INSERT はキャレットを錨に `v`（Alt なら `Ctrl-v`）を始め、指した文字がキャレットと同じなら何もしない（動かさずに離した押しは移動だけ・gvim は同じ升の上の動きを捨てる）。VISUAL は種類を変えずに錨を残してキャレットの側を動かす（Vim の Shift+クリック＝右クリックの「近い端を動かす」形は入れない・右クリックはメニュー・D97）。ダブルクリックの後のドラッグは語の単位（gvim の `do_mouse` の `find_start_of_word` / `find_end_of_word`・押した文字より前なら指した語の頭から押した語の終わりまで、そうでなければ押した語の頭から指した語の終わりまで・押した文字は controller の `pointer_word_origin_`）、トリプルクリックの後は `visual_line` のままキャレットを動かす。engine へは `PointerSelection` に `PointerReach{starts, extends}` を足して渡し、`extends` は core の新しい入口 `vim_pointer_extended`（`vim_pointer_selected` と同じく鍵ではない・待ち・回数・オペレータ・レジスタの名指しを捨てる・`.` の記録とマクロの録画に入らない）が受ける。VISUAL の間は前の選択を覚えず（伸ばす途中で `gv` を書き換えない）、INSERT からは `Ctrl-o` と同じ印（`VimInsertRestart`・段 `waiting`・位置は押しが置いたキャレットのまま・`VimStepRestart.cpp`）を立てて VISUAL に入るので、操作の後と Esc の後に INSERT へ戻る（ADR 0182 の仕組み・gvim の `stuffcharReadbuff(Ctrl_O)`）。ダブルクリック・トリプルクリックの押し（`starts`）は変えない（INSERT からは NORMAL へ離れる・上の #1250 の追補の受ける違いのまま）。Ctrl+Z / Ctrl+Shift+Z は操作の表 `operation_bindings` に Vim の 2 行（`undo` / `redo`・`OperationModes::vim`）を足し、ui の `send_history` は Vim のモードで捨てるのをやめて `HistoryAction` を送る。controller の `history_in_vim` が `u` と `Ctrl-R` を `map` を通さずに流す（gvim の `mswin.vim` の noremap）: VISUAL と、NORMAL の打ちかけ（回数・オペレータ・1 鍵の待ち・レジスタ）は先に Esc、INSERT は先に `Ctrl-o`（打ちかけの単位を閉じて INSERT のまま戻る・`<C-O>u`）。`Ctrl+Y` は Vim の窓の送りのまま（D162 の (3)）。`<C-z>` は Vim の鍵の名前の表（`eng/vim-oracle.py` の `KEY_TABLE`）に無く `map` の左辺に書けないので、「`map` の `<C-z>` が先」は今は起きない。本物の Vim の実測（2026-12-17・端末版 vim.exe 9.1 の `--not-a-term`・`-u NONE`・`set mouse=a`・`test_setmouse` と `feedkeys` の `<LeftMouse>` `<LeftDrag>` `<LeftRelease>`・道具 `D:/NeNeNib/scripts/20261217/2188/mouse-probe.py`・`mousemodel=popup` `selection=inclusive`）: 押して別の文字へ動かすと `v`（錨は押した文字）、同じ升の上の動きは NORMAL のまま、行の外へは行末の改行まで、空行は改行を含む、全角の右半分はその文字、離した後も VISUAL、INSERT からのドラッグは操作と Esc の後に INSERT へ戻る、オペレータ待ちの押しはオペレータを捨てる、トリプルクリックの後のドラッグは `V` のままキャレットが動く、Alt の押しはキャレットを錨に `Ctrl-v`、Shift+クリックは NORMAL でキャレットから `v`・VISUAL で近い端を動かす。ダブルクリックの後のドラッグの語の単位は、この測り方（`<2-LeftDrag>` を `feedkeys` で流す）では語に広がらなかったので、Vim のソース（`src/mouse.c` の `do_mouse` の「When not found a match or when dragging: extend to include a word」）を根拠にした。受ける違い: Alt の押しは Vim では「キャレットから押した所までの矩形」だが、Nib は押した所を錨にする（Windows のエディタの Alt+ドラッグ・FR-003）。Alt を押しただけのクリックはふつうのクリック。全角の右半分へ動かしたとき Vim は VISUAL に入るが、Nib は同じ文字なので NORMAL のまま。VISUAL の間のふつうのクリックとリンクの跳びは Vim と同じく VISUAL を抜けてそこへ動く（設計席の決め・D162・FR-003・前は VISUAL のまま畳んだ。抜けるのは押しの入口 `vim_pointer_selected` の 1 本で前の選択は `gv` に残り、INSERT のドラッグと `Ctrl-o` の VISUAL は印が残るので押した所で INSERT へ戻る・Vim の実測と同じ）。レビュー（#2361）の後の直し: Vim のモードの押しは点の下の字を覚え（`VimPointerPress`・本文の改訂・タブの切り替え・操作中の枠が変われば使わない）、押した後の動き（`PointText.reach == extends`）はその字を錨と比べる相手にする（字の右半分を押しても手ぶれで VISUAL に入らず、右へ引けば押した字から選ぶ）。ui は Vim のモードだけ、押した点から `SM_CXDRAG` / `SM_CYDRAG` を越えるまで伸ばしを送らない（選んだ文字の掴みと同じ `beyond_drag_distance`・通常モードは変えない）。Shift+ダブル / トリプルクリックは語と行の選択のまま。Ctrl+Z / Ctrl+Shift+Z は Esc の後のモードで `Ctrl-o` を流すかを決め（INSERT のドラッグの VISUAL・`i<C-o>v`・`i<C-o>2` の Esc は INSERT へ戻る）、IME の変換中は何もしない。INSERT の行末で始めたドラッグの錨は行末（Vim は VISUAL の間の `ins_esc` が左へ戻さないので同じだが、実測はしていない）。`(insert) VISUAL` の間の印は `Ctrl-o` と同じなので、`.` が繰り返す変更は `Ctrl-o` の決定 6 に従う。Alt を押して離したときの窓のメニューの動き（`SC_KEYMENU`）は確かめていない。契約は `nib_tests --vim-mouse`（既定実行にも載る・範囲の種類 3 × 本文の形（全角・結合文字・行末・空行・折り返し・逆向き）の 12 の手つき × `d` `y` `c` `>` `I` `A` `gv` の 7 つを、鍵で同じ範囲を選んだ結果と比べる・動かさない押し・Shift+クリック・VISUAL の間のクリック・語の単位・INSERT のドラッグ・待ちとマクロ・通常モードは Alt を読まない・Ctrl+Z / Ctrl+Shift+Z の 4 モード）で **active**。`nib_tests --operations` と `--command-palette` の Vim の一覧の件数と「Vim に元に戻すが無い」の期待はこの決定で書き換えた。窓のつなぎ（`place_caret` が回数と Alt を覚える・Vim のモードでドラッグを始める）は窓を前に出す確かめ（`eng/verify-window.py`）をしていない。
- #2501 の追補（VISUAL の次の 1 キーを待つ間のクリック・#2188 の「クリックは VISUAL を抜ける」の例外）: 待ちの種類から扱いを決めるのは `EditorControllerView.cpp` の `vim_visual_click` の 1 か所で、答えは閉じた `VimVisualClick{leaves, keeps, extends, extends_and_leaves}`。写すのは `click_leaves_visual`。Vim 9.1 の測定（`v` `V` `Ctrl-v` とも同じ）: `f F t T r i a " m ' `` ` `` @ q z Z Ctrl-w` の待ちは押しを引数として食べて失敗するので、VISUAL のままキャレットも動かず、待ち・回数・レジスタの名指しだけを捨てる（`keeps`）。`g` の後の押しは `Ctrl-]`（タグへ跳ぶ）と同じで、錨と違う行なら複数行の選択をタグ名にできず、押した字へ伸びて VISUAL に残る（`extends`）。錨と同じ行なら、押した字まで伸ばした選択を `gv` と `'<` `'>` に残して NORMAL で押した字に居る（`extends_and_leaves`・Vim のタグが無いときの形。Nib にタグは無く、E426 は出さない）。`[` `]` の待ちと、待ちの無いクリック・回数とレジスタの打ちかけは今までどおり抜ける（`leaves`）。`gr` は Nib では言語サーバーの待ちだが、Vim の `gr` の測定に合わせて `keeps`。`\` の族（イージーモーション・ADR 0163）は Vim に無いので、Nib の決めで `leaves`。受ける違い: 矩形の `i` `a` は Nib では待ちにならない（ADR 0035 の決定 5）ので、その後のクリックは抜ける（Vim は残る）。待ちの間の Shift+クリックは対象外（今までどおり伸ばす・Vim は未測定）。待ちに食べられた押し（`leaves` 以外）は `VimPointerPress.eaten` に覚え、次の押しまでのドラッグは選択を伸ばさない（Vim も伸びない）。契約は `nib_tests --vim-mouse` の `verify_click_while_waiting` `verify_click_leaves_waiting` `verify_click_after_g` `verify_block_object_click` `verify_eaten_drag` `verify_eaten_click_then_keys`（**active**）。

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

- 状態: **受理**（下書き 2026-12-08・施主決定 D160（2026-12-10・hide「全ておすすめで」）で受理・実装 2026-12-17）。採用案は [docs/design/2026-12-08-write-all.md](../design/2026-12-08-write-all.md)（Vim の実測の表つき）
- Issue: #2202（親 #2189）。起点は #2340（ADR 0202 の段 2・外の変更の印）の枝
- 前提: 本文の決定 1・2・4・6・[ADR 0010](0010-file-slice-fileport-encoding-detection-atomic-save.md)・[ADR 0059](0059-session-remembers-tabs-and-loads-them-on-view.md)・[ADR 0078](0078-operations-are-one-table-for-keys-and-the-f1-list.md)・[ADR 0133](0133-window-exit-contract.md)・[ADR 0137](0137-autosave-every-30-seconds.md)・[ADR 0161](0161-language-server-diagnostics-are-document-values-drawn-as-underlines.md)・[ADR 0179](0179-the-transient-tab-is-one-window-mark-replaced-by-opening-in-place.md)・[ADR 0181](0181-vim-change-mark-is-one-engine-effect.md)・[ADR 0202](0202-outside-file-changes-are-checked-by-stamp-and-reloaded-as-one-edit.md)

### 文脈

保存の道は、アクティブな文書だけを書く（`save_document` → `write_document` が `state_` の本文・文書・履歴を読み、保存時点の置き直しも `with_history(...).with_document(...)`）。タブのメニューの「保存」（#1051）は切り替えてから保存する形で、切り替えは使った順・帯の送り・`reach_tab`・Vim の状態の捨て方（決定 4）を動かす。`:wa` が名前のある未保存のタブを全部書くには、切り替えずに脇の束を書いて「保存済み」に置き直す口が要る。

**本文の「編集の経路が触るのはアクティブな文書だけ」とは両立する。** 保存は本文を変えない。脇の束を切り替えの外で置き換える口は前例がある（`with_parked_diagnostics`・`with_loaded`・#2340 の `with_parked_disk`）。どれも本文・選択・履歴に触れず、使った順・帯の送り・アクティブを動かさない。

Vim の振る舞い（`vim.exe` 9.1 `-es` で測った表は採用案の §3）: `:wa` は変更のあるバッファだけを順に書き、書けないもの（E141・E45・E505・E212）は飛ばして**残りを書き続ける**。`:wqa` と `:xa` は同じ命令で、書けないものが 1 つでもあれば書けたものは書いたまま**終わらない**。今のバッファは変わらない。`:qa` が E162 で断ったときは、断ったバッファへ切り替える（2026-12-17 に `set hidden` の 3 バッファで確かめた: `:qa` の後の `bufname('%')` が変えた `b.txt`）。

### 決定

1. **`EditorState` の口は 1 本: `with_parked_saved(std::size_t position, Document saved)`。** 帯の位置 `position` の読み込み済みの脇の束の文書を `saved` に替え、表示値 `view` を置くとき（`parked_active`）と同じ式で作り直す。本文・選択・履歴・スクロール・マーク・診断・語の表・Vim の値・アクティブ・使った順・帯の送り・退避番号・切り替えの回数は変えない。アクティブ・範囲の外・まだ読んでいない文書なら何も変えない。
   - 名指しは下書きの退避番号ではなく**帯の位置**にした（今のコードを正とする: 同じ形の `with_parked_disk` `with_parked_diagnostics` が位置で、位置 → 脇の列の写しは `parked_index_of` の 1 か所）。書く道の中ではタブが増えも減りもしないので位置はずれない。
   - 「保存済みにする」以外の置き換え（パスを変える）にこの口を使わない。名前を付けて保存は今までどおりアクティブだけ。
2. **controller の道は `write_tabs(SaveEveryTab)` の 1 本**（`EditorControllerWriteTabs.cpp`）。`:wa` の族・F1 の一覧の「すべて保存」・タブのメニューの「すべて保存」・問いの答えの後の続きが全部ここを通る。
   - **見ているタブを最初に片付ける**: 見ているタブが名前つきの未保存なら、今の保存の確かめ `guarded_save` を先に通す。問いを立てたら（外で変わった・消えた）**何も書かずに**止まり、問いに続き `OutsideQuestion.rest`（`SaveEveryTab` の `active_answered` を立てた値）を添える。ui は答えが取消なら何も送らず（残りも書かない）、上書き・読み直す・別の名前で保存（箱で保存先を選んだとき）なら答えの意図の後に `rest` を送る。続きは見ているタブを書かず（未保存のままなら残りに数える）、残りを帯の順に書く。**Vim の順（前から 1 つずつ聞く）と違う**: 見ているタブの問いは見えている物なので先に聞き、脇のタブは聞かない（D160 の 2）。
   - 帯の位置を左から歩き、各位置でそのときの `state_` から束を読み直す。**未保存でないタブは飛ばす**（判定は `save_state_of` の 1 か所）。まだ読んでいない文書は未保存になり得ないので読まない・書かない（`reach_tab` も読みの port も呼ばない）。
   - パスが無い → 書かずに残す（文は Vim の `E141: No file name for buffer {N}`・N は帯の位置の 1 始まり・`:b {N}` と同じ数え方）。
   - アクティブ → **自分の番で、脇のタブと同じ確かめ（`outside_change_now`）をもう一度通し**、違えば書かずに「外で変わった」として残す（2 度目の問いは出さない）。頭の確かめの後に、帯の前のタブが同じファイルを別の綴り（junction・subst・8.3 名・UNC と割り当てたドライブ）で書いていれば、ここで見つかる（独立レビューの 1・黙って上書きすると先に保存済みと見せたタブの変更が消える）。通れば今の `save_document` をそのまま通す（プレビューの固定・`didSave`・保存時点・`replay_save_unsure_` は今の 1 か所のまま）。問いに答えた後の続きでは書き直さない（「上書き」が通っていれば答えた時点の印で保存済み・通っていなければ残す）。
   - 脇 → 決定 4 の確かめ → `write_text(束の本文, 束の文書, SaveDocument)`（`write_document` を本文と文書を引数に取る形に分けた 1 本・`encoded_parts` と `FilePort::write` は保存と同じ）→ 成功したら `with_parked_saved(位置, stamped_as(saved_document(...), 印))` → そのタブの `didSave`（`language_server_saved` と `holding_slot` を退避番号と本文を受ける形に開いた。送ってある席が無ければ何もしない）。
   - **失敗しても止めずに次へ進む**（Vim と同じ）。書けなかったタブの束は変えない。
   - 切り替えない: `with_switched`・`leave_document`・`enter_document`・`reach_tab` を呼ばない。
   - 知らせは 1 行。書けなかったタブがあれば、帯の左から最初の 1 つの文と残りの数（`notice_others`「（ほか N 件）」）を `reject` で出す（鳴る・`refusals_` が進むので、マクロと `map` の再生の中なら残りを打ち切る）。残した理由は閉じた enum `TabMissReason` で持ち、文にするのは `tab_miss_line` の 1 か所。`:wa` の族は Vim の報せの形を訳さない（E141・`"a.txt" Could not write file`・文字コードで書けない字）、F1 とタブのメニューの「すべて保存」は `ui_text` の文（`notice_tab_untitled_kept` `notice_tab_unwritten` `notice_tab_unencodable`・CNF-016・D82）。Vim に形の無い理由はどちらも `ui_text`: 外で変わった `notice_tab_outside_kept`・消えた `notice_outside_missing`・問いの答えの読み直しが大きすぎた `notice_reload_too_large`・読めなかった `dialog_file_unreadable`。問いの答えの道（上書き・読み直す）が失敗した理由は controller が `answer_miss_` に 1 つだけ覚え、続きが使って消す（答えの入口で消す）。書けなかった物が無ければ、Ex は `:w` と同じ `Written`（書く物が無ければ何も出さない・Vim と同じ）、操作は `notice_tabs_written`（数）か `notice_tabs_none_unsaved`。
3. **Ex の名前（core）**: `ExDocumentVerb` に 2 値 `write_tabs`（`:wa[ll]`）と `write_quit_tabs`（`:wqa[ll]` と `:xa[ll]`）を足し、`document_names` に 3 行。`!` は同じ条件（下書きの 4 値から減らした）: Nib には `readonly` の設定が無く、読み取り専用の属性のファイルは今の `:w!` と同じく書けず、外の変更の確かめも飛ばさない（D160 の 3）。ファイル名と範囲は受けない。
4. **外で書き換わった・消されたファイル（D160 の 2）**: 脇のタブは**書かずに残し**、最後の 1 行で知らせる（束は変えない）。確かめは #2340 の印（`diverged` `missing`）だけに頼らず、**書く直前にタブごとに** ADR 0202 の段 1 と同じ判定を通す（`FilePort::stamp` の 1 回・印が違えば中身を 1 回比べる・64 MiB 超は比べずに「違う」・消えた物を作り直さない）。比べの部分は `matches_saved` / `disk_agrees`（本文・履歴・文書を引数に取る形）に分けてアクティブと脇で共用し、問いを立てる所（`ask_outside`）はアクティブの道にだけ残す。`:wqa` `:xa` は残りが 1 つでもあれば閉じない。
5. **自動退避**: 新しい道を作らない。保存したタブは次の `AutosaveTick` で `autosave_plan` が `discard` にする。最後の砦（ADR 0137 の追補 #1625）: この口は脇の束の本文と改訂番号を変えず、切り替えの回数も進めない。`:wa` の途中で落ちても、保存を終えたタブはディスクに同じ本文があり、まだのタブは未保存のまま本文も同じ。
6. **undo と `content_position`**: 保存時点は束の履歴の `content_position()`（脇の履歴は置くときに封じてある）。後でそのタブへ切り替えて `u` で戻すと未保存に戻る。
7. **`:qa` `:qa!` `:wqa` `:xa` の後の次の起動は × と同じくタブを戻す（D160 の 1・下書きの (A)）。** controller はタブを閉じず、窓を閉じる頼み `window_quit`（`WindowQuit::checked` / `discarding`）を 1 意図だけ立てる（`close_request` と同じ置き方・`begin_intent` が消す・`window_request_pending` に入るので再生を打ち切る）。ui は `checked` を × と同じ `end_window(user_close, window_closed)`（controller が未保存 0 を確かめた後なので `exit_plan` は `leave_now`）、`discarding`（`:qa!`）を確かめずに `leave(window_closed)` へ通す（残る未保存は捨てたことにする）。`:qa!` は打った命令が「捨てる」の答えで、最後のタブの `:q!` が `closing` から直に `leave` するのと同じなので、下書きの `ExitCause` と `ExitPlan` の 1 値ずつは足さない（ADR 0133 の表は変えない）。`:q` を最後のタブまで続けたときは今のまま（D22・一覧は空）。前の `close_every_tab`（脇のタブを 1 本ずつ `CloseTab`・閉じるたびに履歴を読み書き）は消した。
   - `:qa` の E162 は、名指したタブが今のタブでなければ Vim と同じくそのタブへ切り替える（`SwitchTab` の 1 本・未保存のタブは読み込み済みなので読まない）。
8. **通常モードの「すべて保存」（D160 の 4）**: `EditorOperation::save_all`（鍵なし・両方のモード）、`operation_texts` に名前・読み・説明、ui の `runner_of` の表に 1 行（`SaveEveryTab{}` を送るだけ）。タブのメニューは保存の群の 3 つ目（`ContextMenuSlot{1, 2, nothing}`・どのタブで開いても全部のタブに効くので、まだ読んでいないタブでも使える）。鍵は求められてから（`KeyChord` に Alt が無い・AltGr の配列の問題は採用案の問い 3）。
9. **限界と細部（独立レビューの 5）**:
   - `:wqa` `:xa` で見ているタブの問いに「読み直す」と答えると、読み直して保存済みになった後に残りを書き、残りが無ければ窓が閉じる（読み直しも「片付いた」に数える）。
   - 書くのは UI のスレッドで、タブを順に同期で書く。遅いディスク（HDD・ネットワークの場所）で多くのタブを書く間は UI が待つ（裏の仕事にしない・保存の 1 本と同じ限界）。

### 強制

| 守る事 | 契約（scope） | 状態 |
|---|---|---|
| `with_parked_saved` が文書と表示値だけを替え、本文・履歴・アクティブ・使った順・退避番号・切り替えの回数を変えない。アクティブ・範囲の外では同じ参照 | `--write-tabs`（`verify_parked_saved`） | active |
| 書ける・無題・書けない・外で変わったタブの 24 の並び × 見ているタブ 5 か所で `:wa` `:wqa` `:xa`: 書けたタブだけ保存済み（書いた中身は本文そのもの）、残りは未保存、帯の順とアクティブは同じ、まだ読んでいないタブは読まず書かず、`stamp` は名前つきの未保存のタブの数（見ているタブは頭と自分の番の 2 回）だけ、本文は 1 バイトも変わらない、1 行は左から最初の 1 つと残りの数、残りがあれば閉じない | `--write-tabs`（`verify_write_tabs_property`） | active |
| 同じファイルを別の綴りで開いた 2 つ・3 つのタブ（脇が先・見ているのが先・3 つの綴り）: 保存済みと見せたタブの本文は必ずディスクの中身と同じで、書けるのは帯の左の 1 つだけ | `--write-tabs`（`verify_alias_orders`） | active |
| 書き手が開いたままの diverged の脇のタブ・消された脇のタブ・文字コードで書けない字の脇のタブは書かない、保存の形だけを変えた脇のタブは写して書く、脇のタブの didSave | `--write-tabs`（`verify_parked_diverged` `verify_other_parked_tabs`）・`--language-server`（`verify_parked_did_save`） | active |
| 「すべて保存」の失敗の文は `ui_text`、`:wa` は Vim の報せの形 | `--write-tabs`（`verify_operation_miss_texts`） | active |
| 見ているタブが外で変わっていれば先に聞いて何も書かず、上書きの答えの後の続きが残りを書く。取消なら何も書かない | `--write-tabs` | active |
| 保存した脇のタブは次の `AutosaveTick` で退避が消え、切り替えて `u` で未保存に戻る | `--write-tabs` | active |
| `:wa[ll][!]` `:wqa[ll][!]` `:xa[ll][!]` の名前・`!` は確かめを飛ばさない・ファイル名と範囲を断る | `--ex-document`（`verify_all_tab_names`） | active |
| `:qa` `:qa!` `:wqa` `:xa` はタブを閉じず窓を閉じる頼みを 1 意図だけ立て、閉じた後の一覧に全部のタブが載る。E162 は名指したタブへ切り替える | `--ex-document`（`verify_quit_all`）・`--write-tabs`（`verify_quit_keeps_session`） | active |
| 「すべて保存」の表の行（名前・読み・説明・鍵なし）とタブのメニューの 9 行 | `--operations`・`--context-menu`（タブのメニューの契約）・`nib_window_tests --context-menu`（描画） | active |
| `ExDocumentVerb` の 2 値・`EditorOperation` の 1 値・`WindowQuit` の写し漏れ | `switch` の網羅性（CPP-002） | active |
| ui が `window_quit` を × と同じ道へ通す・問いの答えの後に続きを送る | なし（ui の道は窓を出す確かめでだけ見える・手で確かめる） | planned |

### 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| タブのメニューの「保存」と同じく、1 本ずつ切り替えて保存して元のタブへ戻る | 使った順・帯の送り・Vim の状態・プレビューの追従・`reach_tab` が動く。最後の砦の「切り替えの回数」が進み、途中で落ちたときに何も退避しなくなる |
| `save_document` にタブの位置の引数を足す | 本文の却下（既存の関数に位置の引数を足す）と同じ。保存の後始末はアクティブにしか意味が無いものが混ざる |
| 脇の束の `Document` を何でも置き換えられる口 | パスの変更まで切り替えの外でできてしまい、題名・言語の出どころが 2 つになる |
| `:wa` で書けないタブがあったらそこで止める | Vim は続ける（実測 S1・S4・S5・S7）。止めると、どこまで書けたかが見えない |
| 脇のタブの外の変更を 1 つずつ聞く・そのタブへ切り替えて聞く | 採用案の問い 2 の案 2・3。D160 の 2 で案 1（書かずに残して 1 行）に決まった |
| `:qa!` のために `ExitCause` と `ExitPlan` に 1 値ずつ足す（下書き） | 打った命令が「捨てる」の答えで、最後のタブの `:q!` と同じく直に `leave` すれば足りる。表の行を足しても ui の分岐の数は同じ |

## 追補 2026-12-18（#2352）: 同じファイルを別の綴りで開いても 1 つのタブにする（実体の名前）

- 状態: **受理待ち**（実装席の下書き・2026-12-18）
- Issue: #2352。起点はまとめ枝 60（#2329 のシンボリックリンクの実体の保存・#2340 #2351 の外の変更と `:wa` の書く直前の確かめを含む）
- 前提: 本文の決定 5・[ADR 0059](0059-session-remembers-tabs-and-loads-them-on-view.md)・[ADR 0135](0135-temporary-files-are-unique-and-reclaimed.md)・[ADR 0202](0202-outside-file-changes-are-checked-by-stamp-and-reloaded-as-one-edit.md)

### 文脈

決定 5 の同じファイルの判定は経路の文字列（大小を区別しない序数比較）なので、junction・`subst`・8.3 名・UNC と割り当てたドライブ・シンボリックリンクの綴りで同じファイルを開くと 2 つのタブになり、片方の保存がもう片方の変更を潰し得た（本文の「残る穴」）。`:wa` は #2351 の書く直前の確かめで守ったが、根は 2 つのタブに開くこと。

### 決定

1. **実体の名前は最終の実パス**（`application::FileIdentity{final_path}`）。本文を読むために開いたハンドルから `GetFinalPathNameByHandleW`（`FILE_NAME_NORMALIZED`・`VOLUME_NAME_DOS`、だめなら `VOLUME_NAME_GUID`）で読み、`\\?\` と `\\?\UNC\` の頭を外す（`adapters::win32::file_identity_of` の 1 本）。取れない共有・形は値なし（`std::optional` の値なし）で、今の経路の文字列の比べだけに落ちる。2 つの実体の名前は経路と同じ `FilePort::same_file` で比べる（比べ方の正本は 1 つのまま）。
   - **番号（`FileIdInfo`）は使わない**: 依頼の見分け（番号が同じで実パスも同じなら同じ・実パスが違えばハードリンク）では、同じかどうかは実パスの比べだけで決まり、番号は答えを変えない。実パスは名前で決まるので、保存の置き換え（`ReplaceFileW`・同じ名前に置く）の後も替わらない（番号は置き換えで替わり得るので、毎回の保存で覚え直しが要った）。簡単な方を選んだ。
   - **ハードリンクの 2 つの名前は別のタブのまま**: 実パスが違うので自然に別になる。保存の置き換えで実体が分かれるため（今の動き）。
2. **開く回数を増やさない**: 開く道（`Win32DocumentReader::request`）は大きさと印（ADR 0202 の決定 1）を読む同じハンドルから実体の名前を読み、同期の読み・裏の塊の読みのどちらの結果にも添える（券ごとの覚えは印と同じ扱い）。外の変更の読み直し（`outside_document_read`）も同じハンドルから読む。`FilePort::read` と `verify_quiet_paths` の数える port は変えない。読みの仕事は本文の大きさに比例しない（API の 1〜2 回）。
3. **文書の束に覚える**: `Document.identity`（`OpenedDocument.identity` から `opened_record` が写す）。まだ読んでいない文書（`UnloadedDocument`）は持たない。
4. **開く道**: 決定 5 の (a)（経路の文字列で同じ）の後、読んだ結果の実体の名前が、読み込み済みのタブ（アクティブと脇の束）の実体の名前と同じなら、新しいタブを作らずそのタブへ移り（(a) と同じ `reach_open_tab`）、1 行「同じファイルを <そのタブの綴り> で開いています」（`UiMessage::notice_same_file_open`・3 言語）を出す。読んだ本文は捨て、移った先の本文・undo・未保存を変えない。名前は読んだ後にしか分からないので、別の綴りの開きは 1 回読む（今と同じ回数）。
5. **同じ文書かの判定は 1 本**（レビュー 1・2 の直し）: `EditorController::same_document(タブの経路, タブの実体の名前, 経路, 実体の名前)`（経路の文字列が `same_file` で同じか、両方が実体の名前を持ち同じ）と、それで帯を探す `document_tab_of(経路, 実体の名前, 飛ばす位置)`。`open_tab_of(経路)` は名前なしの `document_tab_of`。開く道・まだ読んでいないタブの読み・全文検索の当たりと定義・参照の着地（`land_project_hit`）・言語サーバーの編集の当て先（`server_edit_place`）が同じ 1 本を読む。
   - **着地**: `ProjectHitLanding.identity` に、開く道が読んだ実体の名前を覚えさせ（`identify_landing`・着地の経路と読んだ経路が同じときだけ）、別の綴りのタブへ移ったときもその行と桁へ着地する。
   - **言語サーバーの編集**: 開いていない綴りの URI は今どおり読み、読んだ実体の名前が開いているタブと同じなら読んだ本文を捨ててそのタブの今の本文（未保存を含む）へ当てる。同じ答えの中で 2 つの綴りが同じタブに当たれば、同じファイルの 2 つ目として答え全体を断る（今の同じ綴りの 2 つ目と同じ）。
   - **文字列だけの呼び手**（読む前・読まずに答える道）: `:w <file>` の E139（書く前に読まないので名前が無い・他のタブの保存は #2351 が守る）・Ctrl+P の面の開いているタブの見分け・ファインダーのプレビュー・履歴とブックマークの一覧の除外・参照の一覧の行の本文（どれも表示だけで、名前を得るには一覧のファイルを全部開くことになる）・エクスプローラーの選択（その後の `open_listed` が開く道を通る）。
6. **まだ読んでいないタブ**: `loaded_tab` で読んだときに、ほかの読み込み済みのタブと同じ実体と分かったら、**タブは畳まず**そのまま開いて同じ 1 行を出す（復元でタブが勝手に消えない）。2 つのタブの保存は ADR 0202 の書く直前の確かめ（#2351）が守る（`--same-file` の `verify_restored_tabs`: 2 つとも直して `:wa` すると左の 1 つだけ書き、もう 1 つは外の変更として未保存で残す）。
7. **覚え直し**:
   - **保存**（綴りが同じでも替わっても）は開き直さない: 保存の一時ファイル（`<置く名前>.nib-tmp-…`・同じフォルダ・ADR 0135）を書いたハンドルの最終の実パスのフォルダ（フォルダの綴りを解いた名前）に、置いた項目の本当の名前（`FindFirstFileW` がフォルダの項目から答える・ファイルは開かない・8.3 や大小の違いで打っても長い名前）を足した名前を `FilePort::write` の成功の値 `WrittenFile{stamp, identity}` で返し、`stamped_as` が新しい覚えにする（開いた後にリンクの行き先が替わってもずれない・レビュー 3）。取れなかったときだけ、同じ綴りなら読んだときの値を保つ（`saved_document`）。
   - **名前を読むのは文書の保存だけ**（レビュー 6）: `FilePort::write` の実装口は `WriteNaming`（`skipped` | `wanted`）を取り、`wanted` を渡すのは `write_document` の 1 か所。設定・一覧・履歴・自動退避の書きは `skipped`（既定の多重定義）で、`GetFinalPathNameByHandleW` と `FindFirstFileW` を呼ばない。
   - **外の変更の読み直し**は読み直しのハンドルの値に替える（取れなければ前の値・`reloaded_as`）。
   - **名前の変更**（エクスプローラーの名前の変更・`with_paths_moved`）は開くハンドルが無い。実体の名前が変えた綴りの下にあれば経路と同じ規則で写し、無ければ値なしへ落とす（古い名前を残すと、その名前に後から出来た別のファイルを同じと見てしまう。値なしは文字列の比べだけで、重なっても #2351 の確かめが守る安全な側）。

### 強制

| 内容 | 機械 | 状態 |
|---|---|---|
| 開く道の読み・外の変更の読み直し・保存の書きが添える実体の名前が、junction・8.3 名・シンボリックリンク・大小の違いで同じ、ハードリンクで違う（作れない形は理由を出して SKIP・junction は権限不要なので作れなければ落ちる） | `nib_adapter_tests`（`FinalPathTests.cpp` の `verify_final_paths`） | active |
| 名前を付けて保存・同じ綴りの保存・読み直し・エクスプローラーの名前の変更の後の覚え直し。保存は名前を頼む | `nib_tests --same-file` `--explorer-files` | active |
| 別の綴りのタブへの全文検索の当たりの着地・言語サーバーの編集が別の綴りの URI を開いているタブへ当て、2 つの綴りの重なり（開いているタブ・開いていないファイルのどちらも・`ServerEditFile.identity`）を断る | `nib_tests --project-search-controller` `--lsp-rename` | active |
| `subst` のドライブ（作って必ず外す）・裏の塊の読み（閾値 0 の読み手）が同じ名前。UNC（`\\localhost\<ドライブ>$`）は開ければ UNC 同士の 2 つの綴りが同じ名前（ローカルの名前とは別のまま・下の残る穴・開けなければ理由を出して SKIP） | `nib_adapter_tests`（`verify_final_paths`） | active |
| 別の綴りで開くとそのタブへ移って 1 行知らせ、本文・未保存・undo が残る（同じ綴りの開きと帯と枠が同じ・2 つの枠でも同じ）。名前が違う・無い読みは別のタブ。まだ読んでいないタブは畳まず知らせ、`:wa` は 1 つだけ書く | `nib_tests --same-file` | active |
| 起動と open のベンチは不変（QLT-014） | `eng/measure-speed.py` | 実装席では未計測（窓を前に出すので回さない約束・設計席のまとめ枝で測る） |

### 残る穴

- UNC（割り当てたドライブを含む）の最終の実パスは `\\server\share\…` のままで、同じファイルのローカルの名前とは同じと見ない（2 つのタブ・#2351 が守る）。
- 実パスを読めない共有（古い SMB など）は今の文字列の比べのまま。
- 2 つの綴りが同じ実体かは読むまで分からないので、別の綴りの開きは本文を 1 回読んでから捨てる。

### 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| `FileIdInfo` の番号で比べる | 上の決定 1。同じかの答えは実パスと同じで、置き換えの保存のたびに覚え直しが要る |
| `same_file` の中で両方の経路を開いて実パスを比べる | 開く回数が増える（呼び手は 20 か所以上・打鍵と描画の道もある） |
| 保存の後に保存先を開き直して読む | 依頼の「保存の道で開き直さない」。同じ綴りは値が替わらず、替わる綴りは一時ファイルのハンドルから作れる |
| 復元で同じ実体と分かったタブを畳む | 復元でタブが勝手に消える（依頼の答え）。知らせて残し、保存は書く直前の確かめが守る |

## 追補 2026-12-22（#2437）: タブをドラッグで並べ替える

- 状態: **受理待ち**（実装席の下書き・2026-12-22）。形は設計席が施主決定 D82（Windows の標準・ブラウザと同じ手つき）に合わせて決め、仕様の D182 に書いた
- Issue: #2437（hide の要望 2026-12-22「タブが複数ある時、タブをドラッグ&ドロップで位置を変えたい」）
- 前提: 本文の決定 3・8・9・[ADR 0058](0058-ctrl-tab-walks-tabs-in-recent-order.md) とその追補（`:tabmove`・`with_tab_moved`・使った順は変えない）・[ADR 0059](0059-session-remembers-tabs-and-loads-them-on-view.md)

### 文脈

本文の決定 15 は「タブのドラッグの並べ替え」を後続に置いた。位置の付け替えの口は `:tabmove` が使う `EditorState::with_tab_moved(position)`（アクティブなタブを position へ・退避番号は一緒に動き・使った順は位置だけ付け替える）が既にある。タブは押した時点で切り替わる（決定 9）ので、掴んだタブはアクティブで、この 1 本で足りる。

### 決定

1. **意図は 1 つ `DragTab { AutosaveId tab; std::size_t position; }`**（`src/application/DragTab.hpp`）。掴んだタブは帯の位置ではなく**退避番号**（`autosave_ids()`・再利用しない）で名指しする（ドラッグの途中に掴んだタブが閉じると右隣が同じ位置に入るため・#2439 のレビュー）。controller は番号 `tab` のタブがアクティブなときだけ `with_tab_moved(position)` と `reveal_active_tab()` を通す（`:tabmove` と同じ 1 本・タブの位置を引数に取る別の道を作らない・ARC-001）。違えば何もしない（まだ読んでいないタブを押して読みを待っている・ドラッグの途中に鍵でほかのタブへ移った・閉じた）。使う人の操作の側で、`is_signal`・`keeps_tab_walk`・`begin_intent` の表に載せない。全面プレビューの間も `SwitchTab` と同じく通す（`passes_full_preview_window`）。本文・選択・undo・Vim の待ち（回数・オペレータ）・録画・`.`・使った順の並びに触れず、まだ読んでいないタブを読まない。一覧 `session.v2` の形は変えない（位置は今までどおり窓を閉じるときに帯の順で書く）。
2. **落ちる位置は core の純関数 `tab_drag_destination(layout, dragged, x)`**（`TitleBarLayout.hpp`）。点の横位置が右隣のタブの中央を越えるたびに 1 つ右、左隣の中央を越えるたびに 1 つ左（ブラウザと同じ・D82）。帯のタブの幅は全部同じ（決定 8）なので、入れ替えた直後の同じ点は戻りの判定を越えない（振れない）。一度に複数の中央を越えれば複数動く。あふれた帯では点を見えているタブの領域に収めてから比べ、見えていないタブの中央は越えない。
3. **あふれた帯（D20）の端**: 点がタブの領域の左右の外にある間、ui のタイマー `WindowTimer::tab_drag`（150 ms おき・`tab_drag_edge_milliseconds`）が掴んだタブをその向きへ 1 つずつ動かし、controller の `reveal_active_tab` が帯を送る。向きは core の `tab_drag_edge(layout, x)`（-1・0・+1・あふれていない帯は 0）。帯の端まで来たら止める。点が領域へ戻れば外す。
4. **ui の押し（決定 9 は変えない）**: 押したときの切り替え（`SwitchTab`）は今のまま。その後に押したタブがアクティブになり、タブが 2 本以上なら窓が捕まえ（`SetCapture`）、押しを `TabGrab`（退避番号・押す前の位置・今の位置・押した点・最後の点・始まったか）に覚える。押したタブは押す前の番号と切り替えの後のアクティブの番号で比べる（読めずに帯から外れたタブの右隣を掴まない）。動き・端のタイマー・Esc の前に `tab_grab_still` が番号を確かめ、居ない・アクティブでなければ何も動かさずにドラッグを終える。しきい値は `GetSystemMetricsForDpi(SM_CXDRAG, dpi)`。横の動きが `SM_CXDRAG` を越えたらドラッグが始まり、落ちる位置が変わるたびに `DragTab` を送る。覚えの次の値と行き先は `src/ui/win32/TabDragPress.hpp` の純関数の 1 本（`tab_grabbed` `tab_drag_followed` `tab_drag_edge_stepped` `tab_drag_cancelled` `band_press_after_tab_drag`）。マウスの動くたびに通る所は `controller_.frame()` を呼ばず `title_bar_input(幅, DPI)` と `title_bar()` を読む。ドラッグの間の動きは帯の hover・境のカーソル・本文の選択へ渡さない。
5. **離し**: ドラッグが始まった後の離しはドラッグの終わりだけで、押しの覚え（決定 9 の `left_pressed_`）を消す。×・「＋」・「∨」・窓の操作は動かない。しきい値を越えなかった押し離しは今と同じ（`title_bar_released`）。
6. **Esc は押す前の位置へ戻す**（幅のドラッグ D78・境界のドラッグ D113 と同じ）。`DragTab{掴んだタブの番号, 押す前の位置}` を 1 回送り、その Esc を押し続けた繰り返しも離して押し直すまで食べる。ドラッグが始まる前の押しの Esc は食べない。
7. **捕まえを失った・窓が焦点を失った（Alt+Tab など）・右の押し（タブのメニュー）はその時点の位置のまま終える**（ブラウザのタブのドラッグと Windows の境のドラッグと同じ。戻すのは Esc だけ）。
8. **Vim のモードでも同じ**（帯のマウスはモードによらない）。

### 強制

| 内容 | 機械 | 状態 |
|---|---|---|
| 落ちる位置（中央の越え・振れない・端・あふれた帯の見えている範囲）と送る向き。`DragTab` が使った順を変えず、まだ読んでいないタブを読まず、一覧を帯の順で書き、Vim の回数の待ち・録画・undo を動かさず、あふれた帯で見える所へ送る。掴んだタブが閉じた後（帯の中ボタン・Ctrl+W）の `DragTab` は右隣を動かさない | `nib_tests --tab-drag` | active |
| 押し（アクティブになったタブだけ・番号で比べる・読めずに外れたタブの右隣を掴まない・2 本以上）・掴んだタブが閉じた／ほかへ移ったらドラッグを終える・しきい値の内側・入れ替え・帯の端の送り・Esc の戻り・ドラッグの後の離しが ×・「＋」・「∨」を動かさない | `nib_window_tests --tab-drag` | active |
| タイマーの番号と間隔 | `nib_window_tests --timers` | active |
| 実機の手触り（捕まえ・`SM_CXDRAG`・Alt+Tab・帯の端のタイマー） | 目視（設計席が施主の了承の下で回す） | 未確認 |
| 起動と打鍵のベンチは不変（QLT-014） | `eng/measure-speed.py` | 実装席では未計測（窓を前に出すので回さない約束） |

### 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| 位置の付け替えに新しい状態の口（「位置 a のタブを b へ」）を足す | 押した時点でアクティブなので `with_tab_moved` の 1 本で足りる（ARC-001） |
| 離したときにだけ 1 回動かす | ブラウザは動かす間に入れ替わる（D82）。落ちる先が目に見えない |
| 帯の端の送りを WM_MOUSEMOVE のたびにする | 点を止めると送りが止まり、動かす速さで送りが変わる |
| 捕まえを失ったら押す前へ戻す | ブラウザも境のドラッグもその時点のまま。戻すのは使う人が選ぶ Esc だけにする |

### 次の段の候補

- 掴んだタブがポインタに付いて浮く絵と動き（今は入れ替わりだけで見せる）・窓の外へ出して別の窓にする・ほかの窓へ移す。

## 追補 2026-12-28（#2251・段 1）: 名前は決まったが、まだ 1 度も書いていない文書

- 状態: 提案
- 前提: ADR 0010（FilePort・未保存の判定）/ 0059（タブの一覧）/ 0060（履歴）/ 0064（`:e` は面を開く）/ 0202（保存の前の確かめ）/ 0204（名前の検査と木の読み直し）
- 規則: D9 / D26 / D30 / D39 / D82 / D137 / D165、ARC-001 / ARC-010 / ARC-012、CPP-002

### 文脈

Vim の `:tabe new.txt` は、無いファイルの名前で空の文書を開き（`"new.txt" [New]`・`&modified` = 0・ディスクには出来ない）、`:w` で初めてファイルを作る。Nib は読みの失敗を 1 行知らせるだけだった。「カスタマイズを開く」の雛形のタブ（ADR 0206）は既に「名前は在るがディスクに無い」文書だったが、それを表す値が無く、外で先に `.nibrc` が出来ていても聞かずに上書きした。

### 決定

1. **値は `DiskState::unwritten` の 1 つ。** 名前は決まったが、まだ 1 度も書いていない。`path` は在り、印（`stamp`）は無い。`missing`（在ったのに消えた）とは別の値で、題名に印を付けない。最初の保存と、外で出来たファイルの読み直しで `agreed` になる。D39（命名は保存の成功時だけ）は名前を指定する Ex の保存の話で、この値は開く命令が名前を決める。
2. **作る入口は 3 つだけ。** `:tabedit` `:tabnew` の族、`:split` `:vsplit` `:new` `:vnew` ＋名前（どちらも `open_ex_tab`・`OpenFailureReply::new_document`）、「カスタマイズを開く」の雛形。Ctrl+P の一覧・起動画面・リンク・全文検索・前回のタブ・履歴は D26 / D30 のまま、`:e` は面のまま（ADR 0064）、Ctrl+O・起動引数・ドロップは失敗の箱のまま。
3. **書けないと分かる名前は開くときに断る（Vim との意図した差）。** Vim は親のフォルダが無い名前や `a<b.txt` でも開き、`:w` で E212 を出す。Nib は、打った後に保存できないと分かるより早いので、開くときに今までと同じ 1 行で断り、タブも枠も増やさない。検査は `core::entry_name_problem`（エクスプローラーの新規と同じ 1 本）と、親のフォルダの `FilePort::folder_exists`。`con.txt` も断る（Windows 11 の Vim は書ける）。260 字以上の親は `folder_exists` が「無い」と答えるので断る側に倒れる。在るファイルは名前の検査に掛かっても今までどおり開く。
4. **分ける命令は、開けないと分かる名前を分ける前に断る**（`refused_before_split`）。フォルダと、無くて空の文書も作れない名前が対象。在るが読めないファイル（拒否・文字コード）は読むまで分からないので、枠は分かれたまま 1 行の知らせになる。
5. **開いた後。** 本文は空・未保存でない・文字コードと改行の形は無題と同じ。報せは Vim の文のまま（訳さない）。同じ名前のタブが在ればそのタブへ移る（1 文書 = 1 タブ・決定 5 の (a)）。何も書いていない無題には、在るファイルと同じくそこに開く。
6. **保存の前の確かめは ADR 0202 の箱に乗せる**（同 ADR の 2026-12-28 の追補）。
7. **覚えない。** タブの一覧（FR-009・D9 は保存済みのファイルだけ）と閉じたファイルの履歴には `remembered_path_of` の 1 本を通し、`unwritten` は載せない。フォルダをごみ箱へ送っても `missing` にしない（消えたファイルではない）。
8. **最初の保存で木を読み直す**（D137・`saves_new_file`）。`:wa` が脇のタブを書くときも同じ。
9. **`:e!` は空に戻す**（Vim と同じ・undo の 1 歩で戻せる）。外で出来ていればそれを読む。
10. **開く道が `unwritten` のタブへ着地したら、外で出来たファイルを読む**（`reach_open_tab` の後の `settle_unwritten_landing` の 1 か所・独立レビュー m1）。Ctrl+O・Ctrl+P・木のクリック・全文検索の結果・`:tabe` などの開く道は全部ここを通る。未変更なら読み直しの 1 本（`read_now` → `reload_from`）で読んで `agreed` にし、ファイルが無いままなら何もしない。普通に開いたときと同じ仕上げ（段の幅の推し当て `guessed_unit_of` と、巨大な行の問い `ask_display`）は `reload_from` が付ける（#2537・ADR 0202 の追補 6）。外のファイルが 0 バイトなら、戻す物が無いので読み直しの知らせは出さない。打った後（未保存）なら本文に触れず、印（`FilePort::stamp`）で在ると分かったときだけ 1 行知らせる（`notice_outside_created`）。**ただの切り替え（帯のクリック・題名のダブルクリック・`gt`・Ctrl+Tab）はここを通らず、ファイルに触れない。**
11. **木の `a` が同じ名前を作ったら、その場で `agreed` にする**（`agree_created_file`）。自分で作った 0 バイトのファイルなので、続く保存は聞かない。作った直後の印の大きさが 0 でなければ、間に外の道具が書いたので `unwritten` のまま決定 10 に任せる。

### 強制

| 内容 | 機械 | 状態 |
|---|---|---|
| 開く形・断る名前・ほかの入口が今のまま・最初の保存・外で先に出来た・確かめと書きの間に出来た・一覧と履歴・`:e!`・雛形 | `nib_tests --unwritten-document` | active |
| 開く道の着地で読む・打った後は触れずに知らせる・ただの切り替えは読みも印も頼まない・`:wq` `:x` は聞いてタブを残す | `nib_tests --unwritten-document` | active |
| 木のクリックの着地で読む・木の `a` で作ったファイルの次の保存は聞かない | `nib_tests --explorer-files` | active |
| 無い名前で空の文書を開く（親が無ければ断る） | `nib_tests --tab-ex` | active |
| 最初の保存（`:w` と、脇のタブを書く `:wa`）で木を 1 回だけ読み直す | `nib_tests --explorer` | active |
| 値が増えたら `absent_from_disk` と `ever_on_disk` の `switch` が落ちる（`== DiskState::…` で読む所は落ちない） | コンパイラ（CPP-002） | active |

### 残る穴

- 自動退避から戻した文書は `unwritten` を失い、最初の保存は確かめない（ADR 0202 の残る穴と同じ）。
  - **追補（2026-12-31・#2533）**: 戻すときにファイルが無ければ `unwritten` で戻す（ADR 0137 の 2026-12-31 の追補）。決定 2 の「作る入口」とは別で、書く前の文書を元の値に戻す道。戻す前に外で出来ていたファイルは今も確かめない。
- 外で先にファイルが出来ても、窓が前に戻ったときとタブを切り替えただけのときには知らせない（印が無いので確かめの対象に入らない）。開く道の着地（決定 10）と保存の前の確かめが守る。
- 「カスタマイズを開く」の雛形で `:e!` すると、雛形ではなく空になる（決定 9 と同じ 1 本を通るため）。undo で雛形に戻せる。段 1 はこのままにする。
- 指す先の無いシンボリックリンクの名前は、`:w` が毎回 `E13` になる（ADR 0202 の追補 5）。`:w!` なら書ける。
- 着地で読んだ直後に undo して保存すると、聞かずに外の本文を空で上書きする（印は読んだときの物で合っているため）。`:e!` と autoread と同じ性質で、読み直しの知らせと未保存の印は出る。
- 着地で読めなかったとき（拒否・文字コードなど）は、Ctrl+O でも失敗の箱ではなく 1 行の知らせになる。
- 定義・参照から今のタブ自身へ跳ぶときは、開く道を通らないので読まない。
- 同じファイルを別の綴りで開くと、書いていない文書は実体の名前を持たないので当たらず、タブが 2 枚になり得る。黙って上書きはしない（保存の前の確かめが聞く）。
- `:e {名前}`（段 2）と起動引数（段 3）は、下の 2026-12-29 の追補で入れた。

### 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| `missing` を使う | 題名の取り消し線と「外で消された」の問いに結び付いている |
| 印の無い文書を全部確かめる | 印を読めなかった文書と自動退避から戻した文書も止まる。別の問題なので分ける |
| `open_listed` の失敗を全部この形にする | 履歴・一覧・リンクの無いファイルが空の文書になる（D26 / D30 に反する） |
| Vim と同じく何でも開く | 書けない名前で打ち始め、保存で初めて失敗する |

## 追補 2026-12-29（#2538・D197・段 2 と段 3）: `:e` の面の行と起動引数からも、書いていない文書を開く

2026-12-28 の追補の決定 2（作る入口は 3 つだけ）に、入口を 2 つ足す。開いた後の形・断る名前・覚えない・最初の保存は、どれも同じ追補のまま。

1. **段 2: `:e {無い名前}` の面の「新しいファイル」の行。** 決めは ADR 0064 の 2026-12-29 の追補。面のほかの行（履歴・ブックマーク・同じフォルダ）は D26 / D30 のまま。
2. **段 3: 起動引数の無い名前は、聞かずに空の文書を開く**（`OpenFailureReply::dialog_or_new_document`）。メモ帳は作るかを聞くが、何も書かずに閉じれば何も残らないので聞かない。
   - 引数が 2 つ以上なら、在る物は今までどおり開き、無い名前はそれぞれの空の文書になる。帯の並びは引数の順。
   - 見つからない以外の失敗（拒否・共有違反・文字コードなど）と、親のフォルダが無い・使えない名前は、今までどおり失敗の箱。
   - 無い事は開く道の読みの失敗から知る。増えるのは、見つからなかった名前についての親のフォルダの確かめ（`folder_exists`）1 回だけ。
   - 起動が終わった後の `OpenDocument`（Ctrl+O・ドロップ）は失敗の箱のまま。関連付けと右クリックは起動引数と同じ道だが、在るファイルから来る。
3. **外に先に同じ名前のファイルができていたときの問いは、別の文**（D198・ADR 0202 の追補 7）。

| 内容 | 機械 | 状態 |
|---|---|---|
| 起動引数の形（1 つ・在る物と混ざる・失敗の箱のままの形・起動の後）とファイルに触れる回数 | `nib_tests --unwritten-document` | active |

**限界。** Nib の知らない選択肢（`--foo` のような引数）も名前として読むので、作業フォルダに `--foo` という名前の空の文書が開く（前は失敗の箱）。
