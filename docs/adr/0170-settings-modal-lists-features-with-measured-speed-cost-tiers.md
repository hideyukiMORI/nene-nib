# ADR 0170 — 設定モーダルは機能のオン・オフを一覧にし、速さへの影響の段は測った数字から機械で決める

- 状態: 受理（施主決定 D68・FR-028・2026-10-28「ほぼ推し」。実装は S2〜S3 の席（言語の仕組み・ADR 0123 の改訂の後）・見た目は `docs/design/2026-10-28-settings-features.html` を採用（2026-10-28 夕・hide「設定画面全て推し」）・受理は D41 の形）
- 日付: 2026-10-28
- Issue: #1016・計画 `docs/plans/2026-10-28-settings-modal-speed-costs.md`・前段 #438 / #454（設定画面の案 `docs/design/settings/settings-proposal.html`）
- 規則: FR-028、ARC-001 / ARC-003 / ARC-004 / ARC-009 / ARC-011、CPP-002 / CPP-005 / CPP-011 / CPP-012、QLT-010 / QLT-014、ADR 0020 / 0079 / 0114（設定の版と移行）/ 0078（操作の表）/ 0123（表示言語・改訂）/ 0138（任意のベンチ）/ 0150（面の行の layout の保持）

## 文脈

D67 で機能が 20 本近く増える。hide の要望は「どの機能がどれだけ速さを犠牲にするかを一覧で見せ、初心者でも速さの状態を管理できる」こと。Nib には設定の版の移行（v3）・操作の表・任意のベンチの仕組みがあり、設定画面は案だけ（#454）。

## 決定

1. **機能の表は core の 1 つ。** `EditorFeature`（閉じた enum・`matchparen` `commentary` `surround` `autopairs` `completion` `change_marks` `indent_guides` `yank_flash` `trailing_space` `strip_whitespace` `todo_marks` `color_swatches` `explorer` `easymotion` `minimap` `start_screen` `lsp` `syntax` `markdown_preview` `wrap` `guide`・既存の `:set` の値もここに畳む）と `feature_costs`（`constexpr` の表・`EditorFeature` の宣言の順・行が欠けたらコンパイルが落ちる）: `FeatureCost{EditorFeature feature; bool default_on; std::uint16_t single_key_delta_us; std::string_view bench; UiMessage name; UiMessage description;}`。文は `ui_texts`（ADR 0123 の改訂）から引く。
2. **段は機械で決める。** `CostTier tier_of(std::uint16_t delta_us, std::uint16_t base_us) -> {none, low, medium, high}`（純関数・境は基準の 1 打鍵に対して +1% 未満 / 1〜5% / 5〜20% / 20% 超）。裏で CPU・メモリ・子プロセスを使う機能（`lsp` `minimap` の bitmap・全文検索）は表の `background = true` で段を `high` に上げる。`single_key_delta_us` は機能の PR が任意のベンチ（`bench` の名前・`eng/measure-speed.py` の `OPTIONAL_BENCHES` に在ること・CNF-015）で測った値で、`docs/quality/feature-costs.md` に測った日・機械・数字を書く。表に無い機能はスイッチに載らない（網羅性）。推測の段は出さない。
3. **設定 v4 の鍵の集合（1 回で決める・ADR 0123 の改訂の決定 7）。** `version=4`・既存 5 鍵（`colorscheme` `font_family` `font_size` `guide` `wrap`）・`ui_language`（ADR 0123）・`lsp`（ADR 0160）・`explorer` `root`（ADR 0162）・`features=<名前,名前,…>`（オンの機能の名前の列・ASCII・表の順・既定は表の `default_on`）・`lsp.<language>.command`（ADR 0160・0 行以上）。`guide` `wrap` は互換のため鍵のまま（`features` には入れない・読む側で同じ `EditorFeature` に写す）。v4 不在時は v3 を読み、既定を補う。最初に v4 が要る PR（LSP L0c か エクスプローラー E2 か 言語 T1 の早い方）がこの鍵の集合で v4 を定義し、後の PR は欄を使う。
4. **`:set` は表から作る。** `:set <名前>` / `:set no<名前>` / `:set <名前>?` を `EditorFeature` の名前（表の `name` の ASCII・`feature_name_of`）から 1 本で生成し、Ctrl+P の `:` の候補も同じ表から（名前の別表を書かない・ADR 0078 の形）。既存の `wrap` `guide` `syntax` `hlsearch` `incsearch` の `:set` はそのまま（`syntax` と `hlsearch` `incsearch` は文書 / Vim の値で設定ではないので `features` に入れない・表には `syntax` だけ「設定に入れない」の印で載せる）。
5. **モーダル。** 操作 `open_settings`（名前「設定」・鍵 Ctrl+,・F1 の一覧）で開く。#454 の案の土台（字体・大きさ・配色・案内・折り返し・言語）の下に「機能」の節: 上に要約の 1 行（「いまの設定での 1 打鍵の見込み: 0.64 ms ＋ 小 × 2 ＋ 中 × 1」・基準値は core の定数 `reference_single_key_us`（`eng/perf-reference.json` の `key-to-frame-single` の採用値を写す・機械ごとの実測は読まない・「見込み」と書く）と、中以上でオンの機能の名前）・3 つの組のボタン（速さ優先 = `none` だけオン / おすすめ = `low` までオン（既定）/ 全部オン）・機能の行（スイッチ・名前・段の印（none = 無し・low = `muted` ●・medium = `accent` ●●・high = `error` ●●●）・説明）。Tab / 矢印で移り Space で切り替え・Esc で閉じて保存（取消は `Ctrl+Z` 相当の「元に戻す」ボタン）。IME は閉じる。面の行の描画は `PaletteRowLayouts` の保持。色のトークンは足さない。
6. **保存。** 閉じるときに 1 回 `persist_settings`（v4）。失敗は 1 行の知らせ（ADR 0114 の規則）。切り替えは即時に反映（frame を作り直す・`lsp` はサーバーの起動 / 停止・`explorer` は面の出し入れ）。
7. **契約。** core: `--feature-costs`（表の網羅性・`tier_of` の境・`features` の読み書き・名前の往復・`:set` の生成・v4 の移行 v3 → v4 と既定）・CNF-015（`bench` の名前が `OPTIONAL_BENCHES` に在る・conformance）・`docs/quality/feature-costs.md` の行と表の一致（conformance・数字の照合）。application: `--settings-modal`（組の 3 つ・要約・切り替えの即時反映・保存 1 回・失敗）。ui: `nib_window_tests` の画素と `eng/verify-window.py --settings`。
8. **費用。** モーダルは開いているときだけ描く。要約は表の和 O(機能の数)。本文の打鍵の道に分岐を足さない。
9. **限界（後続）。** 実測の数字をその機械で測って見せる（今は採用値の見込み）・組の自作・機能ごとの詳細の設定（autopairs の対・minimap の幅）・英語以外の文（ADR 0123 の T3）。

