# ADR 0203 — 起動画面を放置したときの遊びの演出は、30 秒おきの合図が「入力の番号が変わらない回数」を数えて始め、絵は種と frame の番号から core の純関数が作り、進みは今のキャレットの動きの合図の 1 本が運ぶ

- 状態: 提案（設計の文書の席・2026-12-07。振る舞いは hide が決めた・D135・[採用案](../design/2026-12-07-idle-play.md)。設計席の裁定 2026-12-07 を書き込んだ: 組の決まりは改めない・種は入力の番号から作ってよい・段 1 は split の間は数えない・`GetLastInputInfo` は段 1 で `nondeterministicNames` に足す。hide の答え 2026-12-07 を書き込んだ: 設定の持ち方は甲・ペン先は 1 行の高さの 1.0 倍・組は `idleplay` を触らない・上限は置かない。起動画面の薄さと動きの速さの細部は段 1 の試用で hide が見る）
- 日付: 2026-12-07
- Issue: #2205
- 前提: ADR 0004 / 0062（合図と `is_signal`）/ 0137（`AutosaveTick`・ui のタイマーの合図）/ 0170 の 2026-11-18 の追補 1・3（`features=` の名前・段と組）/ 0172 とその追補（起動画面・`start_screen_shown`・`settle_start_screen`）/ 0176 の決定 4 と #1789（controller が頼むタイマー `MapTimer` `TabTipTimer`）/ 0189 の決定 6（「解読」・P3 は未実装）/ 0192 とその追補（キャレットの動きと粒・`CaretMotionTick`・`MotionClockPort`・`WindowTimer::caret_motion`）
- 規則: D67 / D84 / D87 / D91 / D129 / D135、ARC-001 / ARC-003 / ARC-007 / ARC-011 / ARC-012、CPP-002 / CPP-003 / CPP-011 / CPP-012 / CPP-013、CNF-016、QLT-014

## 文脈

hide は動く案のページを見て D135 を決めた: 起動画面（何も書いていない無題のタブ・D84）を 5 分放置したら、A「インクの雫」・B「ペン先が走る」・C「ほどけて組み直る」のどれかを出す。鍵は止めて効かせ、クリックは止めて捨てる。既定はオンで、名前は `idleplay`。電池・全画面のアプリ・窓が見えていない・リモートの画面・OS のアニメーション効果オフでは始めない。この ADR は、その振る舞いを「どこに・どの型で」作るかを決める。「何をするか」は採用案が正本で、ここに写さない。

今の現物（`origin/main` `35f1f1b5`）で前例になる物:

- **動きの loop は 1 本。** 窓は描いた後に `follow_caret_motion()` で「動いている物が在るか」を読み、在る間だけ `WindowTimer::caret_motion`（10 ms）を張る。タイマーのたびに経過を `MotionClockPort`（adapter の `Win32MotionClock`）で測り、合図 `CaretMotionTick{progress, sparks}`（どちらも `core::CaretMotionClock`＝番号と経過 ms）を送る。controller は値を覚えて frame に載せるだけ。見えていない窓ではタイマーの手続きが合図を送らずにタイマーを外す（`send_caret_motion`・`src/ui/win32/EditorWindowCaretMotion.cpp`）。**vsync の回数を数える frame の番号は現物に無い**（進みは時計の経過 ms）。
- **controller が頼むタイマー。** `MapTimer` と `TabTipTimer` は controller が 1 意図の頼み（start / stop）を立て、ui の `follow_key_map_timer` `follow_tab_tip_timer`（`WindowTimer.hpp`）が張る・外す。
- **起動画面。** 出る条件は `EditorController::start_screen_shown()`、「出ていない → 出ている」の変わり目は意図の出口 `settle_start_screen()` が既に毎回数えている（`start_screen_was_shown_`）。frame の欄は `EditorFrame.start_screen`（`StartScreenView`・行の列 `entries`）。描くのは `Direct2DRenderer::draw_start_screen` → `StartScreenPainter`（配置は `core::start_screen_layout`・題は `start_title_format_`・行は `explorer_format_`＝本文の字体ではない）。
- **OS のアニメーション効果。** 窓が起動と `WM_SETTINGCHANGE` で `SPI_GETCLIENTAREAANIMATION` を読んで `animation_setting_` に持つ（ui）。
- **決定的な混ぜ。** `src/core/CaretSparks.cpp` の無名名前空間の `mixed`（lowbias32）。core に `<random>` は無い。
- **機能の表と組。** `feature_costs`（15 行）。既定オンの listed の行はオフのとき `no_<名前>` を書く。組（速さ優先 / おすすめ / 全部オン）が触るのは**段の印（測った行）がある切れる機能だけ**（`preset_applied` `preset_holds`・`feature_tier`）。

## 決定

### 1. 放置の合図は `IdlePlayTick`。30 秒おきの 1 本のタイマーが「入力の番号」を運び、application が変わらない回数を数える

- **意図 `IdlePlayTick{std::uint32_t input; core::IdlePlayGate gate;}`**（application）。`detail::is_signal` に足す（`AutosaveTick` と同じ側・`not_user_operation` を経て `keeps_tab_walk` と `begin_intent` の合図の側に自動で入る。名指しで書かない）。Ctrl+Tab の歩き・知らせ・変換・Vim の待ちと録画・`.`・undo を動かさない。
- **タイマーは `WindowTimer::idle_play`（値 9）の 1 本。** 間隔は core の定数から作る: `idle_play_wait_seconds = 300`（D135 の 5 分・この 1 つが正本）と `idle_play_tick_seconds = 30`。ui の間隔は `idle_play_tick_seconds × 1000`、始めるのに要る回数は `idle_play_wait_seconds / idle_play_tick_seconds`（10 回）。放置してから始まるまでは 5 分〜5 分 30 秒になる（残る穴・hide の了承 2026-12-07）。
- **掛ける・外すのは controller の頼み。** `IdlePlayTimer`（`start` / `stop`・`TabTipTimer` と同じ形）を controller が 1 意図だけ立て、ui の `follow_idle_play_timer`（`WindowTimer.hpp`）が張る・外す。頼みを立てるのは意図の出口 `settle_start_screen()` の 1 か所で、「数える場面か」（決定 3 の `idle_play_ground()`）が変わったときだけ。`idleplay` がオフなら `start` を 1 回も立てない。`WM_DESTROY` は今の 3 つと並べて外す。
- **入力を数え直す所を、打鍵とマウスの道に作らない。** 「最後の入力から何も来ていないか」は OS が既に数えている（`GetLastInputInfo` の `dwTime`）。これを**番号として等しいかだけで比べる**（大小・差・今の時刻とは比べない。ADR 0137 の追補 #1634 と ADR 0202 の決定 1 が OS の属性の時刻を等しいかだけで見るのと同じ言い方）。読むのは application の port `IdleWatchPort`（実装は `src/adapters/win32` の `Win32IdleWatch`・ARC-007。`dwTime` は `GetTickCount` と同じ出どころなので ui に置かない）の `[[nodiscard]] std::uint32_t input_serial() noexcept`。ui は 30 秒の合図のたびに 1 回読んで `IdlePlayTick.input` に載せる。Nib の窓が前に出ている間（決定 2 の `hidden` でない間）は、OS 全体の最後の入力は Nib への鍵とマウス（動き・クリック・ホイール）を含む。
- **数えるのは core の純関数 `idle_wait_followed(IdleWait, IdleWatch) -> IdleWaitStep`。** `IdleWait{std::uint32_t input; std::uint16_t quiet;}`（**2026-12-07 の追補で改めた**） は controller の覚え、`IdleWatch` は合図の 2 つの値と「数える場面か」。場面でない・`gate` が `open` でない・`input` が前と違う → `quiet` を 0 にする（演出の最中なら止める）。同じなら `quiet` を 1 つ進め、要る回数に達したら始める。採用案 §2.1 の「数え直すもの」のうち、窓の大きさの変更・タブの切り替え・前に出た / 後ろへ回ったは、使う人の入力を伴うので入力の番号が変わり、後ろへ回った間は `gate` が `hidden` で 0 に戻る。
- **足す処理を数える（D67）。**
  - マウスの動くたびに通る所（`WM_NCHITTEST`・`WM_MOUSEMOVE`）: **0**。
  - 打鍵の道: 入口の `idle_play_.has_value()` の読み 1 つ（決定 5）と、出口 `settle_start_screen()` の真偽の比べ 1 つ（起動画面が出ていない間は `features=` を読まない・`shown` が偽なら先に抜ける）。`SetTimer` は乗らない。
  - 起動の道: 起動画面が出る起動（引数なし）で、最初の frame の合図（`FirstFramePresented`）の出口に `SetTimer` が 1 回。最初の frame より前には何も足さない。
  - 待機: 起動画面が出ている間、30 秒に 1 回の `WM_TIMER`（port の読み 1 回と決定 2 の読み）。本文の在るタブが見えている間はタイマーが無い。

