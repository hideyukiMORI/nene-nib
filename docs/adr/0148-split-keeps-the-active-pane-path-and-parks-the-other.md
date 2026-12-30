# ADR 0148 — split は操作中の枠を今の経路のまま持ち、もう 1 つの枠を受け身の表示として脇に置く

- 状態: 受理（設計席 2026-10-19・hide 不在の自走の日。決定 1・4・5・6 は仮置きのまま hide の試用（2026-10-21・全部 OK）を通り、#688 #687 #692 が main `e383fe0`・本測定 12 対 pass（[記録](../quality/split-speed-2026-10-21.md)）。仮置きは 2026-10-22 に hide の承認で施主決定 D64 として仕様に記入した）
- 日付: 2026-10-19
- Issue: #680（親）・#681（計測器）・#682（状態と意図）・#683（ui と鍵）・#684（Vim の `Ctrl-w`）
- 規則: FR-003 / D6 / D12 / D22 / D40 / D45、ARC-001 / ARC-003 / ARC-004 / ARC-011 / CPP-002 / CPP-012 / QLT-014、ADR 0056 / 0059 / 0068 / 0078 / 0114 / 0120 / 0129 / 0133 / 0144
- 調査: `D:/NeNeNib/outputs/20261019/survey-split.md`（状態の欄の分類・本文の矩形の 5 か所・`BodyTextLayouts` の鍵・鍵の空き・Ex の `:q` 系・旧試作の衝突）

## 文脈

hide の指示（2026-10-19）「高速化の残を対応して、終わったら split の実装を試みて」。速さの壁は消えた（2026-10-18 の基準値: 単打 0.64 ms・長い行 1.57 ms）。採用条件は D45 / ADR 0120（単画面 S と 2 枠 P の中央値の差 ≤ max(1 ms, 0.25 S)・P の p95 ≤ 16.7 ms・固定 100 打鍵・同じ文書の 2 表示と別文書を別群で）。準備資料（`docs/design/2026-10-03-split-preparation.md`・D40）の案: 最大 2 枠・上下または左右の等分・文書タブは窓全体で 1 列を維持・選んだ文書を操作中の枠に表示・同じ文書を両枠に出せる・本文と undo は文書に 1 つ。

今の状態（調査 §1・§11）: `EditorState` はアクティブな文書の欄（本文・履歴・パス・保存位置）と表示の欄（選択・スクロール・欲しい列）を同じ層に持ち、切り替えでまとめて束 `DocumentState` に畳んで脇に置く（ADR 0056）。編集の経路が触るのはアクティブな文書だけ（CLAUDE.md §2）。controller にも表示ごとの欄（`view_geometry_` `pending_follow_` `pending_clamp_` `wanted_x_`）がある。本文の矩形は `core::body_layout` の 1 本で 5 か所から呼ばれる。`BodyTextLayouts` は幅を書式の鍵に持ち、幅が変わると保持を全部捨てる。旧試作（`test/404-split-*`）は同じ frame を 2 つの矩形に描くだけで、今の main には当たらない。

## 決定

1. **枠は最大 2 つ。左右（`vertical`）と上下（`horizontal`）の等分で、境界は動かせない。両枠の本文の幅は常に等しい。** 配置は閉じた `enum class SplitLayout { none, vertical, horizontal }`。左右の等分は `(band.width − divider) / 2` を切り捨てて両枠に同じ幅を与え、余りの 1 物理画素は境界（divider・1 DIP 以上）に足す。上下は高さを同じ規則で分け、幅は同じ。幅が等しいので `BodyTextLayouts` の書式の鍵（ADR 0114）は変えない（決定 8）。**hide の決定が要る点（仮置き）**: 枠の数 2・分け方は両方・等分固定。**2026-11-22 の追補（#1941）で境界を動かせるようにした**（比で持ち、等分は今の式のまま・文字組みの保持は幅を entry の鍵へ移した）。
2. **操作中の枠（active pane）は今の `EditorState` の経路そのもの。もう 1 つの枠（other pane）は受け身の表示 `PaneView` として `EditorState` の脇に 1 つだけ置く。** `PaneView{ tab: AutosaveId（帯の順でもパスでもない通し番号・ADR 0137 の `autosave_ids()` と同じ名指し）, caret: Offset, affinity, first_visible, first_row, horizontal, wanted_column }`。`SplitState{ layout, active_side: PaneSide { first, second }, other: std::optional<PaneView> }` を `EditorState` の窓の欄に足す（`active_side` は操作中の枠が画面のどちら側か。`first` は左または上。`with_split` は `first`、`with_pane_swapped` が反転する・2026-10-19 の実装席の指摘）（`layout == none` なら `other` は無し・両方が揃うのを不変条件にして `with_split` の 1 か所で置く）。1 枠は `SplitState{none}` で今と同じ経路を通る（旧経路や隠しフラグを残さない・ADR 0068 決定 6）。編集・Vim・IME・検索・面・保存・自動退避は今までどおりアクティブな文書だけに触れる。other の本文は読むだけ: `other.tab == active` なら `text()`、違えば脇の束 `DocumentState::text`（脇の束は不変なので読んで安全・`UnloadedDocument` は `reach_tab` の規則で分ける前に読む）。
   - 追記（2026-10-22・#800）: other の選択肢に Markdown のプレビュー `PreviewView` を足した（`OtherView = std::variant<PaneView, PreviewView>`・ADR 0155）。
