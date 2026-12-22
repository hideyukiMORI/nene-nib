# ADR 0132 — 起動の最初の frame は WARP で覆いの子窓に描き、本物の device が出来たら本窓に差し替える

- 状態: 提案（設計席 2026-10-15。実装と性能の受理は #485 で）
- 日付: 2026-10-15
- Issue: #485
- 規則: ARC-001 / ARC-003 / ARC-007 / ARC-012、CPP-002 / CPP-009 / CPP-013 / CPP-017、QLT-010 / QLT-013 / QLT-014、ADR 0004 / 0007 / 0013 / 0062 / 0131

## 文脈

ADR 0131 の後も起動の最初の frame は約 178 ms で、そのうち約 150 ms は NVIDIA の `D3D11CreateDevice`（ドライバの初期化）を待つ時間。16 MiB を開くのも同じ約 174 ms。ADR 0013 は「WARP を既定にする」を描画がソフトウェアになる理由で却下し、「段階的に描く」を描画の経路が 2 本になる理由で却下した。

実験ブランチ `experiment/warp-first-frame`（2026-10-15）の実測:

- WARP の device は約 9 ms で作れる（HARDWARE は約 150 ms・2 回目は 1.4 ms）。HARDWARE の生成中に始めた WARP の生成はその終わりまで待たされる（python で再現: 単独 9.7 ms、HARDWARE の 20 ms 後に始めると 137〜142 ms）。WARP を先に始めれば 9 ms で終わり、HARDWARE はほぼ遅れない。
- 最初の frame を WARP で出し、HARDWARE が出来た時点（約 170 ms）で差し替えると startup-first-frame 177.65 → 40.6 ms、open-large-file-16mib 174.2 → 52.1 ms。
- 本窓の HWND に WARP の swap chain を一度でも結ぶと、差し替えた後も単打が 0.63 → 1.25 ms に悪化したまま残る（frame の内訳: Present +0.47 ms・D2D の描画 +0.14 ms、controller と latency の待ちは同じ）。作り直し（device lost と同じ形）だけを強制しても 0.627 ms で無害。process の中に WARP の物は残っていないので、HWND に最初に結んだ swap chain がソフトウェアの adapter だったことを DWM / DXGI 側が覚えている形と見る。
- WARP の frame を「本窓の client を覆う子窓」に出し、本窓には HARDWARE だけを結ぶと、単打 0.638 ms（ADR 0131 と同じ）のまま、起動 41.3 ms・open 53.9 ms。差し替え後の絵は本窓だけで出したものと 0 画素差。WARP の絵と HARDWARE の絵は 768×438 のうち 286 画素（字の縁）が違い、目では見えない。

## 決定