### 2. 始めない条件は閉じた値 `IdlePlayGate`。電池・全画面・リモートは adapter、窓の見え方とアニメーション効果は ui が読む

画面の消灯の扱いは 2026-12-07 の追補で改めた（`hidden` に畳む）。

- `core::IdlePlayGate`（閉じた enum）: `open`・`battery`・`fullscreen`・`remote`・`hidden`・`still`（OS のアニメーション効果がオフ）。application へ渡るのはこの 1 値だけで、`open` 以外はどれも「始めない・止める」（理由を分けるのは試験と記録のため）。
- **adapter（`IdleWatchPort::surroundings()`）が読む物**: `GetSystemPowerStatus`（`ACLineStatus` が 0＝電池。不明の 255 は電池に数えない）・`SHQueryUserNotificationState`（`QUNS_BUSY` `QUNS_RUNNING_D3D_FULL_SCREEN` `QUNS_PRESENTATION_MODE` を `fullscreen` に。失敗は `open` の側）・`GetSystemMetrics(SM_REMOTESESSION)`。返す値は core の公開 aggregate `IdleSurroundings{bool on_battery; bool fullscreen_busy; bool remote;}`。
- **ui が読む物**（今の前例のまま）: 窓が見えているか（`IsIconic`・`IsWindowVisible`・`GetForegroundWindow() == window_`。Nib 自身の箱やファイルのダイアログが前に居る間も `hidden`）と、既に持っている `animation_setting_`。
- **1 値にするのは core の純関数 `idle_play_gate(IdleSurroundings, bool visible, bool animated)`**（先に当たった理由を返す・順は `hidden` → `still` → `remote` → `fullscreen` → `battery`）。ui は 30 秒の合図のたびに 1 回だけ呼ぶ（打鍵・マウスの道では読まない）。
- **途中でそうなったら止める道**: 窓が隠れた・最小化は今の `send_caret_motion` の見張り（その場でタイマーを外す・決定 6）と `WindowDeactivated`（決定 5 で止まる）。電池・リモート・全画面は次の 30 秒の合図で止まる（残る穴）。アニメーション効果は `WM_SETTINGCHANGE` の読みの後に ui が `IdlePlayTick` を 1 回送る。

### 3. 状態は controller の覚え。frame の番号は時計の経過から割り算で作る

- **置き場は `EditorController`**（`start_selection_` と `caret_motion` の進みと同じ「文書でも設定でもない、見せ方の覚え」。`EditorState` には置かない: undo・保存・一覧・タブの束に関わらない）。翻訳単位は新しい `EditorControllerIdlePlay.cpp`。
  - `IdleWait idle_wait_`（決定 1）。
  - `std::optional<core::IdlePlayRun> idle_play_`。`IdlePlayRun{IdlePlayKind kind; std::uint32_t seed; std::uint32_t serial; std::uint32_t elapsed; std::optional<std::uint32_t> left_at;}`（`serial` は始まるたびに 1 つ進む番号、`elapsed` は合図が運ぶ経過 ms、`left_at` は止めた時点の経過 ms）。
  - `std::optional<core::IdlePlayKind> idle_last_kind_`（同じ案を 2 回続けない）。
- **数える場面は `EditorController::idle_play_ground()` の 1 本**: `first_frame_presented_` かつ `start_screen_shown()`（設定 guide・入力行・変換・録画・全面プレビュー・何も書いていない無題・Vim の待ち、を既に含む）かつ Ctrl+P の面・設定の面・右クリックのメニューが閉じている・split でない・`feature_enabled(settings, idle_play)`。**段 1 では split の間は数えない**（採用案 §2.1 は「どちらかの枠に本文が在る」ときに数えないと書く。両方の枠が起動画面の split は採用案より狭い側へ倒す・設計席の裁定 2026-12-07 で受理。数えるかは後の段・残る穴）。
- **始める**: `idle_wait_followed` が始めると言ったら、`kind` を core の `idle_play_kind_chosen(オンの案の集合, seed, idle_last_kind_)` で選び（1 つならそれ・2 つ以上なら前と違う物から `mixed32(seed)` で選ぶ・0 なら始めない）、`seed` はその合図の `input` と `serial` を混ぜた値にする（種は合図が外から運ぶ。core と application は時計も乱数も読まない。試験は合図に値を入れる）。採用案 §4 の「時刻から絵を決めない」は「絵の関数が時計を読まない」の意味で、絵は（種, frame の番号）の純関数のまま。種の出どころが OS の入力の番号である事はこれに反しない（設計席の裁定 2026-12-07）。
- **frame の番号は経過 ms から作る**: `core::idle_play_frame(elapsed_ms) = elapsed_ms × 60 / 1000`（整数）。描いた回数で数えない。144 Hz の画面でも、OS のタイマーが 15.6 ms 刻みでも、絵の速さは同じになる（採用案 §4 の「種と frame の番号の整数から決まる」はこの番号で満たす）。
- **進めるのは今の合図の 1 本**: `CaretMotionTick` に 3 つ目の欄 `core::CaretMotionClock play{}`（`serial` と経過 ms）を足す。controller の `accept(CaretMotionTick)` は、番号が今の `idle_play_.serial` と同じときだけ `elapsed` を置く。`left_at` から `idle_play_leave_frames`（9・約 0.15 秒）を過ぎた合図で `idle_play_` を空にする。
- **frame の欄は `EditorFrame.idle_play`**（`std::optional<core::IdlePlayView>`・`IdlePlayView{IdlePlayKind kind; std::uint32_t seed; std::uint32_t serial; std::uint32_t frame; std::optional<std::uint32_t> left_frame;}`）。ui は読むだけ（ARC-011）。値が無い frame の描画は今と同じ道。

### 4. 絵は core の純関数。入力は種・frame の番号・格子・字の列、出力は「描く物の列」

- **乱数は `mixed32`（lowbias32）の 1 本。** `CaretSparks.cpp` の無名名前空間の `mixed` を `src/core/IntegerHash.hpp` の `[[nodiscard]] constexpr std::uint32_t mixed32(std::uint32_t) noexcept` へ移し、粒と演出が同じ 1 本を読む（ARC-001）。「i 番目の乱数」は `mixed32(seed ^ (i × 0x9E3779B9))` の形で引き、生成器の状態を持たない。`<random>`・時刻・`std::lround` と三角関数（libm）を使わない（向きは粒の扇と同じく表の線形補間・位置は整数の固定小数）。
- **座標は升の 1/256 の固定小数**（`IdlePoint{std::int32_t x; std::int32_t y;}`・原点は本文の欄の左上の升）。A と B の字は升の倍数に乗り、ペン先と C の漂う字は端数を使う。
- **型（core・1 ファイル 1 型・公開 aggregate はメソッドを持たない）**:
  - `IdlePlayKind`（`ink`・`pen`・`unravel`）。
  - `IdlePlayGrid{std::uint16_t columns; std::uint16_t rows;}`。
  - `IdlePlayLine{std::string_view text; IdlePoint home;}`（**2026-12-07 の追補で改めた**）（起動画面にいま出ている題と一覧の名前の 1 行ずつ・`home` は起動画面でその行が在る位置。場所の欄は入れない）。
  - `IdleTint`（`text`・`accent`）— `core::Palette` のトークンの名指し。色の値は持たない。
  - `IdleGlyph{char32_t character; IdlePoint at; IdleTint tint; std::uint8_t opacity;}`。
  - `IdleStroke{IdlePoint from; IdlePoint to; IdleTint tint; std::uint8_t opacity;}`（B の橙の線の区間）。
  - `IdleNib{IdlePoint at; IdlePoint heading;}`（**2026-12-07 の追補で改めた**）（ペン先の先端の位置と向き。向きは長さ 256 の単位ベクトル）。
  - `IdlePlayScene{std::vector<IdleGlyph> glyphs; std::vector<IdleStroke> strokes; std::optional<IdleNib> nib; std::uint8_t veil;}`（`veil` は起動画面に掛ける薄さ 0〜255・決定 6）。