3. **枠を移るのは `EditorState::with_pane_swapped` の 1 か所。** other の tab がアクティブと違えば、タブの切り替え（`reach_tab` → `leave_document` → `with_switched` → `enter_document`）と同じ道を通した上で、キャレットとスクロールを束の値でなく `PaneView` の値に置き替え、元のアクティブの表示を新しい other の `PaneView` に写す。同じ tab なら文書は動かさず表示の欄（選択はキャレットに畳む・`caret_affinity_`・`scroll_`・`vim_.wanted_column`）だけを入れ替える（`vim_switched_document` と同じ口）。使った順（`TabRecency`）は文書の切り替えのときだけ直す（同じ tab の枠の移動では動かさない）。controller の表示ごとの欄（`pending_follow_` `pending_clamp_` `wanted_x_`）は `leave_document` と同じく移る前に解決か破棄する。
4. **文書の選択は操作中の枠へ（D40）。** `NewTab` `OpenDocument` `SwitchTab` `WalkRecentTab` 帯のクリック・Ctrl+P・`gt` は今までどおりアクティブ（＝操作中の枠）を替え、other は不変。other が同じ tab を見ていても構わない（同じ文書の 2 表示）。**hide の決定が要る点（仮置き）**。
5. **閉じるのは「枠を閉じる」と「文書を閉じる」の 2 つの意図。** 文書を閉じる（×・Ctrl+F4・通常の Ctrl+W・`:tabclose`・最後の 1 本で窓を閉じる D22）は今のまま。閉じた文書を other が見ていれば、other はアクティブが向かう文書（アクティブを閉じたときは `close_active_tab` の隣・アクティブ以外を閉じたときはアクティブはそのまま）と同じ文書を見る（`PaneView` の表示は文書の先頭）。アクティブの文書が丸ごと置き替わるとき（無題の未変更タブへ開く `with_opened`）も、同じ tab を見る other は文書の先頭に戻す。枠を閉じるのは文書に触れず `SplitState{none}` に戻すだけで、保存の確認は要らない。意図は `ClosePane{}`（other を外す）の 1 つで、「操作中の枠を閉じる」は `SwitchPane` → `ClosePane` の 2 段で表す。操作 `close_pane`（Ctrl+Shift+F4）と Ex の `:q` 系と Vim の `Ctrl-w c` `Ctrl-w q` は**操作中の枠**を閉じ、`:only` と `Ctrl-w o` は other を閉じる（#692 のレビュー Q1・向きを揃えた）。2 枠のとき Ex の `:q` `:q!` は操作中の枠を閉じ、`:wq` `:x` は保存に成功してから枠を閉じる（1 枠のときは今のとおり文書）。`:only` と Vim の `Ctrl-w o` は other を閉じる。**hide の決定が要る点（仮置き）**: `:q` が 2 枠では枠を閉じること。
6. **鍵。** 通常モードと Vim の両方で効く操作を `EditorOperation` に 4 値足す（ADR 0078・表の行・一覧にも載る）: `split_vertical`（Ctrl+\）・`split_horizontal`（Ctrl+Shift+\）・`next_pane`（F6・Shift+F6 も同じ・2 枠なので「隣」は 1 つ）・`close_pane`（Ctrl+Shift+F4）。`OperationKey` に `backslash` と `f6` を足し、`\` は JIS 配列の 2 つの物理キー（VK_OEM_5 の ¥ と VK_OEM_102 の ろ）を同じ `backslash` に写す（実機で確かめる・調査 §8）。Vim の `Ctrl-w` は engine が受ける（決定 7）。既に 2 枠のときの `split_*` は 1 行知らせて何もしない（同じ向きでも違う向きでも）。**hide の決定が要る点（仮置き）**: 鍵の割り当て。
7. **Vim の `Ctrl-w {s v w W p h j k l c q o}` は engine の 2 打鍵。** `VimSpecialKey::control_w` を足し、NORMAL / VISUAL で `input_wait` に「窓の命令の 2 打鍵目を待つ」を 1 値足す。2 打鍵目の表は `VimWindowCommand`（閉じた enum: `split_horizontal`(s, S)・`split_vertical`(v, Ctrl-v)・`next`(w, W, p, Ctrl-w)・`left`(h)・`down`(j)・`up`(k)・`right`(l)・`close`(c, q)・`only`(o)）で、engine は `VimEffect` に `VimWindowCommand` を 1 値返すだけ（`VimSwitchTab` と同じ形）。回数は読み捨てる（2 枠なので意味が無い・限界に書く）。表に無い 2 打鍵目は失敗（鍵の列を打ち切る）。`h j k l` は配置に合わないときも「隣の枠」へ移る（2 枠では隣は 1 つ・Vim の実機では動かないが、Nib は動かす・限界に書く）。controller は効果を決定 6 と同じ意図に写す。ui の `press_tab_key` が Vim で Ctrl+W を飲み込む扱いをやめ、engine へ流す。oracle の fixture は窓を観測できないので書かず、契約（`--vim-window`）で守る。
8. **frame と描画。** `EditorFrame` に `std::optional<PaneFrame> other`（`lines`・`caret`（キャレットは受け身の印）・`first_visible`・`total_lines`・`horizontal`・`display`・`grid`・`document: DocumentView`）と `SplitLayout layout` を足す。本文の配置は `core::body_layout` を `core::pane_layouts(client: LayoutRect, dpi, font_size, layout) -> PaneLayouts{ first: BodyLayout, second: optional<BodyLayout>, divider: optional<LayoutRect> }`（位置の順・引数は tidy の上限 4 つに収める）の 1 本に置き換え、どちらが操作中かは frame の `active_side` で引く（renderer は `active_side == first ? first : second` に操作中の本文を描く）、5 か所（renderer・EditorWindow 2・EditorPointer 2・`verify-window.py` の写し）を全部これにする。renderer は `draw_body(frame の active, active の BodyLayout)` を 2 回呼ぶだけで（other は `PaneFrame` から同じ `draw_line` 群を通す・IME の差し込みと `caret_rectangle_` は操作中の枠だけ）、境界を `panel_border` の色で 1 本描く。other の文字組みは同じ `TextLayoutPort` と `BodyTextLayouts` を通り、幅が等しいので書式の鍵は 1 つ。entry は同じ frame の `current_` に両枠ぶん並ぶ（同じ文書の同じ行は 1 つを共有）。格子の other は `GridCells` を other の索引から作る（索引は文書が持つので共有）。
9. **非操作枠のキャレットとスクロールの補正は core の純関数 1 本。** `core::offset_after_edit(Offset, const Edit&) -> Offset`（編集より前なら不変・後なら削除と挿入の差だけずらす・削除の範囲の中なら `at` へ畳む・ちょうど `at` の挿入は後ろへずらす）の 1 本（行の関数は作らない・2026-10-19 の差し戻し 1 で `line_after_edit` をやめた）。controller の `replace` / `undo_edit` / `redo_edit` の 3 か所で、`other.tab == active` のときだけ `PaneView` に当てる。`first_visible` は「その行の行頭の offset に `offset_after_edit` を当てて行番号に戻す」の 1 つの規則で動かし（先頭行の行頭への改行の挿入でも中身に追従する）、`first_row` は保つ（先頭行の行頭が削除の中に畳まれて別の行の途中へ来たときだけ 0 に戻す）。frame の `clamp` は other にも効かせる。`Edit.restore`（ADR 0052）は操作中の枠だけ。
10. **操作中の入力は窓に 1 つで、枠を移るときは `leave_document` と同じ扱い。** IME の変換は捨て（`CancelComposition` と同じ）、入力行（Ex・検索・面）は閉じ、Vim の保留（count・pending・`input_wait`）は捨てる（`Ctrl-w` 自体が Vim の命令なので保留は無い）。INSERT は NORMAL に戻さない（Vim の `Ctrl-w` は INSERT では効かないので、通常モードの F6 だけがこの道を通る・INSERT のまま移る）。IME の候補窓の位置 `caret_rectangle_` を書くのは操作中の枠だけ。
11. **マウスは点の下の枠へ。** クリックは other の矩形なら先に `SwitchPane` を送り（決定 3）、その後で `PointText`。ホイールは点の下の枠を送る（other なら意図 `ScrollPane{lines}`・枠を移らない）。ドラッグの選択は操作中の枠だけ（other を押した時点で移るので自然に満たす）。`WM_NCHITTEST` は変えない。
12. **session には保存しない。** `session.v2` のまま。起動は常に 1 枠（準備資料の案）。配置の復元は hide の決定の後に `session.v3` で。
13. **ステータスバーとタブの帯は 1 つ。** 表示は操作中の枠の文書。other の文書名は枠の中に描かない（見た目の採用案で決める・/design・D12）。
14. **速さの口は鍵。** ADR 0120 の 2 枠 P は、製品の exe に Ctrl+\（左右）か Ctrl+Shift+\（上下）を送って作る。測定用の起動引数は足さない。計測器は `eng/measure-speed.py` の `OPTIONAL_BENCHES` に `split-single-key-100`（S）と `split-pane-key-100-{same,other}-{vertical,horizontal}`（P）を足し、1 打鍵ずつ次の提示を待って 100 回（ADR 0120 決定 5）、中央値（50/51 番目の平均）と p95（nearest rank）と 16.7 ms 超の件数を出し、S と P の群別の判定を `--check` でなく専用の `--split-verdict` で出す（基準値 `perf-reference.json` には載せない・ADR 0138 の形）。

## 1 打鍵の道の費用

2 枠の 1 打鍵で増えるのは: other の `PaneFrame` の行の切り出し（見えている行だけ・同じ文書なら同じ `LineView` の作り直し）、other の文字組み（同じ文書の同じ行なら保持を共有・別文書なら別の entry）、`draw_body` 1 回分、`offset_after_edit` 1 回。減らさないもの: 保持の鍵・1 回の `Present`。目標は ADR 0120 の条件で、ゲートは #681 の計測器。

## 限界（分かっていて今回は採らない）

- 3 枠以上・入れ子・境界のドラッグ・枠ごとのタブ列・配置の永続化・同時 2 つの IME（準備資料のまま）。
- Vim の `Ctrl-w` の回数と `Ctrl-w {N}`・`Ctrl-w Ctrl-s`（`VimSpecialKey` に Ctrl-s が無い・#687 のレビュー R1）・INSERT の `Ctrl-w`（語の削除）・`Ctrl-w =` `+` `-` `<` `>`・`Ctrl-w n`（新しい枠に空の文書）・`Ctrl-w t` `b` `x` `r`。`h j k l` は配置を見ず「隣」。
- other の枠に文書名を出さない（見た目の案の後）。
- 削除の範囲の中にあった other のキャレットは `at` へ畳まれ、その削除を undo しても元の位置には戻らない（戻した本文の後ろ）。
- 同じ文書の 2 枠で枠を移るときも `leave_document` / `enter_document` を丸ごと通す（undo の単位も閉じる）。
- 入力行（Ex・検索・面）が開いているあいだは Ctrl+\ と F6 と Ctrl+Shift+F4 は効かない（入力行の鍵が先に受ける・ほかの操作の鍵と同じ）。
- 検索の `n` `N` と incsearch は操作中の枠だけ。`hlsearch` の面は両枠（`lines` の一致は同じ関数で作る）。
- other が `UnloadedDocument` を指すことは無い（分けるときと文書を閉じた後の隣は `reach_tab` を通す）。

## 却下した選択肢

| 選択肢 | 却下の理由 |
| --- | --- |
| 文書の表（ID）と表示の列へ全面移行（準備資料の案） | 編集・Vim・IME・保存・自動退避の全経路が「アクティブな文書」を前提に書かれており（ADR 0056）、2 枠のために全部を書き換えるのは限定試作の範囲を越える。受け身の other で同じ振る舞いを得られ、1 枠は今の経路のまま |
| `EditorController` を 2 つ持つ | 本文・undo・レジスタ・保存位置の二重化（ADR 0068 の却下） |
| `BodyTextLayouts` の書式の鍵から幅を外す | 幅を等しくすれば要らない（決定 1）。ADR 0114 を変えない |
| 測定用の起動引数で 2 枠にする | 製品に測定だけの口が増える。鍵で足りる |
| Vim の `Ctrl-w` を ui で受ける | 2 打鍵目の待ちは engine の `input_wait` の形が既にある（`f` `r` `q` `"`）。ui に Vim の状態機械を作らない |
| 枠を移るときに INSERT を NORMAL に戻す | Vim の `Ctrl-w` は INSERT で効かず、通常モードの F6 はモードに触れない方が素直 |

