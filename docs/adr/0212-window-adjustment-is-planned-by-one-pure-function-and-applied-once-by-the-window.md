# ADR 0212 — 窓の調整のモードは、application が面の状態を持ち、core の純関数 1 本が動かす先を決め、ui が読んで 1 回だけ当てる

- 状態: 提案（2027-01-02・#2610。実装の前に NeNe Commander の枝を読み直して直せる）
- 日付: 2027-01-02
- Issue: #2610
- 前提: ADR 0078（操作の表）/ 0133（本窓を壊すのは `leave` だけ）/ 0199（窓の位置と大きさの記録）/ 0210（キーを全部引き取る面の手本・Vim のキーの問い）
- 施主決定: D211（6 問）・D210（1.6.0 に入れる）
- 規則: ARC-001 / ARC-003 / ARC-007 / ARC-010 / ARC-012、CPP-002 / CPP-005 / CPP-012、CNF-016

## 文脈

hide の依頼（2027-01-02）: NeNe Commander の 1.1.0 に向けた「ウィンドウ調整」を Nib にも入れる。入口のキーで、抜けるまで続くモードに入り、キーだけで窓を動かす・大きさを変える・決まった配置の図（9 種類）の領域に置く・ほかのディスプレイへ送る。形は[採用案](../design/2027-01-02-window-adjustment.md)、決めは D211。

Nib の今の姿（2027-01-02 に main `28554813` で読んだ）:

- 窓の位置と大きさを OS から読むのは `src/ui/win32/WindowPlacementCalls.cpp` の `window_placement_of` と `screen_areas`（`EnumDisplayMonitors`・宣言は「起動で 1 回だけ呼ぶ」）。書くのは `EditorWindowLifecycle.cpp`（記録の復元・中央・`change_dpi`）と `FullscreenWindow.cpp` の `SetWindowPos`、`EditorWindowPointer.cpp` の最大化と戻す。どれも ui/win32。
- 全画面（F11）の状態は ui だけが持つ（`FullscreenWindow::active`）。application には無い。Zen は application（`zen_`）。
- キーを全部引き取る面のいちばん近い手本は、Vim のキーの問い（ADR 0210）: application に `std::optional` の値 1 つ・ui の `take_face_key` の先頭で飲む・frame の欄 1 つ・専用の painter・`modal_open()` でほかの面と排他・知らない意図が来たら `settle_before` で閉じる。
- 「使う人が何かの途中か」は `reads_held()`（Ctrl+Tab の歩き・IME の変換・Vim の待ち・入力行と Ctrl+P の面）と `modal_open()`（設定・Vim のキーの問い）で問える。
- core の `ScreenArea{work, dpi}` はディスプレイの並びの順を持たない。前 / 次のディスプレイを決める仕組みは無い。
- `OperationKey::w` は在り、`{control, shift, w}` の行は両方のモードで空いている。

決めが要るのは、(a) 窓は OS の物で application は触れないのに、決めるのは application でなければならない事（ui は意図を送るだけ）、(b) 押し続けの繰り返しで何度も当たる事、(c) 自分が動かした窓の大きさの変化が、面を閉じる合図に見えてはいけない事の 3 つ。

## 決定