- **関数（`src/core/IdlePlay*.cpp`）**:
  - `idle_pen_scene(seed, frame, grid, lines)`（B・段 1）・`idle_ink_scene(…)`（A・段 2）・`idle_unravel_scene(…)`（C・段 3）。どれも `[[nodiscard]] IdlePlayScene`。
  - 入口は `idle_play_scene(const IdlePlayView &, IdlePlayGrid, std::span<const IdlePlayLine>)` の 1 本で、`kind` の閉じた `switch`（`default` なし・CPP-002）が 3 つへ振り、`veil` と止まる途中の薄れ（`left_frame`）を掛ける。
- **過去の frame を積んで覚えない。** どの案も「その frame の絵」を frame の番号から閉じた式で作る（B: 行の番号 = frame ÷ 1 行の周期・書いた字数 = 余り ÷ 1 字の frame 数。A: 雫 i の生まれは i × 間隔・落ちた升は経過 × 速さ・溜まる行は雫の番号の割り算・薄れは溜まってからの経過。C: 字ごとの漂いは `mixed32` の向きと経過、戻りは左からの順の閾値）。同じ引数なら同じ列。途中の frame から始めても同じ絵になる（試験が任意の frame を直に問える）。
- **上限**: `glyphs` は格子の升の数（列 × 行）以下、`strokes` は 64 以下、どの位置も格子の中（ペン先だけは外から飛んで来る frame で外に出てよい・ui が本文の帯で切る）。1 秒に 3 回を超える明滅を作らない（不透明度の変化は 20 frame より短い周期で折り返さない・採用案 §2.2）。
- **関数長 60 行**（CPP-012）: 速さ・周期・間隔は `constexpr` の表と名前つきの定数に置き、案ごとに「行の進み」「字の位置」「不透明度」の小さな関数へ分ける。
- 字の幅: 格子は本文の字体の半角の升。全角の字（`display_width` が 2）は 2 升を取り、幅 0 の字は前の字に付ける（判定は今の仮想桁の表・表を作らない）。

### 5. 止め方は controller の入口の 1 か所。クリックを捨てるのは ui の押しの入口

- **controller の入口**（`send` の `settle_tab_walk_before(keeps_tab_walk(intent))` の隣）に `settle_idle_play_before(intent)` を 1 行: `idle_play_` に値が在り、意図が `detail::is_signal` でなければ、`left_at` を置いて止め、`idle_wait_.quiet` を 0 にする。**意図はそのまま今の道へ流す**（鍵は起動画面で打ったのと同じに働く・採用案 §2.4）。合図（`WorkCompleted` `AutosaveTick` `CaretMotionTick` など）では止めない。`is_signal` でない「使う人の操作ではない意図」（窓の寸法 `VisibleLines` `TitleBarWidth`・外観・帯とエクスプローラーの hover・`WindowDeactivated`）は止める側（採用案の「窓の大きさの変更」「窓の切り替え」）。どちらの側かを決めるのは `is_signal` の 1 本で、新しい表を作らない。
- **マウスの動きで止めるのは、動きの合図の手続き**: 演出の最中だけ、10 ms の合図（決定 6）のたびに ui が `input_serial()` を読み、始まったときの番号と違えば `IdlePlayTick` を送る（決定 1 の「違う → 止める」）。`WM_MOUSEMOVE` の道には何も足さない。
- **クリックを捨てるのは ui の押しの入口**（**2026-12-07 の追補で改めた**）: 起動画面の行の押しは ui の覚え（`start_pressed_`）で、controller に届く前に決まるので、controller では捨てられない。`EditorWindow` に `[[nodiscard]] bool idle_play_swallows_press()`（`controller_.idle_play_running()` を読む 1 本）を置き、左・中・右の押しの入口（`press_left_button`・`press_middle`・`press_right`）の先頭で呼ぶ。真なら `IdlePlayTick` を送って止め、押しを捨てる（押しの覚えを立てないので、離しは何もしない・帯の「押した要素と離した要素が同じ」の決まりのまま）。**戻りの約 0.15 秒（`left_at` が在る間）の押しも捨てる**（マウスを少し動かしてすぐ押した手が、暗いままの行を開かない）。ホイールは捨てない（`ScrollLines` が止め、何も書いていない文書では何も動かない）。
- 止めた後は `quiet` が 0 から数え直すので、次は 5 分後（採用案 §2.4）。

### 6. 描画は起動画面の後に `IdlePlayPainter` の 1 層。毎 frame 描く仕組みは `WindowTimer::caret_motion` の 1 本

- **loop は足さない。** `follow_caret_motion()` の「どれかが生きている間だけ張る」に 3 つ目として `frame.idle_play` の有無と `serial` を足す（番号が変わったら経過の起点 `idle_play_start_` を測り直す・粒と同じ形）。`send_caret_motion()` は `CaretMotionTick.play` に経過を載せる。見えていない窓ではタイマーを外す今の道がそのまま効き、そのとき ui は `IdlePlayTick{input, IdlePlayGate::hidden}` を 1 回送って controller の覚えも止める。
- **描く所**: `Direct2DRenderer::draw_start_screen` が `StartScreenPainter::paint` を呼んだ後、`frame.idle_play` に値が在るときだけ `IdlePlayPainter`（ui の新しい 1 型）を呼ぶ。本文の帯（`body.band`）で切る。
  1. 起動画面の上に、`Palette` の本文の地の色を `scene.veil` の不透明度で塗る（起動画面の字が約 1 秒で薄くなる・`StartScreenPainter` と `PaletteRowLayouts` の保持は触らない）。薄さの上限は core の定数 `idle_play_veil_percent`（仮の値 75・hide が試用で見る）。C は 100（字そのものは scene が描く）。
  2. `scene.strokes` を `DrawLine`、`scene.glyphs` を 1 字ずつ、`scene.nib` を最後に描く。色は `frame.palette` の `text` と `accent` だけ（トークンは足さない・ui に色のリテラルを書かない）。
- **格子と字の列を作るのは renderer**: 格子は本文の欄の大きさ ÷ 本文の升（幅は本文の字体の半角の送り・高さは本文の行の高さ）。`IdlePlayLine` は `frame.start_screen.entries` の名前（`tab_title_for` と同じ出どころ・起動画面の一覧にいま出ている行だけ）と題で、`home` は `core::start_screen_layout` の行の矩形を升の固定小数へ割って作る（**2026-12-07 の追補で改めた**）。新しく履歴を読まない。
- **字の描き方**: `IdlePlayPainter` が「1 コードポイント（と後ろの幅 0 の字）→ 本文の書式の `IDWriteTextLayout`」（**2026-12-07 の追補で改めた**）の小さな保持を自分で持つ（上限 256・演出が終わった frame で全部捨てる）。字体の fallback は DirectWrite に任せる（日本語の名前がそのまま出る）。**`BodyTextLayouts` と `PaletteRowLayouts` と `write_status` の保持には入れない。**
- **ペン先の形**: アイコン（D87・`docs/design/app-icon.svg`）のペン先の輪郭を、core の `IdleNibShape.hpp` の `constexpr` の点の表（先端を原点・長さ 1 の単位の多角形）として 1 つ持つ。renderer はその表から path geometry を作り（`CaretMotionPainter` と同じ作り方）、`heading` の単位ベクトルで回して置く。大きさは core の定数 `idle_nib_height_percent`（本文の行の高さに対する百分率・**100**。hide の決め 2026-12-07:「ペン先はもっと小より少し小さく」・動く案のページの「もっと小」は 1.2 倍）。橙の線は 2 DIP。
- **止まった後の費用**: `frame.idle_play` が空になった frame の後、`follow_caret_motion()` がタイマーを外す。renderer が読むのは `frame.idle_play.has_value()` の 1 つ。