## 検証

- core: `pane_layouts` の等分と境界（奇数幅の余りは境界へ・両枠の幅が等しい・上下は高さ）・`offset_after_edit` の表（前・後・中・ちょうど `at`・undo で元に戻る）・`VimWindowCommand` の表と `input_wait`。
- application: 契約 `--split`（分ける → other が同じ tab・枠を移る → 選択とスクロールが入れ替わる・別の tab を開く → active だけ替わる・同じ文書を編集 → other のキャレットが補正される・undo でも・文書を閉じる → other が隣へ・枠を閉じる → none・`UnloadedDocument` を指さない）・`--vim-window`（`Ctrl-w` の 2 打鍵と失敗）・`verify_quiet_paths`（分ける・移るの道でファイルに触れない）。
- ui: `verify-window.py --split`（分けた直後の 2 枠・左で打つ → 右にも反映・F6 でキャレットの印が移る・クリックで移る・閉じて 1 枠・PNG を `compare-frames.py` の regions `body0` `body1` で）。
- 速さ: #681 の計測器で S / P の群別（ADR 0120）・既存の 8 本の `--check` で退行なし（静かな機械）。

## 追補（2026-11-22・#1941・hide の指示）境界を動かし、枠の幅と高さを変える

hide の指示（2026-11-22）「ペインの境界線の位置、つまり幅や高さの変更」。決定 1 の「等分で境界は動かせない」と限界の「境界のドラッグ」を外す。枠の数・分け方・閉じ方・配置を起動をまたいで保存しないこと（決定 12）は変えない。

1. **境界の位置は比で持つ。** `core::SplitShare{first, whole}`（位置の順の first の枠＝左か上が、境界を除いた帯の長さの first / whole を取る・既定の {1, 2} が等分）を `SplitState.share` に置く。`SplitLayout` と比は `core::PaneSplit{layout, share}` に畳んで `pane_layouts(client, dpi, font_size, PaneSplit)` の引数にする（tidy の上限 4 つ）。等分は今までの式（両枠に `(帯 − 境界) / 2`・余りは境界）のままで、等分でない比は first の長さを `split_first_length` の 1 本（`available × first / whole` を切り捨て・最小で挟む）で決め、残りを second が取る（境界は 1 DIP ちょうど）。窓の大きさが変わっても比のまま。使う人が比を決めるのは `EditorState::with_split_share` の 1 か所（1 枠なら何もしない）で、全面からの戻り（`without_full_preview`）は全面へ入るときに覚えた値を戻すだけ（新しい比を作らない）。分ける（`with_split`）・閉じる（`without_split`）は等分に戻す（閉じて分け直すと等分・Vim と同じ）。本文の 2 枠から全面プレビュー（ADR 0155 の改訂 15）へ出入りしても比は保つ（隠した枠と一緒に split を残す・使う人には戻ったときに同じ境界のほうが自然）。横のプレビューから全面へ入る道は split を空にして配置と側と比を覚え、側へ戻るときに比も置き直す（2026-11-22 のレビュー R4 の R1 では「抜けると等分」だったのを、施主の決め 2026-11-23 で直した・#1973。覚える所は全面の戻り先の `full_return_*` の並びの 1 つで、側のプレビューの無い全面から側へ出るときは等分）。`session.v2` と `settings.v5` には書かない。
2. **最小。** どちらの枠にも、左右なら「行番号の欄と余白 ＋ 本文 8 桁」、上下なら「本文の上の余白 ＋ 2 行」を残す（`pane_layouts` の中の 1 本・桁は字の大きさの 0.6 em を DIP に切り上げた見積もり。core は字幅を測れないので見積もり）。既定の字（13.5 pt・96 DPI）で左右 152 px・上下 70 px。帯が 2 つの最小より狭ければ比を読まず等分。
3. **マウス。** 境界の両側 3 DIP（面の境と同じ・`split_divider_hit`）でカーソルが左右（上下）の矢印になり、押して動かすと ui が `split_share_at(split_extent(...), 点 − 押したずれ)` で比に直して意図 `ResizeSplit{share}` を送る。ダブルクリックは等分、ドラッグ中の Esc は押す前の比（離すのを待たずにカーソルを決め直す）。押しの覚えの次の値と送る比は ui の純関数 `split_step`（`SplitPress.hpp`・ミニマップの `minimap_step` と同じ形・窓の試験 `--split-press`）の 1 本。当たりは `split_divider_start_under` の 1 本で、カーソル・押し・ダブルクリックが同じものを読み、Ctrl+P の一覧と全面プレビューの間は境界を出さない（全面の間は隠れた境界の位置の押しがプレビューのリンクや選択へ届く・レビュー R4 の M1）。面の境（ADR 0162 の追補 D78）と同じ形で、押した要素と離した要素の決まりと、マウスの動くたびに `controller_.frame()` も `delivery()` も呼ばない決まりを守る（読むのは split の 1 欄と字の大きさ）。比が変わったら `deliver` の `follow_split`（配置・比・操作中の側を比べる）が操作中の枠の寸法を送り直す（窓の大きさを変えたときと同じ道・先頭の行を保つ）。ドラッグの間は毎回 frame を作る（間引かない）。
4. **鍵。** 鍵の 1 回は `core::PaneSizing{resize, dimension, cells}`（`PaneResize { grow, shrink, set, maximize, even }`・`PaneDimension { width, height }`）で、比へ直すのは純関数 `sized_share(extent, 操作中の側, sizing, 升の画素)` の 1 本（操作中の枠の長さを決め、もう 1 つの枠が残りを取る・最小で止まる・向きが分割と合わなければ何もしない・`even` は向きを問わない）。controller の `resize_pane` の 1 本が窓から届いた寸法（`VisibleLines.split`）と今の比から `extent.first` を作り直して呼ぶ（同じ鍵列の中で続けて変えても古い寸法を読まない）。升は左右なら本文の書式の `0` の幅（`average_advance`）、上下なら行の高さ。
   - Vim の `Ctrl-w` の 2 打鍵目に `> < + - = _ |` を足す（表 `window_resize_bindings`・engine は効果 `PaneSizing` を返すだけ）。回数は升の数（既定 1）、`_` `|` は回数があればその数ちょうど、無ければ最大。`Ctrl-w` の後ろの回数（`<C-w>5>`）も受け、前の回数と両方あれば掛ける（Vim の normal_cmd が `Ctrl-w` の後で count0 を opcount へ移して数え直し、命令の前に掛ける・`2<C-w>3>` は 6・`2<C-w>3+` も 6・`5<C-w>>` と `<C-w>5>` は同じ・実測 `D:/NeNeNib/scripts/20261122/c2-window-count-probe.vim`）。前の回数と打ち直した桁は `"{name}` の後と同じ `VimState.register_count` に置く（`Ctrl-w` の待ちが残るあいだだけ）。移る・分ける・閉じるの鍵は今までどおり回数を捨てる。
   - Ex の `:res[ize] [N|+N|-N]` と `:vert[ical] res[ize] ...`（引数なしは最大・`0` は最小・範囲の形は unsupported_argument）。
   - 通常モードの操作 `widen_pane`「枠を広げる」・`narrow_pane`「枠を狭める」・`even_panes`「枠を等分に戻す」を `EditorOperation` の末尾に足す（既定の鍵なし・D82・両方のモードの F1 の一覧から）。広げる・狭めるの 1 回は分割の向きに 5 升（仮置き・hide の試用で決める）。
   - 本物の Vim 9.1 で測った振る舞い（`D:/NeNeNib/scripts/20261122/split-resize-probe.vim`・81×26・`winminwidth=1`）。Nib の最小は決定 2 の値。

     | 鍵 | 左の枠で | 右の枠で | 上下の分割 |
     | --- | --- | --- | --- |
     | `Ctrl-w >`（`5`） | 40→41（45）・右が残り | 右が 40→41（45）・左が残り | 変わらない |
     | `Ctrl-w <` | 40→39 | 右が 40→39 | 変わらない |
     | `Ctrl-w +` `-` | 変わらない（Vim は cmdheight を変える・Nib は何もしない） | 同じ | 操作中の枠が ±1 行 |
     | `Ctrl-w _`（`4`） | 変わらない | 同じ | 操作中の枠が最大（4 行） |
     | `Ctrl-w \|`（`10`） | 最大＝もう 1 つが最小（10 桁） | 同じ | 変わらない |
     | `200 Ctrl-w >` | もう 1 つの枠の最小で止まる | 同じ | 変わらない |
     | `Ctrl-w =` | 等分 | 等分 | 等分 |
     | `:resize N` / `+N` / `-N` / 引数なし / `0` | 変わらない | 同じ | N 行 / +N / −N / 最大 / 最小 |
     | `:vertical resize N` / `+N` / `-N` / 引数なし / `0` | N 桁 / +N / −N / 最大 / 最小 | 同じ（右の枠の幅） | 変わらない |

     Vim の幅は行番号の欄を含む窓の幅で、Nib も枠の帯（行番号の欄を含む）の長さを升で数える。oracle の fixture は窓の大きさを観測しないので、振る舞いはこの表と契約 `--split-resize` で守る。