## 強制

- 表の網羅性と `bench` の存在（CNF-015）: **active**（`eng/conformance.py` の `feature_cost_checks`・反例は `tests/conformance` の `FeatureCostChecks`・表の宣言の順は core の consteval の照合・#1828）。
- `docs/quality/feature-costs.md` と表の一致: **active**（同じ `feature_cost_checks`・#1828）。
- core と application の契約（`nib_tests --feature-costs` `--settings-modal`）: **active**（CTest の `nib_unit` と `nib_unit_scopes`・#1828）。
- 面の配置と当たり（`nib_tests --settings-panel`）と、面の画素と鍵の表（`nib_window_tests --settings-panel`）: **active**（CTest の `nib_unit` `nib_unit_scopes` `nib_window`・#1836）。
- 実機の窓での検査（決定 7 の `eng/verify-window.py --settings`）: **planned**（未実装。窓を最前面に出す道具なので施主の了承の後）。
- 8 本の速さ: **active**（QLT-014）。
- 設定の版の移行の規則（ADR 0114）: **active**。

## 結果

得られるもの: 機能のオン・オフと速さの影響が一画面で分かり、組で一括に切り替えられる。`:set` と面が同じ表から出るので名前がずれない。
失うもの・残る穴: 段は「採用値に対する見込み」で、その機械の実測ではない（明示する）。段の境は固定（設定にしない）。

## 却下した選択肢

| 選択肢 | 却下の理由 |
|---|---|
| 段を設計席が手で書く | 推測の段は hide の要望に反する。機械で測った数字から決める |
| 起動のたびにその機械で測る | 起動が遅れ、揺れで段が変わる。採用値の見込みで足りる |
| 機能ごとに別の設定ファイル | ADR 0114 の 1 ファイル 1 版の形を崩す |

## 追補（2026-10-29・#1041）: 決定 3 の鍵に `ignorecase` `smartcase`

v4 の鍵の集合に `ignorecase=on|off` と `smartcase=on|off`（Vim の既定のオフ・`features` の後ろ・`lsp.<language>.command` の前）を足す。v4 は未公開なので版は上げず、v4 では必須（ほかの v4 の鍵と同じ厳密な読み）・旧版に在れば未知の鍵として拒否・旧版からはオフを補う。変えるのは `:set ic` `noic` `ic?` `scs` `noscs` `scs?`（長い名前も）だけで、`features` の表とモーダルの「機能」の節には出さない（ADR 0032 の追補）。

## 追補（2026-10-29・#1041）: 決定 3 の鍵に `relativenumber` `scrolloff`

v4 の鍵の集合に `relativenumber=on|off`（既定オフ）と `scrolloff=<0〜999 の 10 進・先頭の 0 なし>`（既定 0）を `smartcase` の後ろ・`lsp.<language>.command` の前に足す。`ignorecase` `smartcase` と同じく v4 の最初の定義の後に足した鍵なので、無い v4 は既定を補って読み、有れば厳密に読み（値の読みは core の `scrolloff_of` の 1 本で Ex と共用）、書くときは必ず書く。旧版に在れば拒否。変えるのは `:set rnu` `nornu` `rnu?` `so=N` `so?` `so`（長い名前も）だけで、`features` の表とモーダルの「機能」の節には出さない。

## 追補（2026-10-29・設計席の決定・v4 に後から足す鍵の読み方）

決定 3 は「v4 の鍵の集合は 1 回で決める」としたが、同じ日の翌日に `map.*` / `mapleader`（ADR 0176・#1082）と `ignorecase` / `smartcase`（#1084）を足すことになり、この先も `relativenumber` `scrolloff`（#1041）等が続く。v4 はどの公開版も書いていないので版は上げないが、鍵を足すたびに hide の手元の `settings.v4` が壊れ、ADR 0114 の規則で保存も拒まれる。次の形で足す。

- **最初の定義の鍵**（`version` `colorscheme` `font_family` `font_size` `guide` `wrap` `ui_language` `lsp` `explorer` `root` `features`・2026-10-28 の #1055）は**必須**のまま。
- **後から足す鍵**は、読むときに無ければ既定を補い、書くときは必ず書く。有れば厳密に読む（値の形が違えば拒否・重複は拒否・未知の鍵は拒否のまま）。接頭辞の族（`lsp.<language>.command`・`map.<modes>.<lhs>`）は 0 行以上で同じ側。
- 足した鍵は ADR の追補に 1 行ずつ記録する: `ignorecase` `smartcase`（#1084・既定 off）・`map.*` `mapleader`（#1082・既定は行なし・`\`）・`relativenumber` `scrolloff`（#1098・既定 off / 0）。
- 版を上げるのは、鍵の意味や形を変えるときだけ（ADR 0114）。