### 7. 設定は `features=` の名前（甲・hide の決め 2026-12-07）

#### 7.1 甲（hide の決め・2026-12-07）

- `EditorFeature` の末尾に 4 値: `idle_play`・`idle_play_ink`・`idle_play_pen`・`idle_play_unravel`。`feature_costs` に 4 行（`FeatureStorage::listed`・**既定オン**・名前は `idleplay` `idleplay_ink` `idleplay_pen` `idleplay_unravel`・測った数字なし・`background` は偽）。オフにすると `features=` に `no_idleplay` などを書く（ADR 0170 の 2026-11-18 の追補 1 のまま・設定の版は上げない・D91 / D129）。段 1 が足すのは `idle_play` の 1 行だけで、案ごとの 3 行は段 2。
- 読むのは `feature_enabled` の 1 本。オンの案の集合は `idle_play_kinds(settings)`（core・3 つの真偽を `IdlePlayKind` の集合にする）。3 つともオフなら、`idleplay` がオンでも始めない。
- `:set idleplay` / `:set noidleplay` / `:set idleplay?` は listed の行から引く今の道（`switch_request`・名前の別表を書かない）。案ごとの名前も同じ道。
- 設定の面は `SettingsRows.hpp` の表に行を足す（節は「表示」・`idleplay` の下に案の 3 行）。文は `UiMessage` に名前と説明の 2 値 × 行の数、3 列に 1 行ずつ（CNF-016）。`docs/quality/feature-costs.md` の「行の無い機能」に同じ行を書く（打鍵の増分は入口の真偽 1 つ・演出の最中だけ frame を出す）。
- **組（速さ優先 / おすすめ / 全部オン）は `idleplay` を触らない**（設計席の裁定 2026-12-07）。組が触るのは段の印（測ったベンチの行）がある機能だけで、段は 1 打鍵の増分から決まる（ADR 0170 の決定 5 と追補 3・改めない）。`idleplay` は打鍵に何も足さないので印が無く、どの組も触らない。切りたい人は `:set noidleplay` か設定の面で切る。D135 の「『速さ優先』の組では切る」は今の組の決まりでは書けないので、この形にした（hide の了承 2026-12-07）。

#### 7.2 採らなかった形（乙・hide は甲を選んだ）

乙は記録として残す。採るなら次のように変わる。

- `EditorFeature` と `feature_costs` に足すのは `idle_play` の 1 行だけ。
- 「どれを出すか」は `settings.v8` の値の鍵 `idle_play=ink|pen|unravel|random`（既定 `random`）。`EditorSettings` に欄 `IdlePlayChoice idle_play_choice`、`SettingsVersion::v8` と `reading_order` の先頭、v7 以前は `random` を補う、`released_v7_settings` を見本に残す（ADR 0114 の形）。`:set idleplaykind=` は `chosen_option` の 1 本、設定の面は選ぶ欄。
- `idle_play_kinds(settings)` の中身だけが替わる（1 つの値 → 1 つの案か 3 つ全部）。決定 1〜6・8・9 は変わらない。
- v8 が入るまでは選びを保存できないので、段 2 は v8 の最初の中身（字下げの幅・D124 の段 2）の後になる。

### 8. 静かな道の契約と速さ

- **application の契約**（`tests/unit` の `verify_quiet_paths` に替え玉 `ScriptedIdleWatch` は要らない: port を呼ぶのは ui だけ。application で数えるのは頼み）: 起動・開く・切り替え・保存・打鍵の道で `IdlePlayTimer` の頼みが立つのは「数える場面」の変わり目だけ・`idleplay` がオフなら `start` が 0 回・本文の在るタブでは `start` が 0 回、を `--idle-play` の契約で数える。`--background-work` に「`IdlePlayTick` が歩き・知らせ・変換・Vim の待ちと録画・`.`・undo を動かさない」行を足す。
- **ui の契約**（`nib_window_tests --idle-play`・替え玉の port）: オフの窓は `WindowTimer::idle_play` を 1 回も張らない・演出が止まった後は `WindowTimer::caret_motion` が外れている・演出の無い frame は `IdlePlayPainter` を通らない。
- **待機の CPU の測り**: 現物（`docs/quality` と `eng/`）に待機の CPU を測る道具も記録も無い。**縛りは上の「タイマーが張られていない」の契約**（張られていなければ Nib の側から起きる物が無い）に置く。数字の測りは planned で、測る道具は段 1 の PR で `eng/` か `D:/NeNeNib/scripts/` に作る（プロセスの CPU 時間の差を、演出なしの待機と比べる: 演出の前・最中・止めた後）。
- **8 本のゲート（QLT-014）は変えない。** 起動のベンチは最初の frame までで、`SetTimer` はその後。打鍵のベンチに乗るのは入口の `has_value` 1 つと出口の真偽の比べ 1 つ。演出の最中の費用は打鍵の基準に混ぜない（ADR 0192 の決定 7 と同じ考え方）。

### 9. 段

| 段 | 中身 | 受け入れの筋（試験の名前の案） |
|---|---|---|
| **1** | 決定 1（`IdlePlayTick`・`WindowTimer::idle_play`・`IdlePlayTimer`・`IdleWatchPort`・`idle_wait_followed`）・決定 2（`IdlePlayGate`・`idle_play_gate`）・決定 3・決定 4 の型と `mixed32` と **B `idle_pen_scene`**・決定 5・決定 6・決定 7.1 の `idle_play` の 1 行・決定 8 | `nib_tests --idle-play-scene`（core）: 同じ種と frame で同じ列・種が違えば違う列・任意の frame を直に問える・字と線が格子の外に出ない・上限・明滅の周期・一覧が空なら題だけ。`nib_tests --idle-play`（application）: 同じ番号の合図 10 回で始まる・9 回では始まらない・番号が変われば数え直す・`gate` が `open` でない値のそれぞれで始まらない / 途中なら止まる・本文の在るタブ / 面 / 入力行 / 変換 / split / オフで始まらない・止めた鍵が入力として届く（字なら無題の文書に入る・Ctrl+P なら面が開く）・`WorkCompleted` と `AutosaveTick` では止まらない・止めた後は 0 から数える・頼みは場面の変わり目だけ。`--background-work` の行。`nib_tests --idle-play-gate`: 表のとおりの 1 値。`nib_adapter_tests --idle-watch`: `input_serial` が続けて読んで同じ値・`surroundings` が落ちずに返る（時計を読まない・値そのものは縛らない）。`nib_window_tests --idle-play`: 演出の frame の画素（線が `accent`・字が `text`）・クリックが捨てられる（押した行が開かない）・戻りの間の押しも捨てる・タイマーの張り外し（決定 8）。 |
| **2** | **A `idle_ink_scene`**・どれを出すかの選び（決定 7 の甲）・`idle_play_kind_chosen` | `--idle-play-scene` に A の行（溜まった行が古い物から薄れる・途中の frame から問える）。`--idle-play` に: オンの案が 1 つならその案・2 つ以上なら同じ案が 2 回続かない・0 なら始まらない。`--feature-costs` の行。 |
| **3** | **C `idle_unravel_scene`**。先に「解読」（ADR 0189 の決定 6・`finder_noise`・未実装）と部品を分け合えるかを見る: 分け合えるのは「乱れた字の表」と「左から戻る順の閾値」で、先に入る側が core の 1 か所に置き、後の側が同じ物を読む | `--idle-play-scene` に C の行（全部の字が `home` へ戻る frame が在る・戻る順は左から・先頭だけ `accent`）。`nib_window_tests --idle-play` に `veil` が 100 の frame。 |