5. **もう 1 つの枠の寸法。** 両枠の幅と高さが違ってよくなったので、窓は `VisibleLines` にもう 1 つの枠の寸法 `other_geometry` と行数 `other_lines` を添える（0 は届く前で、操作中の枠の値を使う）。controller はもう 1 つの枠の行（frame）と送り（`ScrollPane`）をその寸法で作る（`PaneSource.geometry`）。窓の大きさを変えたときのもう 1 つの枠は main のまま触らない（先頭の論理行と画面行をそのまま持つ）。境界が動いたとき（`VisibleLines.split` の帯の長さが同じで first の長さが違う・ドラッグと鍵）だけ、もう 1 つの枠も操作中の枠の `clamp_scroll` と同じ規則（先頭の論理行と画面行を保ち、その枠の寸法と行数で `constrained` に収める）で `clamp_other_scroll` が収め直す（レビュー R4 の R2）。操作中の枠は窓の大きさの変更でも収めるので、窓の大きさの変更だけは 2 つの枠で扱いが違う（main のまま）。プレビュー（ADR 0155）は枠の配置から自分で寸法を取るので、同じ境界がそのまま効く。
6. **文字組みの保持（ADR 0114 の決定 7 の扱いを変える所）。** `BodyTextLayouts` は今まで幅を書式の鍵に持ち、幅が変われば保持を全部捨てていた。2 枠の幅が違うと描画のたびに 2 回捨て合うので、幅を書式の鍵から外して entry の鍵へ移す（書式が幅に依るのは「幅が 0 か」だけなので、書式の鍵は `幅 > 0` を比べる）。entry は今までどおり完全な表示文字列・幅（`area`）・書式・表示形式・巨大な行の印が全部一致するときだけ使い、古い幅の entry は使わない（描画の終わりに直前の frame の分と一緒に消える）。描く前の名札つきの 1 本（2026-11-20 の追補）は名札と幅が同じ物だけを置き換える。1 枠の道で足したのは entry の照合の整数 1 つの比較だけ。窓の大きさを変えた直後の 1 frame は、今までの「全部捨てて作り直す」と同じく新しい幅の layout を作る（古い幅の entry は使わない）。
7. **速さ。** `nib_scroll_probe` に道 `split-type`（10,000 行の .cpp・折り返し・左右の 2 枠・同じ文書・`InsertText{x}`・両枠の行を枠の幅で問う）と `split-uneven-type`（同じ形で比 1 / 3）を足した。数字は PR と `out/reports/done-1941-split-divider.md`。

### 限界（この追補で採らない）

- 配置と比の起動をまたぐ保存（決定 12 のまま）・3 枠以上・入れ子・`Ctrl-w n t b x r`。
- 最小の桁は字の大きさからの見積もりで、字体の実際の字幅ではない。
- Vim の `Ctrl-w +` `-` を左右の分割で打ったときの `cmdheight` の変化は写さない（Nib に Ex の行の高さが無い）。
- `"{name}` の後の回数と `Ctrl-w` の後ろの回数が重なる形（`2"a3<C-w>4>`）は、`"` の後の桁に続けて数える（Vim は 6 × 4）。窓の命令の前にレジスタを選ぶ意味が無いので合わせない。
- `PaneSource` はもう 1 つの枠の寸法を参照の欄で持つ（作る所は `view_geometry_` と `other_geometry()` のメンバーへの参照だけで寿命が足りる）。作る所を増やすときは値で持つ形に変える。
- 境界のドラッグ中は 1 回の動きで `ResizeSplit` の frame と `follow_split` の `VisibleLines` の frame の 2 回、行を組む（前者は古い寸法）。動きは正しく、1 枠の道には影響しない。試用で重ければ見る。

## 追補（2026-11-23・#1972・hide の決め）広げる / 狭めるの 1 回分を設定で変える

1. **1 回分は設定 `pane_resize_step`（`settings.v6`・既定 5・1〜40・1 升ずつ）。** 決定 4 の通常モードの操作 `widen_pane` `narrow_pane` の「仮置き 5 升」を設定の値にした（既定は今の 5・hide が認めた）。読みは core の `pane_resize_step_of` の 1 本で、設定の読みと `:set paneresizestep=N` が共用する（範囲の外は E474 と同じ失敗・`set paneresizestep` と `?` は問い）。ui は `EditorController::pane_resize_step()` を読んで `PaneSizing` の `cells` に置く。Vim に同じ意味の option は無い（`winwidth` `winheight` は最小の幅で別物）ので、名前は現物の並び（`caret_motion_time` / `caretmotiontime`）に合わせた。設定の画面は「枠」の節の探して見る面のプレビューの後ろに段の上下の行。
2. **Vim の回数なしの `Ctrl-w > < + -` は既定で本物の Vim と同じ 1 升。設定 `pane_resize_step_vim`（真偽・既定 off・`pane_resize_step` の直後）が on なら 1 回分の設定の升。** 回数つき（`Ctrl-w 3>`・`3<C-w>>`）は on でも off でも回数どおり。`_` `|` `=` は升を読まない（今のまま）。controller が `vim_uncounted_pane_cells(step, on)` を `VimEditorView.uncounted_pane_cells` に置き、engine の `window_resize_of` は回数が無いときだけそれを読む（engine は設定を知らないまま）。`:set paneresizestepvim` / `nopaneresizestepvim` / `?`（真偽の表 `switch_options` にも 1 行）。設定の画面は同じ節に 2 つの値（「1（Vim と同じ）」「上の量に従う」）を巡る行。off が既定なので Vim の fixture の振る舞いは変わらない。
3. **鍵の読み。** どちらも v6 の後から足した鍵の形（無い v6 は 5 と off を補う・有れば厳密）で、v5 以前に在れば未知の鍵として拒否する（v5 の読みを緩めない・D91）。書く順は `caret_sparks`（`caret_motion_time` の後ろ・ADR 0192 の追補）の後ろ・インデントガイドの 4 つの鍵（ADR 0193 の決定 4）の前。v6 を書く最初の公開版は 1.2.0 で、公開した所で鍵の集合が閉じる（施主の決め 2026-11-24・まだ公開していない・ADR 0170 の「足した鍵の記録（v6）」）。

