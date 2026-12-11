# 機能の速さの費用 — 設定の面の段の根拠（ADR 0170）

設定の面（#1016）が機能の行に出す「速さへの影響」の段（なし / 小 / 中 / 大）は、この文書の表に行がある機能だけが持つ（[ADR 0170](../adr/0170-settings-modal-lists-features-with-measured-speed-cost-tiers.md) の決定 2 と 2026-11-18 の追補 3）。行の無い機能はスイッチだけで、段の印を出さない（推測の段を出さない）。

- 段は core の `tier_of(増分, 基準)` が機械で決める。基準は `reference_single_key_us = 641`（`eng/perf-reference.json` の `key-to-frame-single` の採用値 0.641 ms）。境は基準に対して +1% 未満 none・1〜5% low・5〜20% medium・20% 超 high。裏で CPU・メモリ・子プロセスを使う機能（表の `background`）は high。
- 下の表の「機能」「ベンチ」「1 打鍵の増分 µs」の 3 列は `src/core/FeatureCosts.hpp` の `feature_costs` の `name` `bench` `single_key_delta_us` と同じでなければならない。照合は `eng/conformance.py` の CNF-015（ベンチが `eng/measure-speed.py` の `OPTIONAL_BENCHES` に在ることも見る）。数字を変えるときは表と同じ PR で変える。
- 数字は既存の記録から写したもので、この文書のために測り直していない。どれも「採用値に対する見込み」で、使う人の機械の実測ではない。

| 機能 | ベンチ | 1 打鍵の増分 µs | 測った日 | 機械 | 元の数字 | 出典 |
|---|---|---|---|---|---|---|
| matchparen | matchparen-single-key | 17 | 2026-11-04 | 設計席の機械（CPU 20 論理コア・負荷 8%・Release） | 15 run × ABBA の本測定で `matchparen-single-key` の中央値が組 1 で 0.578 → 0.595 ms（+17 µs）、組 2 で 0.600 → 0.612 ms（+12 µs）。大きい方の +17 µs を写した（どちらでも段は low） | [quality-day-2026-11-04.md の §7.1](quality-day-2026-11-04.md) |
| lsp | lsp-single-key | 200 | 2026-11-03 | 設計席の機械（Release・替え玉 `nib_fake_language_server`・各 1 回 `--record`・基準値にしない初回の参考値） | `lsp-single-key` 1.307 ms と `key-to-frame-single-cpp` 1.110 ms の差 +0.20 ms（drawn の +0.18 は波線と右端の件数）。子プロセスを使うので段は high（background） | [quality-day-2026-11-04.md の §1（11-03 の夜のゲート）](quality-day-2026-11-04.md) |

## 行の無い機能（段の印を出さない）