### 10. 残る穴（正直に）

- **別の窓の動画を見ている時に始まる。** 全画面でない動画・別のモニターの動画を、鍵もマウスも触らずに 5 分見ていて Nib が前に出ていれば始まる。Nib が前に出ていなければ `hidden` で始まらない。
- **複数の Nib の窓。** 窓ごとに自分で数える。前に出ている窓だけが `hidden` でないので、同時に始まるのは 1 つ。種は窓ごとに違う。
- **始まるまでの幅と、止まるまでの遅れ。** 始まるのは放置から 5 分〜5 分 30 秒。電池に替わった・リモートに繋いだ・全画面のアプリが出た（Nib が焦点を失わない形）は、次の 30 秒の合図まで続く。
- **高い refresh rate。** frame の番号は時計の経過から作るので速さは揃う。描く回数は OS のタイマー（10 ms・実際は 15.6 ms のことがある）に縛られ、144 Hz の画面でも毎秒 64〜100 回で、ペン先は 144 Hz ほど滑らかではない。
- **長く出したままの消費電力。** 演出は終わらない（採用案 §2.3）ので、電源に繋いだ机で放置すると、止めるまで毎秒 64〜100 回描き続ける。モニターが消えても（OS の省電力）窓は「見えている」ままなので止まらない。hide の決めは「上限の時間は置かない」（2026-12-07）。モニターの電源が切れた合図（`WM_POWERBROADCAST` の `GUID_CONSOLE_DISPLAY_STATE`）で止める事を、段 1 の始めない条件（決定 2 の値に 1 つ）に足せるかは、段 1 の実装の席が確かめる（**2026-12-07 の追補で改めた**）。
- **両方の枠が起動画面の split。** 段 1 は split の間は数えないので、始まらない。数えるかは後の段で決める。
- **OS が動かす帯のドラッグ。** 題名の帯を掴む押しは OS の窓の移動で、捨てられない（入力の番号が変わって止まるだけ）。
- **入力の番号の出どころ。** `GetLastInputInfo` は鍵・マウス・タッチの入力だけを数える。道具（`SendInput`）の入力も数える。入力を伴わない出来事（ほかのアプリが勝手に前へ出て戻る）は数え直さない。
- **ほかのアプリの設定の知らせでも止まる。** OS の `WM_SETTINGCHANGE` は外観を読み直す意図（`RefreshAppearance`・合図ではない）を流すので、ほかのアプリが送る知らせ（環境変数・夜の自動のテーマの切り替えなど）だけでも演出が止まり、5 分の数えが 0 に戻る。決定 5 の「外観は止める側」のとおりで、害は「たまに 5 分待ち直す」だけ。外観が実際に変わったときだけ止めるかは、試用で気になったら考える（独立レビュー n1・2026-12-07）。
- **鍵は起動画面の行にも効く。** 演出の間も起動画面で選んだ行は残るので、起こすつもりの Enter がその行を開く（採用案 §2.4「鍵は起動画面で打ったのと同じに働く」のとおり・薄い幕の下なので気付きにくい・独立レビュー n5・試用で hide が見る点）。
- **C の字体。** 起動画面の題と行は本文の字体ではない（`start_title_format_`・`explorer_format_`）。C で字が飛び立つ frame に、字体が本文の字体へ替わる（採用案 §2.2 の「字は本文の字体」と「起動画面の字そのものが動く」が、現物では同じ 1 字にならない）。段 3 で、飛び立つ前の 1 字を起動画面の書式で描くかを決める。

## 追補（2026-12-07・#2205 段 1 の現物と独立レビュー）

段 1 の実装と独立レビュー（M 0 / m 5 / n 7）を受けて、元の文の 5 か所を改める。元の文は消さず「改めた」と印を付けた。ADR の外で足した 3 つ（`IdleNib.opacity`・画面の消灯・`IdleWait.input` の `optional`）は設計席が認めた（2026-12-07）。

1. **決定 1 の `IdleWait`**: `IdleWait{std::optional<std::uint32_t> input; std::uint16_t quiet;}`。止めたとき（`leave_idle_play`）と数える場面が変わったときは番号ごと忘れる。次の合図はどの番号でも「新しい番号」として `quiet` 0 から数えるので、止めてから 5 分〜5 分 30 秒で次が始まる（決定 1 と同じ幅）。`quiet` だけを 0 にすると、同じ番号の合図 10 回目（4 分 30 秒〜5 分）で始まってしまう（段 1 の試験で見つけた）。
2. **決定 2・§10 の画面の消灯**: `IdlePlayGate` に値を足さず、`hidden` に畳んだ。ui が `RegisterPowerSettingNotification(GUID_CONSOLE_DISPLAY_STATE)` を、演出が最初に始まったときに 1 回だけ登録する（起動と打鍵の道に乗らない）。`WM_POWERBROADCAST` の消灯の知らせで `IdlePlayTick` を 1 回送る。`WM_DESTROY` で登録を外す。消えている間の gate は `hidden`。
3. **決定 4 の `IdleNib`**: `IdleNib{IdlePoint at; IdlePoint heading; std::uint8_t opacity;}`。ペン先が飛んで来るときと去るときに薄くするため。濃さの掛け方は `faded` の 1 本にそろえる。
4. **決定 4・6 の幅 0 の字**: `IdleGlyph` は字 1 つ（`char32_t`）ではなく、**Vim の 1 文字の UTF-8**（`std::string text`）を持つ。区切りは `vim_character_end` の 1 本で、code point 1 つと直後の幅 0 の code point の列を 1 字にする（ADR 0053・結合文字の表を別に作らない）。升はその先頭の code point の幅で、行頭の孤立した幅 0 の字は 1 升に置く。NFD の「データ.txt」（テ ＋ U+3099）は「デ」の 1 字、`e` ＋ U+0301 は 1 字、異体字の選び（U+FE0F）は前の絵文字に付く。ZWJ（U+200D）は仮想桁の表で幅 0 ではなく表示できない字（Vim は `<200d>` と出す）なので前に付かず、ZWJ の並び（👨‍👩‍👧）は Vim と同じく 5 字（絵文字 3 つと ZWJ 2 つ・ZWJ は見えない 1 升）に分けて書く（どのバイトも落とさない・絵文字の間に 1 升の空きが出る）。painter の保持の鍵はその文字列と升の高さで、升の高さが変われば（字の大きさ・DPI）保持を捨てる（独立レビュー m3・n3）。
5. **決定 4・6 の `home`**: 段 1（B）は行の起動画面の位置を使わないので、renderer は `home` を作らず `{}` を入れる。`home` を作るのは、それを使う C（段 3）を入れるとき。
6. **決定 5 の捨てる範囲**: 押しで演出を止めるのは窓の左・中・右の押しの全部。**押しを捨てるのは、演出で薄くしている所（本文の帯 `body.band`）の押しだけ。** 薄くなっていない所（タブの帯のタブ・×・「＋」・「∨」、エクスプローラーの面、窓の枠）の押しは、演出を止めて、そのまま普通に効く。規則は「薄い所を押すと起きるだけ・見えている部品は押せば効く」の 1 つ。点 → 捨てるかを決めるのは ui の `idle_play_swallows(message, x, y, band)` の 1 か所（`IdlePlayPress.hpp`）。`EditorWindow::swallow_idle_press(message, data)` は、演出の最中の押しなら必ず `IdlePlayTick` を送って止め、捨てるかはこの関数に問う。右の押しを捨てるときは、本文の押しとタブの押しの両方の覚え（`right_pressed_` `tab_right_pressed_`）を消す（窓の外で離した古いタブの押しで、離しがタブのメニューを開かない・独立レビュー m1・m2・設計席の決め 2026-12-07）。