## 追補（2026-12-08・#2191）分ける Ex と `Ctrl-w n` `Ctrl-w x`・Ctrl 付きの別名

枠は 2 つまで（依頼書の決め 4）。3 つ目を作らない。

1. **Ex。** `:sp[lit] [file]` `:vs[plit] [file]` `:new [file]` `:vne[w] [file]` `:clo[se][!]` の読みは `src/core/ExSplitCommand.cpp` の 1 か所（名前の表 5 行・`ExResult.cpp` を太らせない）。答えは `ExResult.window`（`ExWindowCommand` に 5 値）と `ExResult.window_path`。`:on[ly]` は今の読みのまま。範囲の形（Vim の高さ・幅）と `:sp!` と展開の字は受けない。
2. **分けてから開く。** controller の `split_pane_with` が `SplitPane` を通してから、ファイルがあれば `open_ex_tab`（`:tabedit {file}` と同じ `open_document` の 1 本）、`:new` `:vne` と `Ctrl-w n` なら無題の新しいタブを操作中の枠に出す。もう 1 つの枠は分ける前の文書のまま。既に 2 枠なら `SplitPane` の知らせだけで、開かない。
3. **`:close`** は `Ctrl-w c` と同じく操作中の枠を閉じ、1 枠では何もしない（Vim の E444 は出さない・決定 7 の `Ctrl-w c` と揃える）。 → 1 枠の `:close` と `Ctrl-w c` は 2026-12-29 の追補（#2535・D199）で置き換えた。
4. **`Ctrl-w x`**（`VimWindowCommand::exchange`）は 2 つの枠の中身を入れ替え、操作中の枠の側は変えない。`SwitchPane` の 1 本で枠を移ってから、`EditorState::with_side_flipped` で側だけを戻す（Vim は同じ画面の位置の窓にカーソルが残る）。1 枠とプレビューの枠では何もしない。
5. **`Ctrl-w n`**（`VimWindowCommand::new_pane`）は `:new`。
6. **Ctrl 付きの別名**は `window_bindings` の同じ命令の行（`Ctrl-s` `Ctrl-h` `Ctrl-j`（`<NL>`）`Ctrl-k` `Ctrl-l` `Ctrl-q` `Ctrl-o` `Ctrl-n` `Ctrl-x`）。特別な鍵で届く `Ctrl-o` `Ctrl-n` `Ctrl-x` は `vim_window_control_character` が同じ値に写す。窓が今 Vim の NORMAL で engine へ送る Ctrl の鍵は `Ctrl-o` `Ctrl-x` だけなので、`Ctrl-w Ctrl-o` と `Ctrl-w Ctrl-x` は窓で効き、`Ctrl-h` `Ctrl-j` `Ctrl-k` `Ctrl-l` `Ctrl-n` `Ctrl-q` は engine の表にだけある（窓から送ると、`Ctrl-w` の後ろでない NORMAL の同じ鍵も engine へ行き、`Ctrl-j` `Ctrl-n` の下へ・`Ctrl-q` の矩形などの振る舞いが変わるので、送るかは後で決める）。`Ctrl-s` は保存の操作、`Ctrl-c` はコピーの操作が先に取るので届かない（Vim の `CTRL-W CTRL-C` は何もしない）。 → 窓からの届き方は 2026-12-25 の追補（#2219）で改めた。

強制: 契約 **active**（`tests/unit/TabExTests.cpp` の `verify_split_names` `verify_split_commands` `verify_split_keys`・`tests/unit/VimWindowTests.cpp` の `window_cases`）。

## 追補（2026-12-10・#2233・hide の感想）操作中の枠を線と幕で見分ける

hide の感想（2026-12-09）「ペインが分割されているときに、どちらがアクティブなのか分かりにくい」。決定 8 の違い（現在行の帯・キャレットの色・キャレットの行の行番号の色）だけでは足りなかった。見た目は案 C「線 ＋ 薄く」（設計席の絵 `D:/NeNeNib/outputs/20261210/design-split-fullscreen/project/SplitC.dc.html`・hide の返事の前におすすめで進めた。採用案の文書は設計席がまとめ枝で書く）。

1. **何を描くかは core の純関数 1 本。** `core::pane_emphasis(PaneEmphasisRequest{layout, active, body_focused, other_preview, full_preview}) -> PaneEmphasis{line, veil, veil_alpha}`（`src/core/PaneEmphasis.hpp`）。`line` と `veil` は印を描く枠の側（`std::optional<PaneSide>`・値なしは描かない）。ui（`Direct2DRenderer` の `pane_emphasis_of` と `PaneEmphasisPainter`）は値を描くだけ。試用で変える 2 つの値は同じ header の `pane_line_dips`（2）と `pane_veil_alpha`（64）の 1 か所。設定の鍵・`:set`・F1 の操作は足さない（`settings.v8` に触れない）。
2. **線。** 操作中の枠の帯（行番号の欄を含む）の上端に `accent` の `pane_line_dips` DIP（`core::pane_line_rect`・物理画素に丸めて最低 1・帯より高くしない）。本文に焦点が在る間だけ引く。焦点の判定は core の `body_holds_focus(BodyFocusFacts{input_line, explorer, command_palette, settings_panel})` の 1 本（どれかが開いている間は偽・`src/core/BodyFocusFacts.hpp`）で、ui の `detail::body_focused` は frame の 4 つの欄を写すだけ。焦点の印を 2 つ出さない。1 枠の窓には引かない。
3. **幕。** 受け身の**本文の**枠の帯（行番号の欄を含む）に `background` を `pane_veil_alpha / 255`（25%）で重ねる。焦点がどこに在っても掛ける。プレビューの枠（ADR 0155）は読むための枠で操作中にならないので掛けない。全面のプレビューと 1 枠の窓には線も幕も描かない（`pane_emphasis` が最初の比較で「何も無し」を返す）。境界の線は幕の外。
4. **色はトークンだけ**（`accent` と `background`・ADR 0008）。新しいトークンは足さない。
5. **描く順。** 受け身の枠の中身（本文・検索の当たり・診断・受け身のキャレット）→ 幕 → 境界（`draw_other_body`・`Direct2DRendererPanes.cpp` へ移した（CNF-014 の 3,000 行）。今までの「境界 → 受け身の枠」から順を入れ替えた。境界は枠の帯の外なので画素は同じ）。線は操作中の枠の中身・起動画面・本文の案内の後（`draw_body_area` の最後）で、現在行の帯やスクロールで隠れない。ミニマップ・エクスプローラー・タブの帯・ステータスバーは枠の帯の外なので重ならない。
6. **格子（ADR 0140）の枠も同じ。** 幕と線は枠の帯の矩形に 1 回ずつ塗るだけで、行の描き方（`draw_line` / `GridRowPainter`）に依らない。`BodyTextLayouts`（ADR 0114）と字形の保持（ADR 0073）には触れず、1 frame に描く回数も変えない（矩形の塗りが 2 つ増えるだけ）。

### 速さ

1 枠の道で足した仕事は、`draw_body_area` の `pane_emphasis_of`（焦点の 4 つの `has_value` と `SplitLayout::none` の比較 1 つ）だけで、幕は `draw_other_body` の 1 枠の早い戻りより後、線は `emphasis.line` の値が在るときだけ呼ぶ。

### 限界（この追補で採らない）

- 濃さと太さの値は試用で決める（hide の返事はまだ）。テーマごとに変える形・設定にする形は採らない。
- 右クリックのメニュー・補完の面・hover の札が開いている間も、線は本文に焦点が在るものとして引く（入力は本文に届くため・設計席の決め 2026-12-10）。Ctrl+P の面と設定の面の間は、操作中の枠のキャレットは描いたまま線だけ消える（`body_caret_hidden` はこの 2 つを見ない・仕様どおりで、hide の試用で見てもらう）。
- 全面のプレビューから戻る途中の frame の見え方は確かめていない（全面の間は描かず、戻った frame から描く）。