## 追補（2026-11-10・#1380・施主決定 D78）: 決定 3 の鍵に `explorer_width`

v4 の鍵の集合に `explorer_width=<DIP の 10 進・先頭の 0 なし・120〜9999>` を `scrolloff` の後ろ・`lsp.<language>.command` の前に足す（エクスプローラーの面の幅・ADR 0162 の追補 D78）。後から足す鍵の形（上の追補）に従い、無い v4 は既定の式（値なし）で読み、書くときは必ず書く（既定の式は空の値 `explorer_width=`）。版は上げない。旧版に在れば未知の鍵として拒否する。ただし**値は厳密に拒まない**: 空・形の違う値・範囲の外は既定の式として読む。これは施主決定 D78（「ドラッグで幅を変え、次の起動でも覚える」）そのものではなく、Issue #1380 の受け入れ条件として設計席が決めた。理由: 面の幅は見た目だけの鍵で、その 1 行の打ち間違いのために設定の全体を読めなくし保存も止める（ADR 0114 の拒否）ほどの重さは無い。lock と bytes の照合（読んだときのバイト列と今のバイト列を比べる）と 16 KiB の上限は読んだ値に依らないので、寛容に読んでも変わらない。ADR 0114 の拒否は鍵の重複・未知の鍵・ほかの鍵の値のまま。**寛容に読むのは `explorer_width` の 1 鍵だけ**で、上の「有れば厳密に読む」の例外はここで閉じる（次に足す鍵は厳密に読む）。残る害: 壊れた値（手で書いた `explorer_width=300 ` のような末尾の空白・将来の版が広げた範囲の値）は知らせずに既定の式として読まれ、次にどれかの設定を書いたときに `explorer_width=` に書き換わって消える（失うのは見た目の値だけで、ほかの設定は残る）。値の読みは core の `explorer_width_of` の 1 本。変えるのは境のドラッグとダブルクリックだけで、`:set` と `features` の表とモーダルの「機能」の節には出さない。足した鍵の記録: `explorer_width`（#1380・既定は値なし）。

## 追補（2026-11-16・#1748・施主決定 D91）: 1.0.0 の後は `settings.v5` に書く

1.0.0（Microsoft Store に提出した版・公開元 `80fd7a53`）は `settings.v4` を上の形で厳密に読み、知らない鍵が 1 つでもあると既定の見た目で始めて保存を断る。だから 1.0.0 の後は `settings.v4` に鍵を足さない（D91）。上の「v4 に後から足す鍵の読み方」は 1.0.0 の公開元で閉じ、**`settings.v4` の鍵の集合は `explorer_width` までで凍結する**。

1. **正本は `settings.v5`（`version=5`）。** 鍵の集合は v4 の全部（同じ名前・同じ形・同じ順）に、後ろへ足す鍵を加えたもの。最初に足すのは `autoindent=on|off`（既定 off・#1086・`explorer_width` の後ろ・`lsp.<language>.command` の前）。
2. **読む順は v5 → v4 → v3 → v2 → v1。** 新しい版が無いときだけ 1 つ古い版を読む（ADR 0114 の今の決まりのまま）。v4 から読んだときは v5 の鍵に既定を補う（`autoindent=off`）。v4 に v5 の鍵が在れば、今までどおり未知の鍵として拒否する（v4 の読みは 1.0.0 と同じ厳しさのまま変えない）。
3. **書くのは `settings.v5` だけ。** 設定を変えたときに書き、`settings.v4` 以下の bytes は残す。読むだけでは移行しない。lock と bytes の照合は v5 → v4 → v3 → v2 → v1 の固定順で読込元まで行う。在る `settings.v5` が壊れていれば、v4 へ戻らず保存を拒否する（ADR 0114 の規則）。上限 16 KiB は同じ。
4. **v5 に後から足す鍵**は、v4 のときと同じ形（読むときに無ければ既定を補い、有れば厳密に読み、書くときは必ず書く・この追補に 1 行ずつ記録する）。**`settings.v5` を書く版を最初に公開した時点で、v5 の鍵の集合は閉じる。** その後に鍵を足すときは `settings.v6`（同じ 1〜4 の形）。公開のたびに、公開の記録（`docs/quality/release-*.md`）に「この版が書く設定の版と鍵の集合」を 1 行書く。
5. **1.0.0 と並べて使ったときの見え方（受け入れる・D91）。** 同じ PC に 1.0.0（ZIP 版でも Store 版でも置き場は同じ `%LOCALAPPDATA%\NeNeNib`）と後の版が在るとき: 後の版で変えた設定は `settings.v5` に入り、1.0.0 からは見えない。`settings.v5` が出来た後に 1.0.0 で変えた設定は `settings.v4` に入り、後の版からは見えない（v5 が在るので v4 を読まない）。どちらの版も、自分の読む版のファイルを壊されないので今までどおり動く。
6. **契約。** adapters の設定の試験に: v5 の往復・v4 だけが在るときの読み（既定を補う・v4 の bytes が変わらない）・v4 に `autoindent` が在れば拒否・v5 と v4 の両方が在れば v5 が勝つ・壊れた v5 は v4 へ戻らず保存を拒否・書いた後も v4 の bytes が同じ。「1.0.0 が書いた形の `settings.v4`」の見本（1.0.0 の公開元の codec が書くバイト列）を試験の入力に 1 つ持ち、後の版がそれを読めることを守る。