## 追補（2026-12-07・#2205 段 2 の現物）

段 2（A「インクの雫」と案の選び）で、元の文に書いていなかった形を 4 つ決めた。元の決定は改めない。

1. **案の並びと名前の写し**: core の `IdlePlayChoice.hpp` に、案の並び `idle_play_kind_order`（`IdlePlayKind` の宣言の順・全部の値）と、案 → `features=` の行の写し `idle_play_feature`（閉じた `switch`・`default` なし）を置く。`static_assert` が「並びが宣言の順に全部の値を持つ（並びの次の値は案ではない）」を見るので、段 3 が `unravel` を足すと、入口の `switch`・`idle_play_feature` の `switch`・この `static_assert` の 3 か所が落ちる。`idle_play_kinds(settings)` と `idle_play_kind_chosen` は並びを歩くだけで、案の名前を別に書かない。
2. **C の名前は段 2 で足し、段 3 までは選ばれない**: 決定 7.1 のとおり案ごとの 3 行（`idleplay_ink` `idleplay_pen` `idleplay_unravel`）を段 2 で `feature_costs` と設定の面に足した。`idleplay_unravel` は `IdlePlayKind` に値が無い間はどの案にも写らないので、オンでも集合に入らない（設定の面の説明に「準備中・オンでもまだ出ない」と書いた・段 3 が文を替える）。
3. **オンの案が 0 なら数えない**: 決定 7.1 の「3 つともオフなら始めない」を、決定 3 の数える場面 `idle_play_ground()` の条件に 1 つ足して満たす（`idle_play_any_kind`・集合を作らない読み）。`idleplay` がオフのときと同じく、タイマーの頼みを 1 つも立てない。C だけがオンの間も同じ。
4. **案の絵が分け合う部品**: 乱数の引き方・字の升（Vim の 1 文字）・進みの割り算を `IdlePlayParts.hpp` の 1 か所に置き、B と A が同じ物を読む（ARC-001）。A の絵は `IdlePlayInk.cpp`。名前を行に詰めた並び（行の始まりの名前の番号）は名前の数 ＋ 1 行のうちに繰り返すので、その周期で割って任意の frame の行を閉じた式で引く（10 時間後の frame も直に問える）。

## 追補（2026-12-07・#2205 段 3 の現物）

段 3（C「ほどけて組み直る」）で、元の文に書いていなかった形を 6 つ置いた。元の決定は改めない。1 と 2 は設計席の受理を待つ（下の「段 3 で決めてほしい事」）。

1. **C の 1 周と「元の起動画面に戻る」**: C の絵は 760 frame（約 12.7 秒）の周の閉じた式で、周の始めの 60 frame で veil と home の字が濃くなり、650 frame から 50 frame で両方が薄れ、700 frame から周の終わりまでは veil 0・字 0（＝演出の無い起動画面そのもの）。決定 6 の「C は 100」は C の veil の上限で、周の中の濃さは C の絵が `scene.veil` に入れる（入口 `idle_play_scene` は A と B にだけ `idle_play_veil_percent` を置き、どの案にも始まりの濃くなりと止めた後の薄れを掛ける）。周の値は動く案のページの C の値を写した。
2. **§10 の「C の字体」**: 飛び立つ前の 1 字を起動画面の書式で描く形は採らず、home の字は本文の書式で本文の升に並べ、起動画面とは veil の濃さで入れ替える（周の始めと終わりの 50〜60 frame の重ね）。`IdleGlyph` に書式の欄を足さない。起動画面の字（比例の字体）と home の字（等幅の升）は位置が少しずれるので、入れ替わりの間に字体と字の間が替わって見える。
3. **home を作るのは renderer**（追補 5 の続き）: `draw_idle_play` が `core::start_screen_layout` の題の欄と一覧の行の項目の欄（`StartRowLayout.label`）を、ui の `idle_play_home`（`IdlePlayHome.hpp`）で本文の欄の左上を原点にした升の固定小数へ割る（縦は 1 行の高さを欄の上下の中央に置く）。毎 frame 作り直すので、窓の大きさや DPI が替わっても次の frame から新しい配置に乗る。A と B は今も home を読まない。
4. **格子の外の home**: home が格子の外（上・左・下）の行は C が描かない。行の字は home から右へ、格子の右に入る字までを描く（入らない字は描かない・`idle_cells` の上限）。漂う先は字の幅を右に残した升に留め、表の波の揺れも格子の中で切る。
5. **「解読」と分け合う部品**: 乱れた字の表（採用案 2026-11-16-finder-look の半角カタカナ・数字・記号の 44 字）と「左から戻る順の閾値」（`decode_reveal_delay`・位置に比例した遅れ）を core の `DecodeNoise.hpp` の 1 か所に置いた（§9 の段 3 のとおり、先に入る C が置く）。探して見る面の `finder_noise`（ADR 0189 の決定 6・P3）は後から同じ物を読む。乱れた字の濃さは採用案の「解読」の 55% に合わせ、色は `text`（`gutter` は使わない・決定 6 の色は text と accent だけ）。
6. **漂いの揺れ**: 三角関数の代わりに、4 分の 1 周の 17 点の正弦の表を線形に補う `idle_wave`（`IdlePlayParts`）を置いた（決定 4 の「表の線形補間」）。
7. **乱れた字の表と CNF-016**（2026-12-08・独立レビュー m2・設計席の裁定）: 乱れた字の表は CNF-016 の許した場所（`eng/conformance-rules.json` の `uiTextLiteralAllowedPaths`）に `src/core/DecodeNoise.hpp` を名指しで足し、半角カタカナはそのまま書く（UTF-8 のバイトの書き方で字句の検査を避けない）。訳は、表の字は画面の文ではなく飾りの字の資料で、言語ごとに訳す物でもないため（`ui_text` の表に入れる物ではない）。

### 段 3 で決めてほしい事（設計席・hide）

- 追補 1 の周の終わりに元の起動画面を見せる形（動く案のページのとおり）でよいか。決定 6 の「C は 100」を「上限 100・周の中で上下する」と読んだ。
- 追補 2 の字体（起動画面の書式で描かない・重ねて入れ替える）でよいか。描くなら `IdleGlyph` に書式の印を足し、painter が起動画面の書式（`start_title_format_` `explorer_format_`）でも字組みを作ることになる。
- 速さと寸法（1 周 760 frame・離れるのに 100 frame・戻るのに 76 frame・左から右まで 110 frame の遅れ・accent は 22 frame・揺れは横 0.9 升 / 縦 0.5 行）は動く案のページの値を写した。hide の試用で見る点。

## 追補（2026-12-09・#2205・演出だけが進む frame は窓の絵の写しの上に描く）

- 状態: 提案（設計席 2026-12-09・hide の指示「ADR に触ってよい」2026-12-08。受理は実機の前後の CPU と独立レビューで）
- 文脈: 実測（2026-12-08・`out/reports/done-2205-idle-cost.md`）で、演出の合図 1 回（約 720〜770 µs）の 75〜80% は「窓の全部を D2D で描いて present する」費用で、演出の絵そのものは 5〜14% だった。演出の間に変わるのは本文の帯の中の演出だけで、タイトルバー・タブ・ステータスバー・起動画面の行は同じ絵を毎回描き直している。

### 決定

