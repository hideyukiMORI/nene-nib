# ADR 0013 — 起動は窓を先に見せてから D3D の device を作り、「窓が見えるまで」を第 2 の起動の値として基準値に載せる

- 状態: 受理
- 日付: 2026-09-17
- Issue: #24
- 影響する規則: ARC-004 / ARC-007 / ARC-011 / CPP-002 / CPP-017 / QLT-013 / QLT-014

## 文脈

Issue #19 で起動の内訳を測った: 実機（RTX 3090 / 120 DPI・Release）の起動 184 ms のうち **`D3D11CreateDevice(D3D_DRIVER_TYPE_HARDWARE)` が 159.6 ms（87%）**。CI（WARP）は同じ区間が 3.6 ms。
Issue #24 の段 1 で呼び方を変える 4 実験を測った（`docs/quality/speed-reference.md`「`D3D11CreateDevice` の実験」）: 機能レベルの限定 +2.8 ms・adapter の明示 +5.6 ms・`SINGLETHREADED` -0.8 ms・連続 2 回目 +0.5 ms。
どれも対照の 5 回の幅の中で、**30 ms 以上縮む実験は無い**。WARP を強制すると 9.5 ms になるので、159 ms はまるごと NVIDIA のユーザーモードドライバ（`nvwgf2umx.dll` 86 MiB ほか）の初期化であり、
連続 2 回でも動かないので OS のファイルキャッシュも効かない＝**プロセスごとに毎回払う固定費**。呼び方を変える道は閉じている。

いまの `EditorWindow::initialize` は 窓の生成 → Mica → **device / swap chain / DirectComposition / D2D / DirectWrite → 最初の `Present`** → `ShowWindow` の順で、利用者は 184 ms のあいだ何も見ない。
施主の優先順位は速さが 1 番で、「起動が速い」と利用者が感じるのは窓が出るまでの時間である。

## 決定

**`ShowWindow` を device の生成より前に出す。Mica の背景だけの窓が約 25 ms で見え、本文の最初のフレームは device ができてから（約 185 ms）描く。
`startup-first-frame`（プロセス生成 → 最初の `frame_presented`）の定義と基準値は変えず、`window_shown` の節目を足して「プロセス生成 → 窓が見えるまで」を第 5 のベンチ `startup-window-shown` として基準値に載せる。**

1. **順番**: `RegisterClassExW` → `CreateWindowExW` → `place_at_screen_centre` → `apply_backdrop`（ダーク・Mica）→ **`ShowWindow(SW_SHOW)` → `timing_.mark(window_shown)`** → `start_rendering`（device → swap chain → DirectComposition → D2D → DirectWrite → 最初の `draw_frame`）→ `update_title` → `announce`。
   `WS_EX_NOREDIRECTIONBITMAP` の窓は再描画面を持たず、DirectComposition の内容が来るまでクライアント領域は DWM の Mica の背景だけが見える（実機で確かめる。**黒や白が見えるなら、この決定は却下して案 C（受け入れる）に戻す**。判定は下の「強制」）
2. **`core::Milestone` に `window_shown`** を足す（起動の正典順で `backdrop_applied` の次・`device_created` の前）。`eng/measure-speed.py` の `STARTUP_MILESTONES` と `NibTests.cpp` の表に同じ綴りで足す。閉じた enum なので写し先が増えたらコンパイルが落ちる（CPP-002）
3. **第 5 のベンチ `startup-window-shown`**: プロセス生成 → 最初の `window_shown`（`processCreationToOriginMs` ＋ `window_shown` の `qpcMicroseconds`）。`BENCHES` に足し、`compare` が既存と同じ許容（25%・下限 2 ms）で見る。**基準値は施主の実機の 1 回目の値を `--adopt --bench startup-window-shown` で足す。** 既存 4 本の中央値は動かさない（`--adopt` に `--bench <name>` を足して 1 本だけ書けるようにする。全部を書き直す既存の `--adopt` はそのまま）
4. **`startup-first-frame` は変えない**（定義も基準値も）。順番を変えた結果として最初の `Present` が遅くなれば、既存の許容 25% で落ちる。これがこの決定の安全弁。速くなれば記録だけして基準値は次の ADR で
5. **renderer が無い間の窓の振る舞い**: `WM_PAINT` は `ValidateRect` して何も描かない（`present` は `renderer_ == nullptr` で返る・既存）。`WM_SIZE` は既存の門で返る。**本文のクリック（`column_at`）は renderer が無ければ捨てる**（門を足す）。鍵は意図として controller に入り、最初のフレームで描かれる。`announce`（開けなかった理由の 1 行）は最初のフレームの後（既存）
6. **見えるまでの絵**: Mica（ダークなら茄子色に透ける）の面だけ。タイトルバーのタブ・本文・ステータスバーは最初のフレームで一度に出る。段階的に描かない（中途半端な絵を 160 ms 見せるより、背景 → 完成の 2 段のほうが静か）。ライトでは Mica の明るい面