1. **箱 `DeviceWarmup` は 2 段で渡す。** worker の仕事 `make()` は、まず WARP の device を作って event A を立て、次に HARDWARE の device（失敗なら 2 つ目の WARP）と DXGI factory を作って event B を立てる。`take_provisional()` は A を待って WARP を 1 回だけ渡し、`take()` は B を待って本物を 1 回だけ渡す（どちらも 2 回目は空）。stop が立っていればどちらも作らず event だけ立てる。WARP を先に作るのは、HARDWARE の生成中に始めた WARP が待たされるため。`ready()` は B を timeout 0 で見る（待たない）。
2. **最初の renderer は WARP で、本窓の client を覆う子窓に結ぶ。** `EditorWindow::start_rendering()` は、箱が B をまだ立てていなければ（`ready()` が偽）、子窓 `CoverWindow`（`WS_CHILD | WS_VISIBLE`・`WS_EX_NOREDIRECTIONBITMAP | WS_EX_TRANSPARENT`・独自の class・`WM_NCHITTEST` は `HTTRANSPARENT`・`WM_PAINT` は `ValidateRect` だけ・本窓の client と同じ大きさ）を作り、`take_provisional()` の WARP で swap chain・DirectComposition の target・D2D の context を**子窓の HWND** に作って、最初の frame をそこへ出す。本窓の HWND に WARP の swap chain や DComp の target を結ばない（上の実測の理由）。B が立っていれば（device lost の作り直し・遅い起動）、今日どおり本窓に本物で作る。
3. **差し替えは、本窓に本物の renderer を作って同じ frame を Present・Commit してから、子窓を壊す。** `EditorWindow::adopt_device()` は、renderer が provisional のときだけ、`take()` の device で本窓に ADR 0131 の経路どおり renderer を作り（swap chain → DComp → D2D → text formats）、`draw_frame()` で同じ frame を出し、DirectComposition の `WaitForCommitCompletion` を待ち、さらに `DwmFlush` で DWM の次の合成を待ってから（Commit が DWM に取り込まれてから子窓を消す。子窓が消えた後に 1 vsync だけ Mica が見える余地を塞ぐ）、WARP の renderer を解放して子窓を `DestroyWindow` する。待つのはこの 1 か所だけで、renderer の口 `wait_for_commit` を通す。本窓に renderer を作れなければ、device lost の 2 度目と同じく終了へ（`abandon`・ADR 0007）。節目 `device_adopted` を足し、起動の正典順（`STARTUP_MILESTONES`）には入れない（`input_received` と同じく区間の外）。`device_created` は UI が最初の device（WARP）を手にした位置のまま。
   箱に WARP が無いとき（`take_provisional` が空）や子窓が作れないときは、今日どおり本窓に本物で作り、描けた後に子窓を外す。
4. **合図は `pump_messages` が event B を待つ。** `src/app/Main.cpp` の `pump_messages` は、窓の renderer が provisional の間だけ `MsgWaitForMultipleObjectsEx`（event B と `QS_ALLINPUT`）で待ち、B が立てば `window.adopt_device()` を呼んでから届いていたメッセージを `PeekMessageW` で処理する。provisional でなくなれば今日の `GetMessageW` のループに戻り、二度と入らない。`MsgWaitForMultipleObjectsEx` が失敗したときも `adopt_device` を呼び、必ず仮を抜ける（`take()` が B を待つ・作れなければ終了へ）。スレッド・タイマー・窓メッセージの番号を足さない。
5. **子窓は差し替えの前の `WM_SIZE` と DPI の変更に追う。** `WM_SIZE` は子窓を client と同じ大きさに動かしてから renderer の `resize`、DPI は renderer の `set_dpi` を今日どおり呼ぶ。鍵は本窓に届く（焦点は本窓。子窓を作った直後に `SetFocus(本窓)` を戻す）。マウスは `HTTRANSPARENT` と `WS_EX_TRANSPARENT` で本窓へ落ちる（ADR 0013 の決定 5 のとおり本文のクリックは最初の frame の後に効く）。
6. **device lost の作り直しは古い renderer を先に解放する。** `present()` の device lost の経路は `renderer_.reset()` してから `start_rendering()`（同じ HWND に DComp の target を 2 つ作らない）。箱は空なので今日どおり自分で作る（ADR 0131 の決定 3）。
7. **差し替えの前に窓が閉じたとき・stop のとき。** 通常の閉じ方（`close_window` の `DestroyWindow`）では子窓の HWND が本窓と一緒に先に壊れ、仮の renderer はその後に `EditorWindow` のデストラクタが解放する（`abandon` とデストラクタは renderer を先に解放する）。stop は worker が壊れるとき、つまり `pump_messages` を出た後にしか立たないので、差し替えの途中で `take()` が空になるのは worker が device を作れなかったときだけで、そのときは `Direct2DRenderer::create` が UI スレッドで自分で作って本窓へ移る（ADR 0131 の決定 3）。
8. **受理は正式ゲート 8 本と施主の試用。** startup-first-frame と open-large-file-16mib が縮み、`key-to-frame-single` を含むほかに悪化が無いこと。基準値は変えない（縮んだ分は余裕のまま）。試用では差し替えの瞬間（起動の約 170 ms 後）に絵が揺れないことを見る。