1. **演出だけが進む frame は、演出の無い窓の絵の写しを描く先へ写してから、`IdlePlayPainter` を重ねる。** 写しは ui の 1 型 `FrameBackdrop` が持つ `ID2D1Bitmap1` 1 枚（描く先と同じ画素形式・alpha・DPI・大きさ）。決定 6 の「起動画面の後に `IdlePlayPainter` の 1 層」は絵としては変わらない（下に在る物が、描いた命令か、その写しかの違いだけ）。
2. **写しを使ってよい frame を決めるのは ui の純関数 1 つ。** 「この描き直しを起こしたのは動きの合図（`CaretMotionTick`）で、キャレットの動きも粒も生きておらず、frame に演出が在る」ときだけ（`WindowTimer.hpp`・`caret_motion_tick_wanted` の隣）。それ以外の描き直し（ほかのどの意図でも・大きさ・DPI・device の作り直し）は、**写しを捨ててから**今の道で全部を描く。frame の中身を比べて決めない（比べる所を増やさない）。
3. **写しを作るのは、決定 2 の frame で写しが無いとき。** 今の `draw` と同じ命令の列を「演出なし」で写しへ 1 回描き、続けて同じ frame の中で写しを写して演出を重ねる。写しを作る回は、幕が隠し切る frame でも起動画面を描く（写しは後の薄い frame の下地にもなる）。**写しが持つのは窓の層だけ。** 演出の上に来る重ね物（面・補完・タブの札など）は、写しに入れず、演出の後に毎回描く（全部を描く道と同じ順）。
4. **写すときは alpha ごとそのまま写す**（窓は地が透ける所を持つ・混ぜない）。写しを通した frame と通さない frame は 0 画素差（試験で縛る）。
5. **写しを作れない（大きさが device の上限を超える・`CreateBitmap` の失敗）ときは、今の道で全部を描く。** 知らせにしない・描画の失敗（`RenderFailure`）にしない。2026-12-08 の「幕が隠し切る frame は起動画面を描かない」はこの道のために残す。
6. **写しを捨てる所**: 決定 2 に当たらない描き直しの入口・演出が無い frame・大きさと DPI の変更・device lost の作り直し・renderer の解放。持つのは演出の間だけで、大きさは窓の画素 × 4 バイト。
7. **変えない物**: 毎 frame の仕組みは `WindowTimer::caret_motion` の 1 本・絵は core の純関数・`Present(0, 0)` と swap chain と DirectComposition の作り（ADR 0007 / 0132。back buffer は毎回全部が正しい絵・本窓に結ぶ物は増やさない）・`BodyTextLayouts` `PaletteRowLayouts` `write_status` の保持（写しをそこへ入れない）・速さのゲートの 8 本・見た目（画素）。
8. **採らなかった形**: `Present1` の dirty rect（D2D は窓の全部を描くままで、減るのは合成の一部だけ）・帯だけを描き直す（flip model の back buffer に前の絵が残る事に頼る）・演出を別の DirectComposition の visual に分ける（swap chain がもう 1 つ要り、大きさ・DPI・device lost・覆いの子窓の道が 2 本になる・ADR 0132 の近く）。写しの形で足りなければ、実測の後に改めて考える。

### 残る穴

- 決定 2 は「動きの合図が、演出のほかに frame の何も変えない」事に頼る。将来、合図の frame で演出のほかの欄を変える物が入ると、写しの古い絵が出る。application の試験（演出の間の `CaretMotionTick` の前と後で、frame の演出のほかの欄が変わらない）で縛る。
- 写しを作る回は 1 frame が約 2 倍の費用になる（演出の始まりと、合図でない描き直しの後の 1 回ずつ。`AutosaveTick` は 30 秒おき）。

### 強制（この追補の分）

| 決まり | 守り方 | 状態 |
|---|---|---|
| 写しを使う frame の判定は純関数 1 つ | `nib_window_tests --idle-play`（表のとおりの真偽・16 行の `frame_backdrop_wanted`） | **active** |
| 積んだ描き直しの理由の合わせ方（1 つでも other なら other・`InvalidateRect` の成否と `paint_pending_` に依らない） | `nib_window_tests --idle-play`（`merged_cause` の 4 通りと、前の WM_PAINT の後の最初の積みの 2 通り） | **active** |
| 写しを通した frame と通さない frame が 0 画素差（A・B・C・幕が薄い / 隠し切る・透ける所が透明に戻る） | `nib_window_tests --idle-play`（WARP と WIC の 2 つの面・明るい / 暗い配色・答えに無い不透明な色で埋めた描く先に、題と起動画面と帯と札の模型の窓を `FrameBackdrop` で描く） | **active** |
| 合図でない描き直し・大きさ・DPI で写しを捨てる / 作れなければ全部を描く | `nib_window_tests --idle-play`（`FrameBackdrop` の作った回と捨てた回: 頼まれない・最初・使い回し・合図でない描き直し・大きさ・DPI・上限超え・大きさ 0・解放） | **active** |
| 演出の間の `CaretMotionTick` は frame の演出のほかの欄を変えない | `nib_tests --idle-play`（通常・Vim・タブの札を出したままの 3 つ。`EditorFrame` の全部の欄の名前を分解で縛り、欄が増えればコンパイルが落ちて比べの見直しを迫る） | **active** |
| `EditorWindow` が積んだ理由と演出の有無で `prepare_frame` を呼び、renderer が判定と写しを使う配線 | 無し（窓を作る試験が無い） | planned |
| `Direct2DRenderer` の本物の層の順（窓の層 → 演出 → 重ね物）で写しの道と全部の道が 0 画素差 | 無し（窓を作る試験が無い。試験は同じ順の模型の窓） | planned |

## 強制

| 対象 | 状態 |
|---|---|
| 絵が種と frame の番号から決定的に決まる・格子の外に出ない・上限 | **active**（B と A は `nib_tests --idle-play-scene`・#2205。A は始まり・途中・溜まった行の薄れ・10 時間後の frame・格子の大きさの違い・入口の濃くなりと戻りの行がある。C は同じ scope に、格子の中と上限（80×24 から 1×1・10 時間後）・空の格子・行なし・空の名前・格子の外の home・周の始まり（何も描かない・離れる前は home）・途中（隠し切って漂う）・全部の字が home へ戻る frame・周の終わりが演出の無い起動画面と同じ（veil 0・字 0）・戻る順は左から・着いた先頭だけ accent・乱れた字・全角と幅 0 の字・種・小さい格子・入口の veil 100% と止めた後・veil の折り返しが 1 周に 1 回、の行がある・段 3） |
| オンの案の集合 → 選ぶ案（1 つならその案・2 つ以上なら同じ案を続けない・0 なら始めない・同じ種なら同じ案） | **active**（core は `nib_tests --idle-play-gate`、controller は `nib_tests --idle-play`・#2205 段 2・3。3 つともオンで前の案を除き 3 つとも出る行、C だけがオンなら毎回 C の行もある） |
| C の veil が 100% で起動画面を隠す・行の home の割り方 | **active**（`nib_window_tests --idle-play` の C の途中の frame の画素が明るい配色と暗い配色の `background`・`idle_play_home` の行と題と升の大きさの違い・#2205 段 3）。renderer が配置からこの関数を呼ぶ配線は **planned**（窓を作る試験が無い） |
| A の色が配色のトークンに従う | **active**（`nib_window_tests --idle-play` の雫の尾の画素が、明るい配色と暗い配色のそれぞれの `accent` と一致・#2205 段 2） |
| 同じ番号の合図 10 回で始まり、`open` でない値・場面でない所・オフでは始まらない | **active**（`nib_tests --idle-play` `--idle-play-gate`・#2205。場面でない所は、本文の在るタブ・split（縦・横）・設定の面・右クリックのメニュー・`:` と `/` の入力行・通常モードの検索の行・Ctrl+P の面（印なし・`#` `@` `/` `:` `?`）の行がある。比べの相手として、何もしない起動画面が通常と Vim の両方で始まる行もある。変換・録画・全面プレビューは `start_screen_shown` の 1 本に載り、演出の試験には行が無い） |
| 止めた鍵が入力として届く・本文の帯の押しは捨て、ほかの所の押しは効く | 鍵は **active**（`nib_tests --idle-play`）。点 → 捨てるかの規則は **active**（`nib_window_tests --idle-play` の `idle_play_swallows`・帯の中と縁・タブの帯・エクスプローラーの面・帯の外・離しと動きとホイール）、窓の押しの入口がそれを呼ぶことは **planned**（窓を作る試験が無い・#2205） |
| `IdlePlayTick` が歩き・知らせ・変換・録画・undo を動かさない | **active**（`is_signal` の 1 本に載る・`nib_tests --background-work` の歩きの行と、`WorkCompleted` と同じ場面（知らせ・Vim の報せ・面の入力と選び・変換・Vim の待ち・録画・`.`・undo の単位）で表示値を変えない行・#2205） |
| オフならタイマーの頼みを 1 つも立てない | **active**（`nib_tests --idle-play`・#2205） |
| 窓がオフのときタイマーを張らない・止まった後に動きのタイマーが外れている | 一部 **active**（`nib_window_tests --idle-play`: 表に出ない message-only の窓で、頼みが無ければ放置のタイマーを張らず、start で張り、stop で外す・動きのタイマーを張っておくかの規則 `caret_motion_wanted`。オフで頼みが立たないことは `nib_tests --idle-play`）。`EditorWindow` が描いた frame から `idle_play_shown_` を置いてこの規則を呼ぶ配線は **planned**（窓を作る試験が無い・#2205） |
| 待機の CPU が今と同じ（数字） | **planned**（道具 `eng/idle-play-cpu.py` は #2205 で作った・測るのは設計席で、窓を最前面に出すので施主の了承の後） |
| core と application が時計・乱数・OS に触れない | **active**（ARC-003 / ARC-007・`eng/symbols.py --require core application`） |
| `GetLastInputInfo` を `src/adapters/win32` の外に書くと落ちる | **active**（`eng/conformance-rules.json` の `nondeterministicNames`・ARC-007・#2205） |
| 閉じた選択肢（`IdlePlayKind`・`IdlePlayGate`・`IdleTint`・`IdlePlayTimer`・`WindowTimer`・`EditorFeature`）の分岐に `default` を書かない | **active**（CPP-002・`-Wswitch` と conformance） |
| 設定の面の文は `ui_text` の 3 列 | **active**（CNF-016） |
| 演出の色は `Palette` のトークンだけ（ui に色のリテラルを書かない） | **active**（`nib_window_tests --idle-play` の画素が配色の `background` と `accent` の値と一致・#2205。字句の検査は無い） |
| 8 本のゲートの不変 | **active**（QLT-014・速さに関わる PR） |