足した鍵の記録（v5）: `autoindent`（#1086・既定 off）・`finder_preview`（#1785 / #1793・既定 `auto`・`autoindent` の後ろ・ADR 0189 の決定 1）。v5 を書く最初の公開版は 1.1.0 で、v5 の鍵の集合はこの 2 つを足した形で閉じる（4 の決まり・#1815・公開の記録 `docs/quality/release-1.1.0-2026-11-17.md`）。

足した鍵の記録（v6・4 の決まりの「その後に鍵を足すときは `settings.v6`」）: `finder_preview` の後ろ・`lsp.<language>.command` の前に、`caret_motion`（既定 off）・`caret_motion_time`（既定 120・40〜300）（ADR 0192 の決定 1・#1933）・`caret_sparks`（既定 off・ADR 0192 の追補・#1979）・`pane_resize_step`（既定 5・1〜40）・`pane_resize_step_vim`（既定 off）（ADR 0148 の 2026-11-23 の追補・#1972）・`indent_guide_style`（既定 `rainbow`）・`indent_guide_color_count`（既定 4・3〜6）・`indent_guide_highlight_current`（既定 on）・`indent_guide_width`（既定 4・2 / 4 / 8）（ADR 0193 の決定 4 と 2026-11-24 の追補・#1975・#2023 で `indent_guide_colors` と `indent_guide_active` から改名した）の 9 つ。**v6 を書く最初の公開版は 1.2.0**（施主の決め 2026-11-24）で、1.2.0 の公開までは v6 のまま鍵を足してよく、公開した所で v6 の鍵の集合が閉じる（まだ公開していない）。閉じた後に新しい値の鍵を足すときは `settings.v7`（不可視文字の `list_*` の 4 つは v7 で足す・ADR 0193 の 2026-11-24 の追補）。閉じた後も版を上げずに足せるのは開いた族の `features=` の名前・`lsp.<name>.command` の行・`map.<modes>.<lhs>` の行だけ。1.2.0 の codec が書く v6 の見本は `nib_adapter_tests` の `released_v6_settings`（`tests/adapters/SettingsReleasedSixTests.hpp`）で、公開元は公開の記録に書く。

状態: **active**（#1086・PR #1668）。製品の正本は `settings.v5`（`SettingsVersion::v5`・読む順と照合の順は `Win32SettingsAdapter` の `reading_order` の 1 か所）。6 の契約は `nib_adapter_tests` の `verify_released_v4_settings`（1.0.0 の公開元の codec の書式で書いた `settings.v4` の見本 `released_v4_settings`・v4 の `autoindent` の拒否）と `verify_v4_migration` `verify_v4_conflicts`（v4 だけの読み・読むだけでは書かない・v5 だけを書いて v4 以下の bytes が同じ・v5 が勝つ・v4 の変更と lock・壊れた v5 は v4 へ戻らない）が守る。CLAUDE.md §2 の設定の節と README は同じ PR で合わせた。

却下した形: `settings.v4` に行を足し、1.0.0 に読み飛ばさせる（1.0.0 は既に提出済みで変えられない）・鍵ごとに別のファイルに分ける（読む順と lock の照合が鍵の数だけ増える）。

## 追補（2026-11-14・#1086）: `autoindent` の入口

`autoindent=on|off`（Vim の `autoindent`・既定 off）の置き場は上の追補（2026-11-16）の `settings.v5`（`settings.v4` には足さない）。変えるのは `:set autoindent` `ai` `noai` `ai!` `invai` `ai&` だけで、Ctrl+P の面の `:` の候補（`set autoindent` `set noautoindent`）に出し、設定の面と `features` には出さない（`ignorecase` `relativenumber` と同じ束）。

## 追補（2026-11-18・#1826・設計席）: モーダルの実装の前に決めた 4 点

v5 の鍵の集合は 1.1.0 で閉じた（上の追補 4）。設定モーダル（#1016）は新しい鍵を足さずに作る。

1. **機能のオン・オフは既存の `features=` の名前の列で表す。** 既定がオフの機能は「オンのとき名前を書く」（今の `minimap` と同じ）、既定がオンの機能は「オフのとき `no_<名前>` を書く」（例 `no_matchparen`）。どちらも書いていなければ既定。名前と既定は決定 1 の表 `feature_costs` の 1 か所が持ち、`features` の読み書きは `feature_enabled(settings, feature)` と `feature_set(settings, feature, on)` の 2 本だけ（`minimap_shown` `minimap_set` はこの 2 本へ寄せる・ARC-012）。表に無い名前は読み捨てずに列に残して書き戻す（後の版が足した名前を前の版が消さない・1.1.0 の codec も名前を解釈せずに往復する）。`lsp` `explorer` `wrap` `guide` `autoindent` は自分の鍵のまま（決定 3）で、表の行は「どの鍵に写すか」を持つ。
2. **切り替えは即時に効かせ、保存は閉じるときに 1 回。** モーダルを開いたときの設定を写しに取り、行を変えるたびに状態の設定を変えて frame を作り直す（配色・字体・大きさも本文に即時に効く・D59 / D93 と同じ考え）。ファイルへは閉じるとき（Esc・閉じるボタン・Ctrl+,）に `persist_settings` を 1 回だけ呼ぶ。「元に戻す」は写しへ戻す（ファイルは書かない）。窓を閉じる・タブを閉じるなどでモーダルが閉じるときも同じく 1 回保存する。
3. **段（決定 2）は測った数字がある機能だけに出す。** `docs/quality/feature-costs.md` に測った日・機械・ベンチ・数字の行がある機能だけが段の印を持ち、無い機能はスイッチだけ（印の場所に「未測定」とも書かない・推測の段を出さない決定 2 のまま）。要約の 1 行と組（速さ優先 / おすすめ / 全部オン）は印のある機能だけで数える。
4. **形（中央の窓か右の引き出しか）は /design の案を施主が選ぶ**（キャンバス https://claude.ai/artifact/5Pn1DoM2W5D4xnohsrM3FH ・設計席の推しは右の引き出しで本文が見えたまま）。core と application（項目の列・節・探す欄・組・要約・写しと保存）は形に依らないので先に作る。配置は core の純関数 1 本（`settings_layout`）にして、形の選択はその中だけで変わるようにする。