## 却下した選択肢

- 本窓に WARP を結び、本物が出来たら swap chain だけ差し替える（変種 B）／renderer ごと作り直す（変種 A）: どちらも動くが、差し替え後の単打が 1.25 ms に悪化したまま残る（上の実測）。
- WARP を UI スレッドで窓の前に作る: 動くが、窓が見えるまでが約 2 ms 遅れる（31.9 → 34.0）。worker で WARP → HARDWARE の順に作れば UI は待たない。
- WARP を既定にする: ADR 0013 のとおり描画がソフトウェアになる。本決定は最初の 1 frame だけ。
- 差し替えを `WM_PAINT` や次の鍵まで遅らせる: 使う人が触るまで WARP のまま（単打は WARP でも 1 ms 台だが GPU を使わない）。event を待つ pump なら約 170 ms で切り替わる。
- 子窓でなく別の top-level の窓に出す: Z 順・活性化・タスクバーに影響する。子窓は本窓の client の中だけ。

## 検証

- 窓なしの契約: 箱の 2 段（WARP の device・stop・2 回目は空）を `nib_window_tests --device-warmup` に足す。`--background-work` と `verify_quiet_paths` の port の回数は変わらない。
- 窓ありの契約は `nib_window_tests` ではなく `eng/verify-window.py` に置く（`nib_window_tests` は ADR 0077 のとおり窓を作らない）。first-paint の節は起動の順（`device_created` → `frame_presented` → `device_adopted`）・差し替えがあったこと・子窓が消えたことを確かめ、最初の frame の後から子窓が消えた後まで中央の画素を 10 ms ごとに読んで、本文の背景色でも Mica の面でもない「空の面」が 1 標本でも出たら落とす。`--keys` は子窓が消えてから鍵を送ることを確かめる。
- この窓ありの契約は `eng/check.ps1` と CI には入らない。窓を最前面に出すので、施主の了承のもとで手で回す。
- symbols（core / application は不変）・conformance・format。
- 速さ: 正式ゲート 8 本（`key-to-frame-single` が ADR 0131 と同等であること）。差し替え後の PNG が #481 の本窓だけの絵と 0 画素差であること。

## 限界

最初の frame は WARP の絵で、HARDWARE の絵と字の縁が数百画素ぶん違う。差し替えの瞬間に目で見える差は実測で無いが、試用で確かめる。
差し替えまでの約 170 ms の間の鍵は WARP で描く（単打は約 1 ms）。子窓は差し替えまでしか無く、通常の経路（resize・DPI・device lost・終了）は差し替え後は今日のまま。
GPU が無い環境では 2 つ目の WARP を本窓に結ぶので、今日と同じソフトウェア描画になる（最初の frame だけ子窓に出る）。
`WaitForCommitCompletion` だけでは、差し替えの標本（10 ms ごと）で子窓が消えた直後の 1 標本に Mica の地（32,32,32）が出た（2026-10-15・3560e5e）。本窓の最初の frame が合成される前に子窓が消えていたので、`DwmFlush` を足した。
`key-to-frame-single` が本物の device で測れているのは、`eng/measure-speed.py` の待ち（1.1 s）が差し替え（約 170 ms）より長いから。待ちを縮めるときは、打鍵が差し替えの後であることを条件に足す。
HWND に最初に結んだ swap chain の種類が後の Present の経路を決める、という DWM / DXGI 側の挙動は実測に基づく推定で、文書の根拠は無い。

## 追補 2026-12-19（#2370 の 1 本目）: 画面の文字の書式は仮の renderer から本物へ渡す

決定 3 の差し替えで、本物の renderer は DirectWrite の factory と起動で作る 24 の書式を仮の renderer と同じ値でもう 1 回作っていた（区間 `text_formats_created`・約 2.2 ms・UI のスレッド）。