## 強制

- QLT-014: `startup-window-shown` を施主の実機の基準値との比較でゲートが落とす — **active**（施主の実機。CI は記録だけ・既存と同じ）。`startup-first-frame` の許容を守ることが「順番を変えても最初のフレームが遅くならない」の機械強制
- QLT-013: 実機で「窓が見えてから本文が出るまで」のクライアント領域が黒や白でなく Mica の面であることを `eng/verify-window.py` の節（起動直後の画素の列を取り、`window_shown` と `frame_presented` の間の画素が背景トークンの色と 1 段の差に収まる）で記録する。取れなければ `docs/quality/gate-proofs.md` 5-h に手動確認 — **active**（記録の場所として）
- CPP-002: `Milestone` の `switch`・`STARTUP_MILESTONES`・テストの表 — **active**（既存）
- **却下の条件**（この ADR を「却下 → 案 C」に書き換える）: 窓が見えてから最初のフレームまでのクライアント領域が黒か白、または `startup-first-frame` が許容を越える

## 結果

得られるもの: 窓が約 25 ms で見える（体感の起動）。159 ms のドライバ初期化はそのまま払うが、利用者はそれを「窓が出た後の本文の遅れ」として見る。`startup-window-shown` が基準値に載り、窓の生成より前に重い処理を足す退行をゲートが落とす。
失うもの: 「起動 → 最初の描画」の値そのものは縮まない。窓が出てから本文が出るまでの 160 ms の Mica だけの面を利用者が見る。速さの基準値の鍵が 5 つになる（ADR 0011 の決定 3 の「4 つ」を更新）。
実測（2026-09-17・施主の実機・Release。`docs/quality/speed-reference.md`「窓を先に見せる」）: `startup-window-shown` は 5 回で 32.2〜38.0 ms・中央値 34.9 ms（忙しい機械の回。静かな回は 30.3〜32.5 ms）。基準値はこの 1 回目の値を採った（緩い側）。`startup-first-frame` は静かな回で 195.9〜201.6 ms（基準 191.5 ms・許容内）で、増分は `ShowWindow` の 15〜20 ms がゲートの区間に入ったぶん。窓が見えてから最初のフレームまでのクライアント中央の画素は 13 点すべて DWM のダーク Mica の面 (32,32,32) で、黒・白は無し（`eng/verify-window.py` の `verify_first_paint`）。却下の条件には当たらなかった。
正直に: この決定で速くなるのは体感だけで、`startup-first-frame` の数字は 5〜10 ms 遅くなった（許容内。基準値は変えない）。DWM が Mica を描くまでの時間（DWM 側の合成の遅れ）は `window_shown`（`ShowWindow` が返った直後）には入らず、本当に画素が光る時刻は測らない（ADR 0011 の決定 8 と同じ立場）。device の生成を worker に出して窓の生成やファイルの読み込みと重ねる案 B は、重ねられるのが最大 60 ms 程度で 159 ms は消えず、ADR 0004 の枠（worker はポートの実装）に device を置く形が要るので、この ADR では採らない（16 MiB の読み込みが重くなったら再検討）。

## 却下した選択肢