## 追補（2026-11-18・#1837・設計席）: 土台の実装とレビューで決めた形

PR #1835（#1828）の実装と独立レビュー（`D:/NeNeNib/outputs/20261118/review-1835.md`）を受けた決め。形は施主決定 D102（右の引き出し・本文を隠さない）。

1. **`autoindent` は設定の面の「編集」の節に出す。** 2026-11-14 の追補の「変えるのは `:set` だけ」は、面が無かったときの入口の記録で、面からも同じ鍵（`settings.v5` の `autoindent`）を変える。
2. **切る道の無い機能は「切れない」行にする。** `matchparen` `easymotion` `start_screen` は、切る道を足すと打鍵ごとの道に分岐が増えるので、スイッチを持たない（上の追補 1 の `no_matchparen` は書き方の例で、今は使わない）。段の印がある `matchparen` だけを「常にオン」の行として面に出し、印の無い切れない機能は面に出さない。
3. **本文を送るだけの操作では面を閉じない。** 本文の上のホイール・ミニマップやスクロールの送りは、面を開いたまま通す（効き目を見るために本文を送る）。本文のクリック・打鍵・編集・タブの切り替え・ほかの面を開く操作は、面を閉じて保存する。面を開くときは、Ctrl+P の面・`:` の入力行・右クリックのメニューを先に閉じる。全面プレビューの間も面は開く。
4. **閉じるときの保存に失敗したら**、1 行の知らせを出し、書けていない設定があることを覚えて、窓を閉じるときにもう 1 回だけ書く。
5. **CNF-015 は #1835 で active**（`feature_costs` の `bench` の名前が `OPTIONAL_BENCHES` に在ること・`docs/quality/feature-costs.md` の行と表の一致）。「強制」の節の行は #1835 が直す。
6. `:set <名前>` を表から生成する形（決定 4）は後の工程（今の `:set` と fixture を 1 件も変えない）。字体の行は表示だけ（一覧に OS の port が要る）。

## 追補（2026-11-18・#1851・設計席）: 画面（右の引き出し・D102）の実装とレビューで決めた形

PR #1847（#1836）の実装と独立レビュー（`D:/NeNeNib/outputs/20261118/review-1847.md`）を受けて、決定 5・6 を次の形に改める。

1. **探す欄では IME が使える。閉じるときに変換を取り消す。** 決定 5 の「面が開いている間 IME は閉じる」は、探す欄を足した D102 の形に合わない。面が閉じる全部の道（外のクリック・✕・「閉じる」・Esc・Ctrl+,・面の意図でない操作で application が閉じたとき）は 1 か所を通り、そこで変換の取り消しを 1 回呼ぶ（入力行の ADR 0061 決定 3 と同じ形）。変換の続きが本文へ入らない。
2. **鍵。** Space は探す欄が空なら焦点の行の切り替え、打ちかけなら空白。節の送りは Ctrl+1〜6。面が開いている間は F1 を含むほかの鍵を捨てる（本文へ渡さない）。Ctrl つきの文字（Ctrl+Space の 0x20 など）は探す欄にも切り替えにも受けない。Ctrl+, の長押し（オートリピート）は開閉を繰り返さない。
3. **マウス。** 面の外のクリックは閉じて保存し、本文へ渡さない（閉じた直後の 2 回目の押しをダブルクリックに数えない）。本文の上のホイールは本文を送り、面は閉じない。Ctrl+ホイール（文字の大きさ）も面を閉じず、大きさの行の値がすぐ変わる。面の送りは application の状態の送りから計算する（最後に描いた配置からではない・描画の前に 2 通来ても 1 通目が消えない）。
4. **表示。** 選ぶ欄は生の値（`system` `auto`）ではなく表示の名前を出す（配色と表示言語の system は「Windows に合わせる」・探す面のプレビューは「自動」「いつも」「出さない」）。説明は 1 行で、入らなければ末尾を「…」で切る。要約は「いまの設定での 1 打鍵の見込み」に内訳（段ごとの数が 0 のものは書かない）を添える。下の帯の文は「閉じると保存されます」だけ。
5. **節の中身。** 折り返し（wrap）は「編集」の節。言語サーバー（LSP）のオン・オフは「機能」の節（速さに影響する機能の並びの中）。「言語サーバー」の節には言語ごとのコマンドの行（読むだけ）だけを置き、1 つも無ければその旨の 1 行を出す。

## 追補（2026-11-20・#1897・設計席の決め・1.1.0 の公開の前）: 表に無い言語の `lsp.<name>.command` の行