1. **書式は 1 つの箱 `TextFormatBox`（`src/ui/win32/TextFormatBox.hpp`）に入れる。** factory・24 の書式と、作ったときの鍵（DPI・表示言語・本文の字体の大きさと名前）と、作り終えたかの印 `whole` を持つ。書式を作る関数（`create_text_formats` ほか）は今のまま renderer にあり、箱に書く。面を開いたときに作る書式（イージーモーションの印・設定の面・リンクの札・補完の説明）は箱の外のまま。
2. **渡すのは本物の device の採用（`adopt_device`）の 1 か所だけ。** 窓は `RendererSources::handed` に仮の renderer の箱を入れ、受け手の `initialize` は `handed_text_formats`（判定の 1 か所）が値を返せば書式を作らずにその箱を使う。値を返すのは、箱が作り終えていて（`whole`）、DPI と表示言語が今の窓と同じときだけ。違えば今日どおり作る。本文の字体は箱が持ったまま渡り、最初の `render` の `set_font` が frame の設定と比べて違えば本文の書式を作り直す（今日の仮の renderer と同じ道）。
3. **箱は複製で渡し、同じ書式を共有する。** 仮の renderer は子窓に結んだまま `retire_cover` まで残る（ADR 0133 の 2026-12-15 の追補）ので、書式を持ち去らない。書式は作った後に変えない（描く間の寄せは layout に掛ける）ので共有して壊れない。渡した書式は同じポインタのままなので、ステータスの枠（ADR 0070）の鍵の書式の同一性は保たれ、受け手の保持は空から始まる（今日と同じ）。
4. **device lost の作り直し（`recover`）では渡さない。** DirectWrite の書式は device に依らない資源だが、`recover` は文字組みの失敗（ADR 0133 の 2026-10-18 の追補の `unavailable`）でも通るので、factory と書式も作り直す方が直る見込みがある。古い renderer を先に解放してから作る順（決定 6）は変えない。起動の最初の renderer（仮・本物）も渡さない。
5. **節目は変えない。** 受け手も `context_created` の後に `text_formats_created` を打つ。渡したときはこの区間が書式を作らない分だけ縮む。判定の表は `nib_window_tests --text-formats`（同じポインタが渡る・DPI・表示言語・作りかけの箱は渡さない・本文の字体は箱と一緒に渡る）。

限界: 渡したことを窓の試験で直に見る道は無い（`nib_window_tests` は窓を作らない・ADR 0077）。速さの効きは `measure-speed.py --pair` で設計席が測る（#2370 の受け入れ条件）。

## 追補 2026-12-22（#2370 の 2 本目）: 普通の最初の frame に出ない面の書式は、その面を最初に描く frame で作る

1 本目の後も、起動の書式のうち 11 は普通の最初の frame に出ない面の物だった（洗い出しは `docs/design/2026-12-18-before-first-frame.md` の §2.5 の E9〜E14）。D172（見えるまでより打てるまで）に従って、これを起動から外す。

1. **面の群は閉じた `PanelFormat` の 5 つ（`src/ui/win32/PanelFormat.hpp`）。** 書式は今のまま箱 `TextFormatBox` に入り、群ごとに作るか捨てる。

   | 群 | 書式 | 数 | その面を描く frame（`panels_drawn` の 1 か所） |
   | --- | --- | --- | --- |
   | `project_search` | `hit_line` `hit_place` `palette_progress` | 3 | Ctrl+P の面が全文検索（`project` か `hit_rows`） |
   | `preview` | `preview_line` `preview_number` `preview_name` `preview_note` | 4 | Ctrl+P の面の置き方が `off` でない |
   | `tips` | `tab_tip`（タブ・hover・引数の情報の札） | 1 | `tab_tip`・`hover`・`signature` のどれか |
   | `zen` | `zen_line` | 1 | Zen |
   | `tree` | `explorer_strong` | 1 | エクスプローラーの面 |

   起動で作るまま残す物: 帯・ステータス・`:` の行の 6 つ、案内の 4 つ（空の無題の文書の案内とステータスの案内は最初の frame に出得る）、エクスプローラーの細字 `explorer`（起動画面の行が共用する）、本文の脇の 3 つ（行番号・鍵・起動画面の題）。設計文書の数え 11（E9 の 2・E10 の 3・E13 の 4・E14 の 1・Zen の 1）との差 1 は細字の `explorer` で、起動画面の行が共用し最初の frame に出得るので、迷う物として起動の側に倒した。起動の `make_format` は 24 から 14 になる（10 を遅らせる）。