| 選択肢 | 却下の理由 |
| --- | --- |
| `D3D11CreateDevice` の呼び方を変える（機能レベル・adapter・`SINGLETHREADED`） | Issue #24 段 1 で 4 実験とも ±6 ms（`speed-reference.md`）。費用はドライバの初期化そのもの |
| 案 B: device の生成を adapters の worker に出して窓・ファイル読み込みと重ねる | 重ねられるのは 25〜60 ms で 159 ms は消えない。renderer（ui/win32）が worker の作った device を受け取るポートが要り、ADR 0004 の「worker はポートの実装」に device という OS の資源を載せる形になる。得るものに対して形が重い |
| 案 C: 受け入れる（ドライバの固定費として記録し、起動は体感で勝負しない） | 窓を先に見せる順番の変更は既存の門（`renderer_ == nullptr`）でほぼ済み、費用が小さい。Mica だけの面が黒や白になる環境が見つかったら、この案に戻す（上の却下の条件） |
| WARP を既定にする | 9.5 ms で起動するが描画がソフトウェアになり、1 打鍵と 16 MiB の速さを捨てる。SPECIFICATION 第 9 節の「GPU が無い環境の fallback」のまま |
| `startup-first-frame` の定義を「窓が見えるまで」に変える | 基準値の意味が変わり、最初のフレームの退行が見えなくなる。第 2 の値として足す |
| 段階的に描く（タイトルバーだけ先に GDI で） | 描画の経路が 2 本になる（ARC-001 / ADR 0007 の Direct2D 1 本） |
| 窓が見えてから本文が出るまでの 160 ms にロゴ・プログレスバー・ローディングの表示を出す（施主の提案 2026-09-17） | 160 ms は表示を出す長さではない（100 ms 以下は即時、1 秒までは間があるだけ、進捗表示が効くのは 1 秒超）。出て消える表示がそれ自体チラつきになる。描くには D2D の前に別の描画経路かタイマーが要る（ADR 0007 / 0011）。施主の所見は「チラつく感じではない」。遅い機械で 500 ms を越える環境が出たら、その機械で次回起動から出す設計を ADR で足す |

## 追補（2026-11-11 夜・#1488）Mica を外した後の「最初のフレームまでの面」

ADR 0008 決定 9 の 2026-11-11 夜の追記で Mica を外した（窓の角の点・施主の決定 案 A）。決定 1・6 の「Mica の背景だけの窓」はもう無い。

1. **窓を見せてから最初の frame までの client には何も載らない。** `WS_EX_NOREDIRECTIONBITMAP` の窓は再描画面を持たないので、class の背景ブラシ（本窓も覆いの子窓も `hbrBackground` は null）と `WM_ERASEBKGND`（1 を返す）はどちらも画面に出ない。下地を足す GDI の道は無いので何も足さない。その間は窓の後ろが透けて見えると読む（画素では確かめていない）。
2. **その間は短い。** ADR 0132 から最初の frame は WARP の覆いの子窓 `CoverWindow` に約 10 ms で出る（この ADR を書いた頃の 160 ms ではない）。施主は Mica なしの試用 exe を起動して見て、ちらつきの苦情は無かった。
3. **強制の文言。** QLT-013 の「Mica の面であること」は「黒や白でないこと」の記録として読む（`eng/verify-window.py` の `verify_first_paint` の判定は黒と白と 1 段の差のまま。窓の後ろの色に依るので、後ろが黒か白の窓のときは却下の条件に当たり得る。施主の机で窓を前に出す節なので、この追補では回していない）。
4. **ほかの道。** 本物の device への差し替え（ADR 0132 決定 3）・`recover()` の作り直し・`abandon()` の問い・広げるリサイズで swap chain が追いつくまでの 1 frame も、同じく何も載らない面が窓の後ろを透かす（前は Mica の #202020）。ただし `abandon()` の取消の無い問いの間だけは、#1499 で窓に Mica（`DWMSBT_MAINWINDOW`）を掛ける（ADR 0133 の追補・ADR 0008 決定 9 の追記）。

## 追補（2026-12-16・#895・#2301）活性化せずに見せ、最初の frame の後に前へ出す

決定 1 の `ShowWindow(SW_SHOW)` は、その中で活性化（`WM_ACTIVATE` の既定処理・IME / TSF の文脈の生成）まで同期で走り、`window_shown` の区間の約 17 ms の大部分を占めていた（#872 の probe・2026-10-15 の切り分け・`D:/NeNeNib/outputs/20261212/perf-audit/C-startup-open-worker.md` の所見 1）。#2301 の段 3 の実験 S2 で、活性化を最初の frame の後へ回す形を測った。