- **決定 3 の `lsp.<language>.command` の族**: `settings.v5` では `name` の形（ASCII の小文字・数字・`+` `-` `_` の 1〜32 字）だけを厳密に読み、`LanguageTable` の表に無い名前の行も `EditorSettings.lsp_commands` に持って書き戻す（並びは今までどおり名前の順）。使うのは表の名前の行だけ（`wanted_language_server` が `language_name` で引く）。後の版が言語を足して `lsp.java.command=` を書いても、1.1.0 がその `settings.v5` を malformed にせず、保存で消さない。形の違う名前・同じ名前の 2 行目・空の値は今までどおり設定の全体を拒む。
- **v4 は緩めない**（D91）: `settings.v4` は今までどおり表の名前だけを受ける（`lsp_commands_from` が版を見る）。v5 の鍵の集合は変えず、版も上げない（族の値の読みを決めただけ）。1.0.0 の見本 `released_v4_settings` はそのまま通る。
- **契約**: `nib_adapter_tests` の `verify_settings_lsp_commands`（形の違う名前の拒否・表に無い名前の往復・重複・v4 の拒否）。設定の面の「言語サーバー」の節は表に無い名前の行も読むだけで並べる。

## 追補（2026-11-22・#1945・LSP 段 S4・施主の決め「推しでいい」＝案 A）: 「言語サーバー」の節は言語ごとの行で、見つかった物を選んで書く

2026-11-18 の追補（#1851）の 5 の「『言語サーバー』の節には言語ごとのコマンドの行（読むだけ）だけを置く」を次の形に改める。見た目の寸法と色は `docs/design/2026-11-18-settings-modal-look.md` の同じ日の追補の表。

1. **行は core の表 `known_language_servers` の順に 1 行ずつ**（言語の名前・サーバーの名前・状態の語・パス・右に押す物）。表に無い言語の `lsp.<name>.command` の行（2026-11-20 の追補で読み書きを保つ行）はその後ろに「設定済み」で並べ、「外す」だけを持つ。先頭の 5 行（`known_language_servers_leading`）は畳まず、残りは設定に行があるか見つかった物だけを出し、ほかは「ほかの N 言語を見る」の 1 行で畳む（押すと面を閉じるまで全部出す・焦点は最初に出た行）。探す欄で絞っている間は今までどおり節を出さない。
2. **状態**（application の `LanguageServerRowState`）: 設定に行があり席が `running` → 動いています・`starting` / `initializing` → 起動中・失敗が続いて止めた（`given_up`）→ 止めました（2 行目に理由）・ほか → 設定済み（「外す」）。設定に行が無く見つかった → 見つかりました（「使う」）・見つからない → 見つかりません（2 行目に表の入れ方の命令か「入れてから設定を開き直すと、ここに出ます（PATH を足したときは Nib を起動し直す）」・探しは面を開くたびに走るが、PATH は Nib の起動時の環境なので）・面を開いてから最初の探しがまだ届いていない → 探しています。状態は色分けせず語で伝える（動いている物の語は `●` で始まる・色は見た目の採用案の追補の表）。
3. **焦点の鍵の並び**: 面の焦点 `SettingsOpen.focus` は `settings_rows` の添字に、その後ろの通し番号（言語サーバーの行の表の順・畳んだ行も数える・最後に畳みの 1 行）を続けた鍵。上下・PageUp / PageDown・Home / End・節の札は設定の行と同じ道で歩く（`visible_settings_rows` の 1 本）。Enter と Space（`ChangeSetting`）が焦点の行の「使う」/「外す」/畳みを開く。← → は何もしない。マウスはボタンを押した要素と離した要素が同じで、言語サーバーの行なら押したときと同じ行の身元（`LanguageServerRowView.language`）のときだけ（押している間に探しの結果が届いて行がずれても、離した位置の別の行を動かさない・レビュー R2・行のほかの所は焦点だけ・畳みの行はどこでも）。
4. **「使う」は状態の設定に 1 行を置くだけ**（`lsp.<name>.command=<絶対パス>`・行が受ける言語ごとに 1 行・名前の順・鍵は足さない・v5 の鍵の集合は変えない）。ファイルへは決定 6 のとおり面を閉じるときの 1 回で、「元に戻す」は開いたときの写しへ戻す（置いた行も消える）。**「外す」**は行の言語の命令の行を消す。どちらも `preview_settings` の 1 本を通り、命令の行が変わった言語（「使う」「外す」「元に戻す」）は、その言語の席を `shutdown` で止め・失敗の控えを消し・起こすかを決め直す（`follow_language_server_commands`）。起こすのは今の規則（`lsp=on` でその言語の文書があれば起きる）のままで、面は勝手に起こさない。
5. **契約**: `nib_tests --language-server-candidates`（面を開いたときだけ探す・走っている間は重ねない・合図の道で採る・状態の語・「使う」は閉じるときに 1 回書く・npm は node.exe とスクリプト・「元に戻す」・「外す」で動いている席に `shutdown`・畳み・表に無い言語の行）・`--settings-panel`（配置: ボタンは 72 × 28・押す物の無い行は幅 0・畳みの行は 36）・`--settings-modal`（札で言語の最初の行へ・最初の行から上へ戻ると最後の言語の行）・`--history`（`verify_quiet_paths`: 起動・開く・切り替え・保存・打鍵で探しの口を 1 回も呼ばない）。`nib_window_tests --settings-panel` の画素（「使う」は主ボタンと同じ `accent` の地と `on_accent` の字・焦点の言語の行に `text` の枠・状態の語は色分けしない・accent が背景に近い synthwave-84 でも同じ形）と押しの照合（行がずれた後の離しは何もしない）。

限界: 表は実在を確かめた 15 行だけ（言語の追加と表の行は後の段）。手で `lsp.cpp.command` だけを書いた人の C / C++ の行は「設定済み」で「使う」を出さず、c は無いまま残り、「外す」は c と cpp の両方の行を消す（行は言語の組で 1 行）。C と C++・TypeScript と JavaScript で同じサーバーが 2 本起き得る件は ADR 0160 の追補の限界（続きの Issue）。探しは面を開くたびに 1 回（PATH の変化は Nib の起動し直しまで見えない）。表に無い言語の行の「状態」は、その名前が Nib の言語なら席を見る。