| 機能 | 理由 |
|---|---|
| minimap | オフの A/B（2026-11-11・ADR 0171）は差が計測の分解能の外。オンの費用（`minimap-single-key` `minimap-burst-200`）は基準値が無く、試用の後に採る（ADR 0171 の「強制」） |
| wrap・guide・autoindent・explorer・easymotion・start_screen | 1 打鍵の増分を測った記録が無い |
| syntax | 文書ごとの値で設定の面に載せない（決定 4） |
| caretmotion | オフの道の増分は設定の欄 1 つを読むだけ。動いている間だけ frame を出すので、オンの費用は打鍵の基準に混ぜず別の基準で扱う（ADR 0192 の決定 7・D60 の考え方）。試用の後に採る |
| caretsparks | オフの道の増分は打鍵の道の真偽 1 つの読みと、描く側の設定の欄 1 つを読むだけ。粒が生きている間（1 打鍵から 420 ms）だけ frame を出すので、オンの費用は打鍵の基準に混ぜず別の基準で扱う（ADR 0192 の追補・#1979）。試用の後に採る |
| indentguides | オフの道は `features=` の真偽を 1 つ読むだけで欄を作らない（ADR 0193 の決定 6）。オンの費用は任意のベンチ `indentguides-single-key` で設計席が測ってから、この表に行を足す（測るまで段の印なし・ADR 0170 の追補 3） |
| list | オフの道は `features=` の真偽を 1 つ読むだけで欄を作らない（ADR 0193 の決定 6）。オンの費用は任意のベンチ `list-single-key` で設計席が測ってから、この表に行を足す（測るまで段の印なし・ADR 0170 の追補 3） |
| bracketcolors | オフの道は `features=` の真偽を 1 つ読むだけで欄を作らない（ADR 0193 の決定 6）。オンの費用は任意のベンチ `bracketcolors-single-key`（`matchparen-single-key` と同じ文書と試行で、その差が増分）で設計席が測ってから、この表に行を足す（測るまで段の印なし・ADR 0170 の追補 3） |
| ghosttext | 補完の面が閉じている間は何も読まない（ADR 0200 の決定 10）。面が出ている frame だけが `features=` の真偽を 1 つ読み、オンなら行末に字組みを 1 つ重ねる。オンの費用は任意のベンチ `completion-ghost-single-key`（替え玉のサーバーで面を出した 1 打鍵・同じ試行でオフの `completion-face-single-key` との差が増分）で設計席が測ってから、この表に行を足す（測るまで段の印なし・ADR 0170 の追補 3） |
| idleplay | 打鍵の道には何も足さない（起動画面を出していない間はタイマーも張らない）。起動画面が出ている間だけ 30 秒おきの合図が `features=` の真偽と OS の最後の入力の番号を読み、演出の最中だけ 10 ms の動きの合図で frame を出す（ADR 0203 の決定 7.1・#2205）。費用は打鍵の基準ではなく CPU 時間で見る（`eng/idle-play-cpu.py`・測るのは設計席）ので、この表に行を足さない |
| idleplay_ink・idleplay_pen・idleplay_unravel | どれを出すかの選び（ADR 0203 の決定 7.1 の甲・#2205 段 2。C の絵は段 3 で、起動画面の字を全部 1 字ずつ描くので演出の最中の 1 frame は A・B より重いが、最中だけの費用で打鍵の道とは別）。読むのは演出を始める 30 秒の合図の 1 回と、起動画面が出ている間の意図の出口（`idleplay` と同じ所で真偽を読む）だけで、打鍵の道には何も足さない。費用は `idleplay` の行のとおりで、この表に行を足さない |
| clipboard | 自分の鍵（`clipboard=unnamed` / `clipboard=`・settings.v8）。打鍵の道には何も足さない。読み書きするのは Vim のレジスタの鍵（`y` `d` `x` `c` `p` など）の前後だけで、本物のクリップボードを触る費用は打鍵の基準に混ぜない（ADR 0051 の 2026-12-09 の追補・#2232） |
| dragdrop | 打鍵の道には何も足さない。本文の 1 回目の押しで `features=` の真偽を 1 つ読み、選択の上を押して動かしている間だけ落とす位置を引く（#2186 の段 1）。費用は打鍵の基準に表れないので、この表に行を足さない |
| snippettab・snippettabvim | 打鍵の道に足すのは、通常モードの Tab（`ShiftIndent`）の 1 分岐（読んだスニペットが無ければ抜ける）と、Vim の鍵の入口の既存の分岐の条件 1 つ（読んだ物があって `snippettabvim` がオンのときだけ言語の入口へ回す・使っていない人の鍵の道は今までどおり・ADR 0205 の決定 8）。スニペットのフォルダを読むのは補完の面が最初に開くとき（言語サーバーの文書で打った字で開く面を含む）と F1 の読み直しだけで、Tab では読まない（決定 5・言語サーバーの無い打鍵は契約 `verify_quiet_paths`）。費用は打鍵の基準に表れないので、この表に行を足さない |
| snippets | 打鍵の道に足すのは真偽 1 つの読みだけ（`replace`・`apply` の出口・Vim の鍵の入口・強調の範囲・`deliver_vim_key`・`map` の待ちを流す所・IME の確定の 7 か所）。補完の確定で `features=` の真偽を 1 つ読み、穴埋めの途中だけ編集ごとに場所の列（最大 64）を写して意図の出口でキャレットを照らす（ADR 0200 の 2026-12-11 の追補・#2258）。費用は打鍵の基準に表れないので、この表に行を足さない |
| autoimport | 打鍵の道には何も足さない。読むのは補完の答えを面の列に足す所（オフなら追加の編集を持つ候補を外す）と確定の 1 回だけで、確定のときだけ追加の編集を検査して本体と 1 つの置き換えに組む（ADR 0200 の 2026-12-11 の追補・段 3 の自動の import・#2266）。費用は打鍵の基準に表れないので、この表に行を足さない |
| quicksuggest・quicksuggestvim | 言語サーバーが running の文書の打鍵の道だけで読む（オフの道には何も足さない・ADR 0200 の決定 10・D60）。語の頭の 1 打鍵だけがキャレットの手前 64 バイトの窓とキャレットの行の字句器を読み、要求を 1 通出す。オンの費用は任意のベンチ `lsp-quick-suggest-key`（`lsp-single-key` と同じ替え玉と文書・同じ試行でオフの `lsp-quick-suggest-off-key` との差が増分）で設計席が測ってから、この表に行を足す（測るまで段の印なし・ADR 0170 の追補 3） |

行を足すときは、任意のベンチ（`OPTIONAL_BENCHES`）で測った A/B の記録（日・機械・数字）を品質の記録に残し、その行をここに写して `feature_costs` の同じ行の `single_key_delta_us` と `bench` を埋める。