1. **何を変えるか。** 最初の `ShowWindow` の命令は ui の純関数 `first_show_command(最大化か, STARTUPINFO の名指し)` が決める（`src/ui/win32/FirstActivation`）。普通の起動は `SW_SHOWNOACTIVATE` で見せ、最初の frame を出した直後（`signal_first_frame` の `FirstFramePresented` の後・窓で 1 回だけ・`recover()` の作り直しと本物の device の採用の後の frame では呼ばない）に `SetForegroundWindow` を 1 回だけ呼ぶ。呼ぶかどうかは純関数 `activates_after_first_frame` が決める。前に出し終えたら節目 `window_activated` を打つ。
2. **測った値**（`D:/NeNeNib/evidence/speed-2301/README.md`・S0 と S2 の組・3 巡とも同じ向き）: `startup-first-frame` −4.4 ms（40.2 → 35.8）・`startup-window-shown` −9.9 ms（28.4 → 18.5）・`open-large-file-16mib` −6.5 ms（45.9 → 39.4）。手前へ出られるか（起動から 1.5 秒・各 20 回）は、起動元の窓が本物の Enter を受けて起こす形と、別の process の窓が手前で裏の道具が起こす形の両方で S0・S2 とも 20/20、手前になるまでの中央値は 55 / 57 ms と 53 / 53 ms。活性化（IME の文脈の生成）は消えずに最初の frame の後へ移る。 **縮んだのは「見えるまで」で、「打てるまで」ではない**: 手前に来るまでは、起こしてから 55 → 57 ms（起動元が本物の Enter を受けて起こす形・各 20 回・静かな機械）で縮まず、ほかのビルドと重なった機械では中央値で約 4〜18 ms 遅い組もあった（各 10 回・参考）。活性化は `signal_first_frame` の中で同期に行うので、`WM_ACTIVATE` と `WM_SETFOCUS` は最初の `draw_frame` の中に入れ子で届く。
3. **効かない場面（今のまま）。** (a) 前回の窓が最大化だったとき: 活性化しない最大化の show の命令が無いので `SW_SHOWMAXIMIZED` のまま（速くならない）。(b) 起こし手が `STARTUPINFO` の `STARTF_USESHOWWINDOW` で通常の表示（`SW_SHOWNORMAL` `SW_SHOW` `SW_SHOWDEFAULT`）以外を名指ししたとき（`start /min`・ショートカットの「最小化」「最大化」・活性化しない表示など）: 今日どおり `SW_SHOW` を渡し、OS がその値へ読み替える（Windows が読み替えるのは、所有者の無い題名つきの最上位の窓への `SW_SHOW` / `SW_SHOWNORMAL`（と常に `SW_SHOWDEFAULT`）だけで、`SW_SHOWNOACTIVATE` は読み替えない・Raymond Chen「When does STARTF_USESHOWWINDOW override the parameter passed to ShowWindow()?」2010-03-01 から読んだ。読み替えは 1 回だけで、読み替えなかった最初の呼び出しが権利を消すかは書かれていない。消えずに後の `SW_SHOW` が読み替えられても、新しい形に入るのは名指しが通常の表示のときだけなので、読み替え先も通常の表示で見た目は変わらない。実機で確かめるのは筋書き `895-window-checks.md`）。エクスプローラーの起動は `SW_SHOWNORMAL` を名指しするので新しい形に入る。全画面は起動で戻さない（`window.v1` は全画面を持たない）ので関係しない。
4. **拒まれたときの形。** 前へ出してよいかは OS の前面化の判定（前面の process が起こした・最後の入力を受けた など）に任せる。拒まれたら何もしない＝Windows の標準のまま（窓は見えているが活性でなく、タスクバーのボタンが点滅し得る。クリックで活性になる）。`AttachThreadInput`・`AllowSetForegroundWindow` の偽装・`SwitchToThisWindow`・最前面の付け外しなどで無理に奪わない。今の形（`SW_SHOW`）でも同じ規則で活性化が拒まれ得るので、拒まれる場面は増えない見込み（2. の 20/20・起動元が手前だが入力を受けていない形は S0 も 0/20）。
5. **前面の窓で条件を付けない（試して外した）。** 最初の形（`1d1a8f73`）は「見せる直前に手前だった窓が今も手前（か空か自分）のときだけ前へ出す」条件を足していた。数えると（`D:/NeNeNib/evidence/speed-2301/README.md` の末尾・各 10 回）、起動元が本物の Enter を受けて起こした後に起動元が 20 ms・35 ms 後に消える形（スタートメニューや「ファイル名を指定して実行」に近い）で条件ありは 0/10・0/10（45 ms 後は 8/10）、今の形と条件なしは 10/10。一方、使う人が別の process の窓を本物のクリックで押した後（0 / 20 / 35 / 45 ms 後）は、今の形も条件なしも手前を奪わない（0/40・OS が断る）。条件は害だけがあるので外し、最初の frame の後に 1 回だけ `SetForegroundWindow` を呼ぶ（呼ぶのはこの起動で活性化せずに見せた窓だけ）。
   - 既知の限界: 起動元の窓（起こした process）の中で使う人が操作を続けた場合は、起動元が前面のまま「前面の process が起こした」の権利が残るので、最初の frame の後に Nib が前へ出る。今の形は見せる時点（同じく起動の直後）に前へ出るので、奪う場面は増えない（数えていない・読んだだけ）。