1. **入口は操作 1 つ `EditorOperation::adjust_window`**。表の行は `{adjust_window, OperationModes::both, KeyChord{true, true, OperationKey::w}}`（Ctrl+Shift+W・D211 の (1)）。F1 の一覧に載る。ui の `run_adjust_window` は、全画面かどうかの事実を載せた意図 `OpenWindowAdjustment{fullscreen}` を送るだけ。
2. **入れるかを決めるのは application の 1 か所**。`fullscreen` なら開かずに 1 行知らせる（D211 の (5)）。`reads_held()` か `modal_open()` なら何もしない（D211 の (3)）。それ以外は開く。Vim の NORMAL・INSERT・VISUAL は問わず、Vim の状態には触れない（抜けると入る前のまま）。Zen は問わない。
3. **面の状態は application の `std::optional<WindowAdjustment>`**（開いているか・選んでいる図と領域・直前の結果）。読み書きは `EditorControllerWindowAdjustment.cpp` に集める。`modal_open()` に足す。frame の欄は `EditorFrame::window_adjustment`。
4. **モードの中のキーは core の表 1 つ `window_adjustment_keys`**（キー・Shift / Ctrl・動作・案内の組・案内に見せるキーかどうか）。ui は `take_face_key` の先頭で、この表を引く純関数（`window_adjustment_action`）に通して飲む。案内の字は同じ表から作り、別の表を書かない。字のキー（`h j k l`・`+ -`・`c m r p n`・数字）は打たれた文字で照合し（配列に依らない）、矢印・`Tab`・`Enter`・`Esc` は仮想キー。表に無いキーは飲んで何もしない（本文にも Vim にも渡さない）。Alt の組は OS へ渡す。押し続けの繰り返しを受けるのは、動かす・大きさの動作だけ。
5. **動かす先を決めるのは core の純関数 1 本**。
   `window_adjusted(const WindowSituation &, WindowAdjustmentAction) -> std::expected<WindowAdjustmentPlan, WindowAdjustmentRefusal>`。
   - `WindowSituation`: 窓の矩形（物理画素）・状態（通常 / 最大化 / 最小化）・窓の DPI・今のディスプレイの作業領域・全部のディスプレイの `ScreenArea` の列。最小の大きさは今在る `minimum_window(dpi)` を使う。
   - `WindowAdjustmentPlan`: 閉じた和型（矩形へ動かす / 元に戻してから矩形へ / 最大化 / 元に戻す）。
   - `WindowAdjustmentRefusal`: 閉じた `enum class`（最大化の間は動かせない・これ以上小さくできない・作業領域に収まらない・ほかのディスプレイが無い・窓の姿を読めない）。1 値に `UiMessage` が 1 つ対応する。
   - 1 歩は 32 DIP を窓の DPI で物理画素にした値（整数演算・`std::lround` を呼ばない）。大きさは左上を留める。幅だけ・高さだけの最後の 1 歩は、最小か作業領域の端までの半端な歩を許す。
   - 配置の図は `constexpr` の表（9 種類・作業領域を 12 等分した格子の矩形）。隣り合う領域の境は同じ式で丸めるので同じ画素になる。最小の大きさに収まらない領域は断る。
   - 前 / 次のディスプレイは、作業領域の左上（左 → 上）の順で並べた列の隣（端で回る）。送った先では、作業領域の中の相対の位置と DIP の大きさを保ち、収まるように寄せる。並べ替えは小さな列の挿入で書く（`std::stable_sort` を使わない・ARC-003）。
6. **流れは「読む → 決める → 1 回だけ当てる → 知らせる」**。
   - ui は動作のキーを受けるたびに、窓と全部のディスプレイの今の姿を読み直し（`window_placement_of` と `screen_areas`。覚えておかない）、意図 `AdjustWindow{action, situation}` を送る。
   - application は `window_adjusted` を呼び、答えを `window_request`（`operation_request` と同じ形・1 意図に 1 つ）に立て、直前の結果を面の状態に書く。断りは面の 1 文になるだけで、要求は立てない。
   - ui は `deliver` の終わりで要求を読み、`SetWindowPos` / `ShowWindow` を 1 回だけ呼ぶ（要求は読んだら消える。描き直しや裏の仕事の完了で 2 回当たらない）。
   - 配置の図の `Enter` とクリックだけは、ui が当てた後に結果の意図 `WindowPlaced{applied}` を送る。当たっていれば application が面を閉じ、当たらなければ面を残して 1 文で知らせる。
7. **自分が動かした窓の変化で面を閉じない**。知らない意図が来たら面を閉じる関門（`settle_before` の `close_window_adjustment_before`）は、使う人の操作でない意図（`not_user_operation`: 大きさ・外観・DPI・合図）と、このモードの意図を「開いたまま」に数える。`WindowPlaced` は使う人の操作ではない（`keeps_tab_walk` と `begin_intent` の「保つ」側に書く）。`OpenWindowAdjustment` と `AdjustWindow` は使う人の操作（どの表にも書かない）。
8. **面は窓の上の中央の 1 枚**（D211 の (4)）。配置は core の `WindowAdjustmentPanel`（題・結果の 1 文・図 9 つ・案内。細い窓では図を折り返し、案内は入る分だけ）。描くのは `Direct2DRendererWindowAdjustment.cpp` と painter。色は `Palette` のトークン（`panel` `panel_border` `toggle` `accent` `muted`）だけ。文は `UiMessage` の 3 言語。文字組みは面の保持に入れ、`BodyTextLayouts` と `write_status` の枠は使わない。本文は暗くしない。
9. **面が開いている間のマウス**: 図の領域のクリックは、離した所が押した領域と同じときだけ置く。面の外のクリックは面を閉じる。ホイール・右クリック・IME は Vim のキーの問いと同じ所で塞ぐ。
10. **窓の位置の記録（`window.v1`）と設定には触れない**。記録は今までどおり閉じるときに書く。設定の鍵は足さない（D211 の (6)）。
11. **OS の機能はそのまま**。Win+矢印・Win+Z・最大化ボタンのスナップを横取りしない。ほかのアプリの窓は動かさない。

## 強制