2. **作るのは箱の口 `panel_formats_ready`（`src/ui/win32/PanelTextFormats.cpp`）の 1 か所。** `render` が `set_language`・`set_font` の後、frame の待ちと `BeginDraw` の前に呼ぶ。描く側の関数は書式を作らない。作れなかった群は捨てて偽を返し、`render` は `RenderFailure::directwrite` を返す。失敗は今の描画の失敗の道（application の `render_step` → `recover()` 1 回 → `abandon()`・ADR 0133）に乗り、新しい失敗の道を作らない。
3. **捨てる道は今と同じ 2 つ。** `create_text_formats`（DPI・表示言語・`recover` で作り直す renderer の最初）は、書式を借りる保持を全部（ステータスの枠・Ctrl+P の行・プレビュー欄・札 3 つ・木・起動画面ほか・`forget_text_formats`）消した後に 5 群を全部捨てる。`create_body_formats`（本文の字体が変わった）は、Ctrl+P の行の保持 `palette_layouts_` とプレビュー欄の保持 `preview_layouts_`（ほかに帯・起動画面・右クリック・補完の保持）を消した後に、本文の字体で作る `project_search` と `preview` の 2 群だけを捨てる（札・Zen・木の書式は本文の字体に依らないので残し、その保持も消さない）。どちらも ADR 0070 の「保持を先に消す」順。捨てた群は、次にその面を描く frame で今の鍵で作り直す。本物の device の採用で渡す箱（1 本目の決定 2）は、仮の renderer が作った面の書式もそのまま運ぶ（普通は空）。
4. **節目。** 群を作るたびに `panel_formats_started` と群の節目（`project_search_formats_created`・`preview_formats_created`・`tip_formats_created`・`zen_formats_created`・`tree_formats_created`）を 1 組打つ。間の区間が 1 面の書式を作った時間で、作ってあれば何も打たない（面ごとに 1 回・作り直しの後はまた 1 回）。起動の正典順と単打の段（`frame_built` → `frame_drawn`）は名前で読むので変わらない（面を初めて開く frame では、作った時間が `frame_built` → `frame_drawn` の区間に入る）。`text_formats_created` は残り、起動ではこの区間が 10 の書式の分だけ縮む。
5. **試験。** `nib_window_tests --text-formats` が箱の口を本物の DirectWrite で縛る（描く面の群だけを作る・2 回目の frame は作らず何も打たず同じポインタ・144 DPI の大きさ・捨てた群は作り直して 1 組打つ・捨てる 1 本が群の全部の書式に届く・作れない箱は群を持たず開始の節目だけ・入口の守り）。節目の名前と重複は `nib_tests` の `verify_milestone`。
6. **描く側の入口の守り。** 遅らせた書式を使う入口（`draw_project_hit`・`draw_palette_progress`・`draw_preview_pane`・`draw_tab_tip`・`draw_hover_tip`・`draw_signature_tip`・`draw_zen_line` の 2 か所・`draw_explorer`）は `panel_formats_drawable` の 1 本を通し、群を作っていなければ描かずに返す。当たった回数は箱の `missed_panels` に数える（0 のままが正しい・`panels_drawn` と入口の条件が組になっている印）。描く途中で書式を作る道は足さない。

限界: `panels_drawn`（frame からどの面を描くかの判定）は窓の試験で直に縛っていない（frame を作る道は `nib_window_tests` に無い）。描く側の入口の条件と同じ値を読む形にしてある。面を初めて開く frame が何 ms 遅くなるかと起動の効きは測っていない（設計席が `measure-speed.py --pair` と区間の印で測る・#2370 の受け入れ条件）。