6. **最初の frame の前の鍵。** 決定 5 の「鍵は意図として controller に入る」は、見せてから最初の frame までの間（S2 で約 10〜17 ms）は成り立たなくなる。その間は窓が活性でないので、鍵は前面の窓（多くは起動元）へ行く。窓を見せる前の鍵が起動元へ行くのは今も同じで、窓が鍵を受け始める時刻は 2. の「手前になるまで」のとおりほぼ変わらない。IME の文脈とキャレットの初期化（`WM_ACTIVATE` / `WM_SETFOCUS`）は最初の frame の後に来て、そのときは renderer があるので描画の門で捨てる入力は増えない。
7. **節目 `window_activated`** を `core::Milestone` の末尾に足す（起動の正典順の外・前に出さなかった起動では打たない）。`startup-window-shown` は「`ShowWindow` が返った直後」のまま定義を変えないが、中身から活性化が抜けるので意味が変わる。活性化までの時間が見えなくならないよう、`eng/measure-speed.py` は起動の内訳に `frame_presented → window_activated` を `activationAfterFirstFrame` として別に載せる（値には入らない・この節目より前の exe と前に出さなかった起動では載らない）。**基準値（`eng/perf-reference.json`）は動かさない**（速くなる側なので許容で落ちない。採り直しは D52 の手順で設計席と施主が別に決める・D157 の (3)）。
8. **ほかの ADR との関係。** ADR 0132 の決定 5（子窓を作った直後に焦点を本窓へ戻す）は、活性でない間は焦点が無いので何もせず、前に出た後の焦点は本窓に来る。ADR 0133 の終わり方（描画を失った後の `abandon()` の問い・`WM_QUERYENDSESSION`）は最初の frame の後の道で、前に出た後に通る。最初の frame の前の描画の失敗は今日どおり窓の生成の失敗（`report` の 1 行の箱）で、箱は窓とは別に出る。ADR 0204 のごみ箱の確かめは入力行の 1 行で、窓の前面化に依らない。

強制: 判定は `nib_window_tests --first-activation`（純関数・窓を作らない）、節目の綴りは `nib_tests` の `verify_milestone` と `tests/conformance/test_speed.py` の `MilestoneOrderTests` / `ActivationSegmentTests` — **active**。窓が実際に前へ出るか・拒まれたときの形・STARTUPINFO の読み替えは窓を前に出す確かめで、CI と `eng/check.ps1` には入らない（筋書きは `D:/NeNeNib/evidence/speed-2301/895-window-checks.md`・施主の了承のもとで設計席が回す）。

## 関連

ADR 0004（UI スレッド＋1 本の worker）・ADR 0007（Direct2D 1 本）・ADR 0008（Mica・`WS_EX_NOREDIRECTIONBITMAP`）・ADR 0011（節目・ベンチ・基準値・`Present` まで測る）・Issue #19 / #24・`docs/quality/speed-reference.md`。