強制: 契約 **active**（`tests/unit/PaneEmphasisTests.cpp` の `verify_pane_emphasis_contracts`（scope `--split-resize`・全部の組 48 と線の矩形・焦点を取る面の 16 の組と面の名指し・`BodyFocusFacts` の欄の数を `static_assert` で数え、面を足すと落ちる）・`tests/ui/PaneEmphasisPaintTests.cpp` の `verify_pane_emphasis_paint`（`nib_window_tests --pane-emphasis`・受け身の字と行番号が幕の色へ寄る・線・焦点が面へ移ると線が消える・プレビューの枠と 1 枠は変わらない））。renderer が描く順（決定 5）と、frame の 4 つの欄を `BodyFocusFacts` へ写す `detail::body_focused` の写し（試験の中で `EditorFrame` を組めない）は、本文に焦点が在る側だけ `eng/verify-window.py --split` が窓の絵で守る（**active**・#2386・窓を最前面に出すので設計席が回し、CI の必須 check ではない）: 受け身の枠の中身の後に幕を重ねる順（キャレットから離れた 2 行の受け身の画素がどれも、操作中の枠の同じ画素に background を `pane_veil_alpha` で重ねた色（±1）で、字の在る画素の位置が左右で同じ・`rowsVeiled`）と、本文に焦点が在るときの線（分けた直後・F6・クリックの後に、操作中の枠の帯の上端の `pane_line_dips` の全幅が accent で、もう一方には無い・`verticalLine` `switchedLine` `clickedLine`）。焦点が面へ移ると線が消える側（`body_focused` が偽の写し）と、境の線が幕の外に描かれる順は、窓では守っていない（**planned**）。

## 追補（2026-12-17・#2243）行をまたぐ編集を畳む道でも、もう 1 つの枠は編集の列で写す

2026-12-10 の独立レビュー 2 本（#2231 の m1・#2150 の m3）が同じ根を指した。2 枠で同じ文書を見ているとき、行ごとの編集を 1 つの `Edit` に畳む道（Vim の矩形・Ex の行の命令の `apply_block`）では、もう 1 つの枠のキャレットと先頭行が決定 9 の `offset_after_edit` で畳んだ区間の始まりへ寄り、枠が飛んだ（`u` でもう一度飛ぶ）。整形（#1997 の R1）と `gc` `:retab`（写し方の印の回り道）だけが編集ごとに写していた。

1. **写すのは 2 つの位置だけ。** もう 1 つの枠で写すのはキャレットと先頭行の行頭の 2 つの位置で、写すのは controller の `adjust_other_by` の 1 か所、置くのは `EditorState::with_other_at`（先頭行は写した行頭を編集の後の本文で行番号に戻す）。1 枠ともう 1 つの枠が別の文書を見ているときは入口で戻り、何も読まない。位置の写し方は編集の形で 3 つ:
   - (a) 編集の列（`FormattingPieces`・整形・通常モードの列の編集・Vim の矩形と Ex の行の命令）は core の `offset_after_pieces`。
   - (b) 行の規則の 1 つの編集（`VimLineMarks`・打鍵・`VimReplaceRange`・列を残していない単位の undo と redo）は core の `offset_after_line_edit`。編集の前と後の行の数が同じ（行を 1 行ずつその場で書き換えた形）で位置が消した区間の中（始まりを含む）にあるときだけ、位置の載る行の 1 行だけを改行の索引で引いて読み、消した本文と入れた本文の違う所（頭と尾の同じバイトを除き、コードポイントの境で切る）を 1 つの置き換えとして (a) と同じ規則で写す。ほかは `offset_after_edit`（消す本文の無い挿入の始まりの位置は挿入の後ろ）。最初の形は消した区間の始まりの位置を `offset_after_edit` に渡していたので、`ggVG~` や `gg<C-v>G$A;` で 1 行目の頭に居たもう 1 つの枠が文書の終わりへ飛び、`u` で戻らなかった（乱数の往復で 3 件・2026-12-18 の直し）。
   - (c) 読み直し（`ReloadedBytes`）は `offset_after_edit`。
2. **列の道の規則**（もう 1 つの枠だけ・操作中の枠と (c) の `offset_after_edit` は変えない・1 つの置き換えでの行き先は core の `offset_at_piece` の 1 本で、`offset_after_pieces` と下の 4 の単位の読みが通る）: 置き換えの手前の位置は動かさない。消す本文がある置き換えの始まりの位置は始まりのまま。区間の中の位置は区間の頭からの相対の位置を保ち、入れた本文の長さを越えたら入れた本文の最後の字の頭で止める（どちらも Vim の 1 文字の頭へ寄せ、コードポイントと結合文字の途中に置かない）。後ろの位置は差だけずらす。消す本文の無い挿入の始まりの位置は今までどおり挿入の後ろ。長さの変わらない置き換え（`gU` `g?` `~` `r` と同じ長さの `:s`）は、写して `u` で戻すと元の位置へ戻る（字のバイトの長さが変わらない限り）。2026-12-17 の最初の形（区間の中の位置を区間の端へ寄せる `offset_after_edit` を編集ごとに当てる）は、`:s/foo/FOOO/` の中の位置が `u` で 1 桁ずれ、`gU` の後の `u` で行末へ飛んだ（#2365 のレビュー）。
3. **`apply_block` は整形の道に載せる。** 矩形と Ex の行の命令の列を文書の改行へ直してから `apply_pieces`（通常モードの `apply_edits_per_piece` と共用の 1 本）へ渡す。履歴は今のまま 1 単位 1 `Edit`。`EditLines` の矩形の選択肢（`std::span<const VimBlockEdit>`）は `FormattingPieces` に畳み、写し方の印（`VimBlockMapping`）は外した（`gc` と `:retab` も `apply_block` を通る）。
4. **単位の列は区間と入れた長さだけ。`u` と `Ctrl-r` は本文を写さずに読む。** 単位の列の形（core の `EditTrace`・2026-12-22 に application の `UnitPieces` と `PiecesTop` を core へ移した・#2384）は、編集ごとに「手前の編集の終わりからの隔たり・消した長さ・入れた長さ」の 3 つを可変長の数で詰めた列で、本文の写しは持たない。列は履歴の件が持つ（列の単位の件だけを `TracedUnit`（`HistoryUnit` を基底に持ち `std::shared_ptr<const EditTrace> trace` を足した型・仮想関数なし）で 1 回の `make_shared` で作り、ふつうの件は `HistoryUnit` のまま。見分けは `HistoryUnit` の印の欄の後ろの詰め物に置いた `bool traced` で、件の大きさは変わらない・ADR 0180 の 2026-12-22 の追補）。`EditHistory::undo_trace` `redo_trace` が O(1) で返す。`u` と `Ctrl-r`（`follow_unit`）は列を `each_unit_piece` で始まりの順に読み、本文は履歴の単位の removed と inserted の切れ端（`string_view`）を指す。もう 1 つの枠は 2 つの位置を `unit_offset` で写し、位置より後ろの編集は読まない。マークは下の 6。本文つきの全部の列を作るのは `kept` の単位の窓の先頭（下の 5・整形と通常モードの列の編集）だけ。列を持たせるのは `replace` の 1 か所で、列の道（`FormattingPieces` の `trace` が立つ・`apply_pieces` と `replace_by_pieces`）が頼んだ区間と本文のまま置き換えたときだけ（eol の旗の最後の改行を足し引きしたら持たせない）。前の単位へ畳んだ件（`coalesce` `absorb`・`bridged` が延ばした編集）は列を持たない（列つきで積んでも畳まれたら捨て、列のある件へ打鍵が畳まれたら件ごと列の無い件に替わる）。同じ位置へ別の単位を積み直せば件が違うので、前の列は見えない。矩形の `I` `A` `c` は INSERT の Esc で 1 行目の単位と畳み直すので、はじめから列を持たせない（`fold_block_into_insert` は `trace` の無い `FormattingPieces` で `replace` を呼ぶ）。2026-12-17 の最初の形は、列を controller の脇の表（`FormattedUnit`・文書の退避番号と履歴の位置で引く）に残し、引くたびに区間の外の本文と長さで「同じ単位か」を照合していた（`formatted_unit_fits`・文書の長さに比例）。2026-12-22 に列を件の中へ移し、表と照合を消した（#2384・#2364 の段 1・採用案 `docs/design/2026-12-22-history-unit-edit-list.md` の案 C の段 1）。`:s///c` が 1 か所だけ置いた単位は、畳み直した Edit が置いた単位と同じなら列を引き継ぐ（`kept_question_trace`）。振る舞いは次の 1 形だけ 2026-12-17 より前の答えに戻る: 列のある単位（補完の追加の編集の `absorb`・矩形の `c` `A`）へ INSERT の打鍵が畳まれ、差し引きで元の Edit と同じ形に戻った単位（例: `i` の直後に補完を確定して auto-import の行が増える → `x` → BS → Esc → 2 枠で `u`）は、前の作りは照合が通って列で写していたが、畳んだ件は列を持たないので畳んだ 1 つの `Edit` で写す。打鍵の道で本文を比べ直さないためで、段 2（列をつなぐ）で直す。
5. **操作中の枠の窓の先頭は今までどおり。** 列の単位は `PiecesTop` を持つ。整形と通常モードの列の編集は `kept`（#2269 の先頭を送る読み）、Vim の矩形と Ex の行の命令は `unmoved`（Vim の `mark_adjust` は操作中の窓の `w_topline` を直さない・fixture `ex-global-d-above-the-top-keeps-the-top-line-number` と `ex-global-s-break-above-the-top-keeps-the-top-line-number` が先頭より上で行を消す・足す形を縛る）で、当てるときも `u` `Ctrl-r` でも同じ値を読む。2 つの値は両方要る（2026-12-18 の見直し）: 矩形と Ex の行の命令を `kept` にすると上の 2 つの fixture が落ち（Vim は先頭の行番号を保つ）、整形と通常モードの列の編集を `unmoved` にすると #2269 の「見ている本文を動かさない」が崩れる。単位は当てた道を覚えていないので、`u` `Ctrl-r` のために単位に持たせる。
6. **マーク。** 編集の時は今までどおり行ごと（`marks_block_adjusted`・#1361。改行の無い編集はマークを動かさないので、`marks_block_adjusted` は編集を組まずに飛ばし、マークの全部を編集ごとに写さない・答えは変えない）。`u` `Ctrl-r` は単位の `top` で分ける。`kept`（整形と通常モードの列の編集）は今までどおり列で直し、改行のある編集だけを本文つきの列にして渡す（答えは全部の列と同じ）。`unmoved`（Vim の矩形と Ex の行の命令・`gc` `:retab` を含む）は、改行の無い列ならマークを動かさず（列で直した答えと同じ・`gc` `:retab` の今までの答えと同じ）、改行のある編集を含む列（`:g//d`・`:s` の `\r` など）は、この単位を残す前と同じく畳んだ 1 つの編集で直す（10 万行の `:g//d` の `u` で列を本文つきにすると +25% だったので採らない・2026-12-18）。(b) の 1 行の読み直しはもう 1 つの枠だけで、マークには使わない。