## hide の答え（2026-12-07）

hide の言葉:「ペン先はもっと小より少し小さく。あとは全部推しで」。

1. 設定の持ち方は**甲**（`features=` の名前 4 つ・決定 7）。乙は採らない（却下した選択肢）。
2. ペン先の大きさは**本文の 1 行の高さの 1.0 倍**（`idle_nib_height_percent` は 100・動く案のページの「もっと小」の 1.2 倍より少し小さく）。橙の線は 2 DIP。
3. 長く出したままの上限は**置かない**。モニターの電源が切れた合図（`WM_POWERBROADCAST` の `GUID_CONSOLE_DISPLAY_STATE`）で止める事を段 1 の始めない条件に足せるかは、段 1 の実装の席が確かめる。
4. 始まるまでが 5 分〜5 分 30 秒になる事と、電池・リモート・全画面に替わってから止まるまで最大 30 秒かかる事は**これでよい**（30 秒おきの 1 本のタイマー）。
5. 組（速さ優先 / おすすめ / 全部オン）は `idleplay` を触らない。切りたい人は `:set noidleplay` か設定の面で切る。

### まだ決まっていない事

- 起動画面を薄くする濃さ（`idle_play_veil_percent` の仮の値 75）。段 1 の実機の試用で hide が見る。
- 動きの速さの細部（段 1 の実機の試用で hide が見る）。

## 設計席の裁定（2026-12-07）

- 組の決まり（ADR 0170 の決定 5 と追補 3）は改めない。`FeatureCost` に欄を足さない（決定 7.1・却下した選択肢）。
- 待機の CPU を測る道具は段 1 の PR で作る（決定 8）。
- `GetLastInputInfo` は段 1 の実装の PR で `nondeterministicNames` に足す（強制の表）。
- 種を入力の番号から作る事を受理する（決定 3）。
- 段 1 は split の間は数えない（決定 3・残る穴）。

## 結果

得られるもの: 起動画面を放置したときだけ、Nib の物（ペン先・橙の線・本文の字の格子・いま出ている名前）で出来た演出が出る。打鍵とマウスの動きの道には処理が乗らず、演出が無い間に Nib の側から起きる物は 30 秒に 1 回の合図だけ。絵は種と frame の番号で決まるので、試験が任意の frame を値で縛れる。動きの loop は今の 1 本のまま。

失うもの: 起動画面が出ている間、30 秒おきに OS を 4 つ読む（最後の入力・電源・通知の状態・リモート）。`CaretMotionTick` の欄が 1 つ増え、`follow_caret_motion` が 3 つ目を見る。adapter に port が 1 つ増える。`EditorFeature` と `feature_costs` と `UiMessage` に行が増える。

## 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| 鍵・マウス・窓の出来事ごとに 5 分のタイマーを掛け直す | 打鍵と `WM_MOUSEMOVE` の道に `SetTimer` が乗る（D67・CLAUDE.md の「マウスの動くたびに通る所」）。OS が既に数えている最後の入力を 30 秒おきに読めば、どちらの道にも何も足さない |
| 入力のたびに ui か controller が「世代」の整数を進める | 足すのは整数の加算 1 つだが、マウスの動きの道に 1 行乗り、進める所を入口ごとに書き漏らす。OS の番号は漏れない |
| 5 分のタイマー 1 本だけ（発火のときに番号を見る） | 始まるまでが 5〜10 分にばらつく（入力の直後に発火すると次は 5 分後）。30 秒刻みなら 5 分〜5 分 30 秒 |
| OS のスクリーンセーバー（`.scr`）として登録する | Issue の「やらないこと」。起動画面の上の遊びで、OS の設定と別のプロセスを持たない |
| 時刻から絵を決める（経過の実数をそのまま式に入れる・`<random>` を時刻で種にする） | 試験が決定的にならず、core に時計と乱数が入る（ARC-007）。種は合図が運び、frame の番号は経過から割った整数 |
| 描いた回数（vsync）で frame の番号を進める | 144 Hz の画面で速くなる。今の動きの loop は時計の経過を運ぶ形で、回数を数える口が無い |
| 案ごとに別の animation の loop（タイマー）を持つ | 第 2 の経路（ARC-001）。止め方・見えていない窓の扱い・renderer の作り直しを案ごとに書き直すことになる |
| 演出の状態（雫の列・溜まった行）を frame ごとに進めて覚える | 状態が controller か renderer に住み、途中の frame を試験が直に問えない。合図が 1 つ落ちると絵が変わる |
| 演出の字を `BodyTextLayouts` か起動画面の保持に入れる | 本文の文字組みの保持は「現在 / 直前の frame と最後の入力行」の決まり（ADR 0114）で、1 字ずつの層を入れると捨て合う |
| 絵を application が作って frame に載せる | 格子（本文の升の数）と起動画面の行の位置は renderer の配置で決まる（鍵の枠の幅を測る）。粒と同じく、renderer が core の純関数を呼ぶ |
| `FeatureCost` に欄（`idle_cost`: 打鍵には足さないが待機で CPU / GPU を使う機能）を足し、「速さ優先」の組だけが `idleplay` を切る | 組は「測った打鍵の増分」で決まる（ADR 0170 の決定 5 と追補 3）。その決まりを演出 1 つのために広げない（設計席の裁定 2026-12-07）。切りたい人は `:set noidleplay` か設定の面で切る |
| D「格子の生き物」・E「蛍」も作る | hide が選ばなかった（D135） |
| 始めない条件を application が port で読む | application に OS の様子の読みが入り、打鍵の道から呼ばれない保証を契約で足すことになる。ui が合図に 1 値で載せれば、application は値を見るだけ |