## 追補（2026-11-24・#1926・設計席）: 選ぶ欄の一覧が開いている間は内側から閉じる

採用案は `docs/design/2026-11-24-settings-select-and-focus.md`（正本）。この ADR の決定 5 と 2026-11-18 の追補（#1851）の鍵とマウスの決まりを、選ぶ欄（`SettingsControl::choice`）の行と一覧が開いている間だけ次の形に改める。

1. **Enter と Space（探す欄が空のとき）は、選ぶ欄の行では一覧を開く**（今までは次の値へ送った）。スイッチの行・言語サーバーの行・畳みの行の Enter / Space は今までどおり。値の箱のクリック・Alt+↓・F4 も一覧を開く。← → は今までどおり開かずに 1 つずつ送る。
2. **一覧が開いている間は内側（一覧）から先に閉じる**: Esc・Alt+↑・F4・一覧の外の左の押し（面の外を含む）・右クリック・窓の大きさの変化は一覧だけを決めずに閉じ、面は閉じない（2026-11-18 の追補 3 の「面の外のクリックは閉じて保存する」は、一覧が開いていない間の決まり）。Ctrl+, と本文の操作・タブの切り替えは今までどおり面ごと閉じる（一覧は決めずに閉じる）。合図（`is_signal`）は一覧を閉じない。
3. **決めた値は決定 5・6 の切り替えと同じ道**（`preview_settings`・即時に反映・閉じると保存・「元に戻す」が効く）。
4. **一覧が開いているかは application の状態から読む**（`EditorController::settings_choice_open`）。最後に描いた一覧の配置は当たり（どの行か・一覧の中か）にだけ使う（2026-11-18 の追補 3 の面の送りと同じ考え方）。

限界: 一覧が開いている間の IME の変換の窓は探す欄の位置に出たまま（確定した字は頭文字の跳びに使う）。窓が焦点を失っても一覧は閉じない（`WindowDeactivated` は合図の側・hide の確かめの項目）。

## 追補（2026-12-09・#1991・#2232・施主決定 D129）: 1.3.0 の後は `settings.v8` に書く

1.3.0（公開元 `6ca9b4be`）は `settings.v7` を厳密に読み、v7 の鍵の集合は 1.3.0 の公開で閉じた（D129）。2026-11-16 の追補の 1〜6 の形を 1 段進める。

1. **正本は `settings.v8`（`version=8`）。** 鍵の集合は v7 の全部（同じ名前・同じ形・同じ順）に、`list_space` の後ろ・`lsp.<language>.command` の前へ次の 7 つを足したもの（書く順もこの順）: `shiftwidth`（既定 8・10 進・先頭の 0 なし・0〜2147483647）・`expandtab`（既定 off）・`shiftround`（既定 off）・`softtabstop`（既定 0・10 進・負は `-` を 1 つ・-2147483648〜2147483647・Vim と同じく負は sw に従う・段 B）・`smartindent`（既定 off）・`whichwrap`（既定 `b,s`・Vim の旗の字とコンマだけ・空も可・`vim_which_wrap_illegal` の 1 本で読む）・`clipboard`（既定 `unnamed`・値は `unnamed` か空）。字下げの 5 つは ADR 0196 の 2026-12-09 の追補、`clipboard` は ADR 0051 の 2026-12-09 の追補。
2. **読む順は v8 → v7 → v6 → v5 → v4 → v3 → v2 → v1。** v7 以前を読んだときは v8 の鍵に既定を補う（`clipboard` は新しい既定の `unnamed`）。v7 以前に v8 の鍵が在れば、今までどおり未知の鍵として拒否する（v7・v6・v5・v4 の読みは公開した版と同じ厳しさのまま変えない）。v8 は後から足した鍵の形（無ければ既定・有れば厳密・2 行目は拒否）で読む。
3. **書くのは `settings.v8` だけ。** 設定を変えたときに書き、`settings.v7` 以下の bytes は残す。lock と bytes の照合の順は 1 の読む順。壊れた v8 は v7 へ戻らず保存を拒否する。
4. **v8 を書く最初の公開版は 1.4.0** で、公開した所で v8 の鍵の集合は閉じる。この 7 つのほかに要る値の鍵が見つかったら、席は足さずに設計席へ報告する。閉じた後も版を上げずに足せるのは今までどおり `features=` の名前・`lsp.<name>.command`・`map.` の族。
5. **契約**: `nib_adapter_tests` に v8 の往復・v7 だけが在るときの読み（既定を補う・`clipboard` はオン・v7 の bytes が変わらない）・v7 に v8 の鍵が在れば拒否・v8 の 7 つの鍵の形の違いと 2 行目の拒否。1.3.0 の書く v7 の見本 `released_v7_settings` は読めて、書き戻すと v8 の形（見本の bytes の版の行を `version=8` にし、`list_space` の後ろに 7 つの既定を足しただけ）になる。

道具: `eng/window_driver.py` の `SETTINGS_FILE` は `settings.v8`、`SETTINGS_DEFAULTS` は v8 の全部の鍵（`clipboard` だけは ADR 0051 の 2026-12-09 の追補の 4 で空）。

## 追補（2026-12-23・#2457・施主決定 D185）: 1.4.0 の後は `settings.v9` に書く

1.4.0（公開元 `1b699c86`）は `settings.v8` を厳密に読み、v8 の鍵の集合は 1.4.0 の公開（2026-12-18）で閉じた。2026-12-09 の追補の 1〜5 の形を 1 段進める。採用案の下書きは `D:/NeNeNib/outputs/20261223/design/settings-v9-draft.md`（§1・§4 の案 1）。