- **active にする物（実装の PR で）**:
  - 契約 `--window-adjustment`（`nib_tests`）: 9 つの図のそれぞれで、領域が作業領域をすき間と重なり無く埋める・隣の境が同じ画素・どの答えの矩形も作業領域の外へ出ない・最小の大きさを割らない・最大化の間の動かす動作は断る・送った先でも収まる、を拡大率 100 / 125 / 150 / 200% と幅の違うディスプレイの組で確かめる。
  - 契約: `window_adjustment_keys` の全部の行が案内の組を持ち、同じキーに 2 つの動作が無い。`WindowAdjustmentRefusal` の全部の値に文が在る（`switch` に `default` を書かないのでコンパイルでも落ちる・CPP-002）。
  - 契約: 面が開いている間、`AdjustWindow` 以外のキーの意図が本文・Vim の状態・履歴・レジスタを変えない。`WindowPlaced` と大きさの意図で面が閉じない。`reads_held()` と `modal_open()` の間は開かない。
  - 契約 `verify_quiet_paths`: 起動・開く・打キーの道で `screen_areas` と `window_placement_of` の呼ばれる回数が増えない。
  - 文は CNF-016（3 列の行の数と順）。core の symbol は ARC-003（`eng/symbols.py`）。
- **planned**: 実機の窓での確かめ（`eng/verify-window.py` の節・拡大率の違うディスプレイをまたぐ送り）。窓を前に出すので hide の了承の後に回す。active にするのは段 4 の PR。
- **不能**: OS が窓を実際にその矩形に置いたかの保証（Windows が後から動かす事が在る）。`WindowPlaced` は「呼び出しが成功し、読み直した矩形が要求と同じ」までを言う。

## 限界と確かめていない事

- **拡大率の違うディスプレイへ送った直後の `WM_DPICHANGED`**: 今の `change_dpi` は OS の勧める矩形を当てる。こちらが決めた矩形と食い違うかは測っていない（Commander の ADR-0050 は「別の拡大率への移動の後に OS の大きさの変更が続く」と記録している）。段 4 の最初に probe で確かめ、要れば「自分の送りの直後の 1 回は勧めの矩形ではなく計画の矩形を当てる」形をこの ADR に追補する。
- `screen_areas` を起動の後にも呼ぶ（今の宣言は「起動で 1 回だけ」）。呼ぶのはモードの中の動作のときだけで、起動と打キーの道には入れない。
- Vim の `Ctrl-W` の待ちの途中に Ctrl+Shift+W が来たときの道（`press_vim_window_key` が操作の表より先に引かれる）は、実装の最初に確かめる。決めは「待ちの途中は何も起きない」。
- 録画（`q`）の中で入口のキーを押した場合、モードの中のキーは engine に届かないので録画に残らない。入口の操作そのものが録画に残るかは確かめていない（残さないのが決め）。
- NeNe Commander の形はまだ Commander の main に入っていない（PR #672）。実装の前に枝を読み直し、キーや図が変わっていれば D211 の (2)「Commander と同じ」に従って表を合わせる。

## 結果

- 得る物: キーだけで窓を置ける。2 つの製品で手が同じに動く。決める所が core の 1 本なので、図と歩の全部を窓を出さずに試験できる。
- 失う物・費用: 意図が 3 つ・操作が 1 つ・面が 1 つ増える。`take_face_key` の先頭に `optional` の判定が 1 つ増える（面が閉じている間の打キーの道に足すのはこれだけ）。速さのゲートで悪化が無い事を確かめる。
- 段: (1) この ADR → (2) 動かす・大きさ・中央・最大化と戻す、と面 → (3) 配置の図 → (4) ディスプレイの間の移動（probe が先）。
- 緑が証明しない事: 契約は計算と状態の遷移を守るが、OS が窓を置いた結果と、実際の見た目・押し続けの手触りは守らない。hide の試用で確かめる（D41）。

## 却下した選択肢

| 選択肢 | 却下の理由 |
| --- | --- |
| ui/win32 だけで作る（application を通さない） | 入れるかの判定・面の状態・文が ui に散り、第 2 の経路になる（ARC-001 / ARC-012）。窓を出さない試験が書けない |
| application に窓の port（`WindowPort`）を置いて読み書きする | 窓は ui の物で、application が OS を動かす入口が増える。今の「ui は意図を送り、要求を読む」形（`operation_request` `close_request`）で足りる |
| core の計算を ui が直接呼び、結果だけを application に知らせる | 決める所が ui になる。断りの文と面の状態の更新が 2 か所に分かれる |
| 入口を Ctrl+W にする（Commander と同じ） | Nib では通常モードの「タブを閉じる」と Vim の `Ctrl-W`（D211 の (1)） |
| モードの中のキーを Vim の engine に通す | engine は窓を知らない。録画・`.`・undo に残してはいけない物が残る |
| 窓の姿を面が開いたときに 1 回読んで覚える | 開いている間に OS や使う人が窓を動かすと食い違う。動作のたびに読み直す |
| 配置の図を設定で変えられるようにする | `settings.v9` は 1.5.0 の公開で閉じる。要ると分かってから（D211 の (6)） |