### 費用

1 枠の道で足した仕事は `adjust_other_by` の入口の比較 1 つと、列の道で単位に持たせる列の形（1 編集に数バイト・履歴の件の中の `EditTrace`）。2 枠で同じ文書のときに読むのは 2 つの位置の載る行（(b)）か、位置より手前の列（(a) と単位）だけで、編集ごとの `text_range` の写しは作らない。`u` `Ctrl-r` は単位の列を件から O(1) で引く（2026-12-22・#2384）。下の表は 2026-12-18 の形（列を脇の表に残し、引くたびに区間の外の本文を履歴の単位と比べる照合が文書の長さに比例して足されていた）の実測で、照合を消した後の測り直しは同じ道具で設計席が行う。

実測（2026-12-18・`D:/NeNeNib/temp/2243/probe.cpp` の `cost` を Release で・比べは `D:/NeNeNib/temp/2243/cost.py`・54 万行約 16 MiB の文書・1 回 = 編集 → `u` → `Ctrl-r` を 3 回の 1 回あたり ms・前 = `3bb55d04` と交互に測った中央値 / 最小値・機械はほかのセッションと共用で負荷 74〜85%）:

| 編集 | 枠 | `u` 前 → 今 | `Ctrl-r` 前 → 今 | 編集 前 → 今 | 履歴の増え MB/回 前 → 今 |
| --- | --- | --- | --- | --- | --- |
| `:%s/foo/FOOO/` | 1 | 92.2 / 90.8 → 62.9 / 61.7 | 94.7 / 87.1 → 66.4 / 63.6 | 561.6 / 523.6 → 525.0 / 507.8 | 52.9 → 53.2（+0.6%） |
| `:%s/foo/FOOO/` | 2 | 92.7 / 90.0 → 71.0 / 68.7 | 92.5 / 85.5 → 75.0 / 69.5 | 534.3 / 510.7 → 541.9 / 485.5 | 52.9 → 53.2 |
| `:g/5/d`（約 22 万行を消す）※ | 1 | 54.7 / 52.9 → 56.9 / 56.6 | 62.1 / 61.2 → 62.8 / 62.2 | 197.3 / 181.5 → 186.3 / 184.7 | 38.8 → 38.8 |
| `:g/5/d` ※ | 2 | 55.3 / 53.3 → 57.2 / 56.7 | 63.7 / 62.4 → 64.0 / 61.3 | 190.0 / 182.7 → 193.1 / 187.1 | 38.8 → 38.8 |
| `gg>G` | 1 | 95.0 / 91.5 → 97.0 / 92.7 | 93.8 / 91.0 → 95.3 / 93.0 | 293.4 / 275.2 → 295.9 / 287.7 | 89.7 → 89.7 |
| `gg>G` | 2 | 97.4 / 96.9 → 94.2 / 94.1 | 93.6 / 89.3 → 90.3 / 89.4 | 303.5 / 300.3 → 282.5 / 276.9 | 89.7 → 89.6 |

`:%s` の `u` が前より速いのは、前は畳んだ 1 つの編集でマークを直していた（16 MiB の消した本文と入れた本文の頭と尾を除く写しと行の数え）のを、改行の無い列はマークを動かさないとして読まなくなったため。※ `:g/5/d` は 2026-12-18 午後に `u` `Ctrl-r` の今の本文に効く向きの編集（undone / redone）を写さずに渡す形へ直した後、5 回ずつ測り直した（負荷 11〜13%・ほかの行は午前の負荷 74〜85% の 3〜5 回）。直す前は同じ編集の中身を `follow_unit` がもう一度写しており、`u` が +10〜14% だった。残る +3〜4% は単位の照合（`formatted_unit_fits`・区間の外の本文を履歴の単位と比べる・文書の長さに比例）と列の読みの分で、マークは前と同じ畳んだ 1 つの編集で直している（列を本文つきにすると +25〜29% だった）。照合を O(1) にする案は #2384（2026-12-22 に列を履歴の件の中へ移して照合を消した・上の 4）。#2365 のレビューの時点（`4f3c24d0`）は 2 枠の `u` が 75 → 250 ms、1 枠の履歴が +28% だった。


### 限界（この追補で採らない）

- 改行の数が変わる 1 つの編集（`J` `gJ`・`VimReplaceRange` の行をまたぐ置き換え・行をまたぐ貼り付け）と、列を残していない単位で改行の数が変わる物（`.` と `@` の再生が畳んだ単位など）の undo と redo は、今までどおり畳んだ 1 つの `Edit` で写す。履歴の 1 単位が編集の列を持てる作り（#2242 の複数のキャレット・#2186 の遠くへの移動と同じ根）は別の段で設計する（#2364）。
- `:g/{pat}/m0` などの行の並べ替え（`marks_relined`）でも、もう 1 つの枠は (a) の列で写すので、動いた行の上のキャレットは行に付いて行かない（行の中身ではなく位置で写す・決定 9 の規則のまま）。
- 長さの変わる置き換えの往復では、桁は行の中の相対の位置で写すので、入れた本文より後ろの桁は `u` で元の桁へ戻らないことがある（行は戻る）。