1. **正本は `settings.v9`（`version=9`）。** 鍵の集合は v8 の全部（同じ名前・同じ形・同じ順）に、`clipboard` の後ろ・`lsp.<language>.command` の前へ次の 2 つを足したもの（書く順もこの順）: `tabstop`（Tab の幅・既定 8・10 進・先頭の 0 なし・Vim と同じ 1〜9999）・`vim_keys`（Vim のモードを初めてオンにしたときの問いの答え・D170・閉じた 3 値 `ask` `vim` `windows`・既定 `ask`・大小を区別する）。書くときは毎回 2 つとも書く（`vim_keys=ask` も書く）。
2. **読む順は v9 → v8 → v7 → v6 → v5 → v4 → v3 → v2 → v1**（`Win32SettingsAdapter` の `reading_order` の 1 か所）。v8 以前を読んだときは 8 と `ask` を補う（1.4.0 以前から上がった人は全員「まだ聞いていない」）。v8 以前に v9 の鍵が在れば、今までどおり未知の鍵として拒否する（v8・v7・v6・v5・v4 の読みは公開した版と同じ厳しさのまま変えない）。v9 は後から足した鍵の形（無ければ既定・有れば厳密・2 行目は拒否）で読む。
3. **書くのは `settings.v9` だけ。** 設定を変えたときに書き、`settings.v8` 以下の bytes は残す。lock と bytes の照合の順は 2 の読む順。壊れた v9 は v8 へ戻らず保存を拒否する。
4. **版の機械を 1 本にした。** 版の字（`version=` の値とファイル名 `settings.v<字>`）は `SettingsVersion.hpp` の `settings_version_text` の 1 本で、`encode_settings` の書式も読みの照合も置き場の経路もここから作る（今までは書き出しの `version=8` が直書きだった）。版ごとの経路は `SettingsPaths` の版で引く配列（添字は `SettingsVersion` の値・引くのは `settings_path` の 1 本・組み立ては `settings_paths_in`）で、版ごとの欄の名前は持たない。書く版は `newest_settings_version` の 1 つ。
5. **段 1（この追補の PR）は読み書きと補いだけ。** 状態は 2 つの値を `EditorSettings` に持って保存へ往復させるだけで、どこにも効かせない: `:set ts=N` は 8 以外を今までどおり断り、`.nibrc` の `tabstop` も今の警告のまま、設定の面に行は無く、問いの面も無い。Tab の幅を効かせるのは段 2（#2463・ADR 0196 の 2026-12-24 の追補で入れた）、問いの面と答えの効き目は段 3（下書きの §4 の案 1）。1.5.0 より前に v9 を書く公開版は無いので、段 1 と段 2 の間に 8 以外の値が書かれる道は無い。
6. **v9 を書く最初の公開版は 1.5.0** で、公開した所で v9 の鍵の集合は閉じる（それまでは閉じていない）。閉じた後も版を上げずに足せるのは今までどおり `features=` の名前・`lsp.<name>.command`・`map.` の族。
7. **契約**: `nib_adapter_tests` の `SettingsVersionNineTests` に v9 の往復（2 つの鍵は `clipboard` の後ろ）・欠けた鍵の既定（8 と `ask`）・境の値（1・9999・3 つの名前）・形の違い（0・10000・先頭の 0・符号・大文字・空）と 2 行目の拒否・v8 と v7 に v9 の鍵が在れば拒否・v8 と v9 の取り違え・v8 だけが在るときの読み（補う・v8 の bytes が変わらない・変えたら v9 に書く・再起動で読み戻す・壊れた v9 は v8 へ戻らない）。1.4.0 の書く v8 の見本 `released_v8_settings` は「1.4.0 が書いた形」として残し、読めて、書き戻すと v9 の形（見本の bytes の版の行を `version=9` にし、`clipboard` の後ろに 2 つの既定を足しただけ）になる（2026-12-09 の追補の 5 が v7 の見本にした事と同じ）。1.5.0 の公開元を切るときに `released_v9_settings` で 1.5.0 の書く形を凍らせる。

道具: `eng/window_driver.py` の `SETTINGS_FILE` は `settings.v9`、`SETTINGS_DEFAULTS` は v9 の全部の鍵。製品の既定と違う値は 2 つで、`clipboard` は空（ADR 0051 の 2026-12-09 の追補の 4）、`vim_keys` は `vim`（段 3 の問いが道具の鍵の検査を止めないように、答えた後の profile で起こす）。道具の profile に v8 以前だけが在れば、今までどおり `legacy_profile` でだけ起こす。

## 追補（2026-12-25・#2476）: `vim_keys` を効かせ、設定の面に 2 行足す

2026-12-23 の追補の段 3。`vim_keys` の意味・いつ聞くか・保存の失敗は [ADR 0210](0210-overlapping-vim-keys-follow-one-answer-through-the-key-table.md)。`settings.v9` の鍵は増やさない。設定の面の「編集」の節に、選ぶ欄「Vim のモードの鍵」と、押す物の行（`SettingsControl::action`）「Vim のモードの鍵の一覧」を足した（行は 57）。どちらにも `:set` の名前は無い（D158）。

## 追補（2026-12-28・#2523・設計席）: 選んだ行の説明の欄

行の領域と下の帯の間に、選んだ行の説明の全文を 3 行まで折り返して見せる固定の高さの欄を置く。欄を置いた後の行の領域が 3 行ぶんに満たない低い窓では出さず、どちらにするかは `core::settings_layout` の 1 か所が決める。形と理由の正本は [採用案](../design/2026-12-28-settings-description-pane.md)。