強制: 契約 **active**（`tests/unit/BlockPanesTests.cpp` の `verify_block_panes_scope`（scope `--block-panes`・`:s` の前・始まり・中・後・`:g//d`・`:s` の `\r`・`gU`・編集の始まりに居る枠の `VG~`・矩形の `>` `<` `I` `A` `d` `c` `r`・行の `>`・CRLF の文書 × 編集の後と `u` と `Ctrl-r` の後・`offset_after_pieces` と `offset_after_line_edit` の純関数・固定の種の乱数の 200 回の往復（行の数を変えない編集 → `u` → `Ctrl-r` → `u`・長さの変わらない物は桁まで、変わる物は行まで一致・2026-12-18 の probe で 2000 回: 行のずれ 0・長さの変わらない物の桁のずれ 0・長さの変わる物の桁のずれ 103））と、`tests/unit/CommentTests.cpp`・`tests/unit/RetabTests.cpp` の 2 枠の契約、上の 2 つの fixture）。

## 追補（2026-12-25・#2219）`Ctrl-w` の待ちの間は、続く Ctrl の鍵を操作の表より先に engine へ送る

2026-12-08 の追補の 6 では、窓から届く Ctrl 付きの別名は `Ctrl-o` `Ctrl-x` だけだった。`Ctrl-w` の後の Ctrl+S は保存が走って待ちが残り、Ctrl+C はコピーが先に取った。

1. **送るのは待ちの間だけ。** Vim の NORMAL / VISUAL が `Ctrl-w` の次の鍵を待っている間に限り、Ctrl と一緒に押した A〜Z を全部 engine へ送る。待ちの無いときの Ctrl+S・C・N・H・J などは今までのまま（NORMAL でいつも送る形は採らない・ファイルの保存などの鍵の意味が変わる）。
2. **待ちの間は操作の表（保存・コピー・新しいタブ）・タブの鍵より engine が先。** `Ctrl-w Ctrl-s` は上下に分け、`Ctrl-w Ctrl-h` `Ctrl-j` `Ctrl-k` `Ctrl-l` は枠を移り、`Ctrl-w Ctrl-n` は `:new`、`Ctrl-w Ctrl-q` は枠を閉じる。窓の命令でない鍵（`Ctrl-t` `Ctrl-p` など）は engine が断って待ちが消える（新しいタブや一覧は開かない）。
3. **`Ctrl-w Ctrl-c` は待ちを取り消すだけ。** 枠を閉じず、コピーもしない。本物の Vim で打った `Ctrl-C` は割り込みで、命令にならない（`:normal!` や `feedkeys` で流した `Ctrl-C` は `Ctrl-w c` と同じく窓を閉じるが、打鍵では届かない）。
4. **待っているかは application が答える。** `EditorController::vim_window_waits()` の 1 か所（engine の待ち `VimPrefix::window_command`・`<C-w>` で始まる `map` の左辺の途中で積んだ `Ctrl-w`。INSERT・入力行・エクスプローラーに焦点がある間は偽）。ui はこれを読み、鍵の写しは `VimSpecialKeys.hpp` の `vim_window_wait_key` の 1 本。

限界: Shift か Alt を組んだ鍵（Ctrl+Shift+S など）と、文字でない鍵（Ctrl+Tab・Ctrl+F4）は、待ちの間も今までの操作のまま。録画した `Ctrl-w Ctrl-h` は再生で枠を移らない（レジスタの 0x08 は `<BS>` として読み戻り、`Ctrl-w <BS>` は窓の命令でないので断られる。本物の Vim 9.1 では `Ctrl-w <BS>` も左の枠へ移る・実測。特別な鍵の表の契約を変える話なので、この追補では変えない）。

強制: 契約 **active**（`tests/unit/VimWindowTests.cpp` の `verify_window_waits` `verify_window_control_keys`・`tests/ui/VimSpecialKeyTests.cpp` の `verify_window_wait_keys`）。窓のメッセージから届く道（`press_key` の順）は試験で縛っていない。

## 追補（2026-12-29・#2535・D199）枠が 1 つのときの `:close` と `Ctrl-w c` は Vim に合わせる

2026-12-08 の追補の 3 の「1 枠では何もしない（Vim の E444 は出さない）」を、施主決定 D199 で置き換える。候補から `close` を選んでも無言なのが目に付いた。

本物の Vim 9.1 の実測（`-u NONE -i NONE -N -n -es`・`set hidden`・道具 `D:/NeNeNib/temp/2535-close/probe.py`。後ろのキーが流れるかは、`silent!` を付けない oracle の viewport の形で測った・`m.py`）:

| 枠 1 つで | タブ 1 つ | タブ 2 つ以上 |
|---|---|---|
| `:close` `:close!` `Ctrl-w c` | `E444: Cannot close last window`。`:normal!` と `@a` の後ろのキーは流れない | そのタブを閉じて右隣（無ければ左隣）へ。未保存でも `hidden` なので黙って閉じる |
| `:2close` | `E16: Invalid range` | 同じ |
| `:resize 10` `:resize` `:vertical resize 10` | 知らせなし（`:resize` は窓の高さだけが変わる）。後ろのキーは流れる | 同じ |

1. **タブが 2 つ以上なら、そのタブを閉じる。** controller の `close_operated_pane_or_tab` が `run_tab_request` の `ExTabVerb::close` を呼ぶ。`:tabclose` と同じ `close_request` の 1 本で、窓の `close_tab` が閉じる（隣のタブ・`reach_tab`・再生の中の打ち切りも同じ）。
2. **最後のタブの最後の枠は `E444: Cannot close last window` で断る。** ほかの断りの Ex と同じ `reject` で、鐘が鳴り、再生を打ち切り、待っているオペレータを捨てる。窓は閉じない（`:q` と `:tabclose` は閉じる・D22）。Vim の報せなので訳さない。
3. **Vim と違う所**: 未保存のタブは黙って隠さず、`:tabclose` と同じ「保存しますか」を聞く（`!` でも聞く・Nib には帯に出ない文書が無い）。再生の中の `:close` は、タブを閉じる頼みを残して後ろのキーを捨てる（ADR 0022 の #1569 の追補 2 と同じ限界）。`:2close` などの範囲は今までどおり受けない。
4. **全面のプレビューの間の `:close` は全面を抜けるだけ。** ADR 0155 の追補 33（全面の間の `:q`・`:only`・「枠を閉じる」）と同じ。タブも隠した枠も閉じない。横のプレビューと並ぶ間は、今までどおりプレビューだけを閉じる。
5. **1 枠の `:resize` `:vertical resize` は黙ったまま。** Vim も知らせない。Nib の 1 枠は窓いっぱいなので、大きさは変えない。
6. **`Ctrl-w c` は `:close` と同じ動き（設計席の裁定・2026-12-30）。** 本物の Vim の `Ctrl-w c` は 1 枠で `:close` と同じ（E444・後ろのキーは流れない・タブが 2 つ以上ならタブを閉じる）と実測したので、同じ `close_operated_pane_or_tab` を通す。engine は `ZZ` と同じく失敗の歩に効果を添えて返し、controller が断らず閉じられたときだけ成功に読み替える（2 枠を閉じた後のキーは今までどおり流れる）。`Ctrl-w c` は VISUAL も抜ける（Vim の実測・1 枠でも 2 枠でも）。
7. **`Ctrl-w q` `Ctrl-w Ctrl-q` は変えない。** 1 枠では何もしない（`VimWindowCommand::quit` に分けた）。本物の Vim では `:q` と同じで、最後の枠なら終わる。

強制: 契約 **active**（`tests/unit/TabExTests.cpp` の `verify_close_one_pane` `verify_close_last_window` `verify_window_close_key` `verify_window_close_key_last`・`tests/unit/VimMacroTests.cpp` の `ex_replay_cases` `window_request_cases`・`tests/unit/PreviewFullTests.cpp` の `verify_quit_leaves_full`・fixture `ex-close-*` `ctrl-w-c-*` `ex-resize-one-window-is-silent` `ex-vertical-resize-one-window-is-silent`）。
