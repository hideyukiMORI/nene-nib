# 1.4.0 の公開（2026-12-16・公開の記録の前半）

公開の記録の前半（文書の席・#2298・節立ては [release-1.3.0-2026-12-02.md](release-1.3.0-2026-12-02.md) と同じ）。この PR で書いたのは「決め」・「範囲」と表・「中身の一覧」・「この版が書く設定の版と鍵の集合」・「公開元」の分かる所・「根拠」・「既知の限界」・「残るリスク」で、**「梱包」「GitHub の公開」「Microsoft Store の提出」「公開の結果」は設計席が本番の梱包と公開の後に埋める**。**この記録を置いた時点では、1.4.0 はまだ梱包も公開も申請もしていなかった**（公開版は 1.3.0・公開元 `6ca9b4be`）。
**追記（2026-12-18・#2371）**: 梱包・Store の申請と認定・GitHub の公開まで済み、下の 4 節を埋めた。公開版は 1.4.0。
**公開元は #2303 の PR の merge の commit**。はじめは文書 PR #2299（#2298）の merge の commit `02bd8084` を公開元にしたが、梱包が import の検査で止まった（下の「梱包」の節の「1 回目」）。道具の直し #2303 を main に入れ、その commit を公開元に取り直した。この記録の下の「この文書 PR」「この PR」は #2299 のこと。1.4.0 は Microsoft Store の 5 回目の申請（4 回目の「更新」）。手順の正本は [DEVELOPMENT_WORKFLOW.md](../DEVELOPMENT_WORKFLOW.md) の公開の節、Store の欄は [submission.md](../store/submission.md) と [msix.md](../store/msix.md)、掲載文は [listing.md](../store/listing.md)（PR #2300）、スクリーンショットは [screenshots.md](../store/screenshots.md)（1.3.0 の 6 枚のまま）、リポジトリの外の下書きと道具は `D:/NeNeNib/evidence/v1.4.0-release/`（下書きの一覧 `README.md`・中身の根拠 `whats-in-1.4.0.md`・公開の文の下書き `release-notes.md`・手順書の差 `checklist-delta.md`・道具 `publish.ps1` `verify-publication.py` `release-smoke.py`）。

## 決め（2026-12-06〜12-16・施主 hide と設計席）

- **次の版は 1.4.0**（MSIX と Store の版は `1.4.0.0`・SPECIFICATION の D132 の (1)）。版の入力は `CMakeLists.txt` の `project(... VERSION)` の 1 か所で、PR #2302（#2296・main `b27f92e6`）で `1.3.0` → `1.4.0` に上げた。
- 1.4.0 の区切り: D139（2026-12-08・まとめ枝 57 まで）を D141（2026-12-09）で改め、**まとめ枝 58 まで**。D145（1.5.0 の予定の物を先に着手し、レビューと検証が間に合えば 1.4.0 に入れてよい）で、選んだ文字のドラッグの段 1（D146・#2252）が 58 に入った。D168 で打ち始めの補完（#2257）・言語サーバーの補完のスニペット（#2258）・自分で登録するスニペット（#2264・形は D169）を 58 に入れた。hide の試用は 55〜58 を 1 回で（D141・2026-12-16 に「大丈夫そう」）。
- **1.4.0 は `settings.v8` を書く最初の公開版で、v8 の鍵の集合はこの版で閉じる**（D141・D155・D91 の続き・下の「この版が書く設定の版と鍵の集合」）。Vim の `y` `p` と Windows のクリップボードの共有は既定オンにして保存する（D142 の (1)・D148）。
- GitHub の Release の本文は 1.3.0 と同じく日本語・英語・簡体中文の 3 段（D129 の (2)）。
- **公開元までの設計席の決め（2026-12-16）**:
  - Store の掲載文の速さは、58 の速さのゲートの値に合わせて起動 約 50 ms・16 MiB を開く 約 55 ms に直す（D156: 公開元の計測の値を 5 ms 刻みで丸める。起動の実測 45.547 ms は、速く見せない側の 50 へ切り上げた）。
  - Store のスクリーンショットは 1.3.0 の 6 枚を使い続け、撮り直さない。
  - #2287（frame の待ちが 1 秒で切れると、作り直しを試さずに「描画できなくなったので閉じます」へ入る）と #2284（Debug の `nib_probe_expectations` が CTest の TIMEOUT 60 秒に余白が無い）は 1.4.0 に入れない（下の「既知の限界」と「残るリスク」）。
  - 自己署名での導入の確かめ（MSIX を手元で入れて動かす）と WACK（Windows App Certification Kit）は、管理者の手が要り hide が外回りなので、**この公開では回していない**（hide の決め 2026-12-16「Wack無しで今回はいい」）（下の「残るリスク」）。製品の packaged の確かめの代わりに何を見たかは、梱包の後に設計席が「梱包」の節に書く。
- 入らない物: カスタマイズのファイル（D143・D167・#2200）・複数カーソル（D147）・タイプライターの音（D164・D170）・Vim を初めてオンにしたときの問いと showcmd（D159・D162・D170）・起動の速さの見直し（D157 の (1)(2)）・Emmet のキー（D133 の段 2）・外で書き換わったことを窓に戻ったときとタブの印で知らせる段（D134 の (1)〜(4)・#2166 の段 2 以降）・選んだ文字のドラッグの段 2・3（D146）・#2287・#2284・#2283（F6 で枠を行き来すると選択が消える・1.3.0 でも同じ・hide の答え待ち）・#2270（`completionItem/resolve`）。
- 1.4.0 の公開まで main を凍結する（公開元を切った 2026-12-16 から・入れるのは出荷を止める直しだけ・CLAUDE.md §6）。

**範囲**: 1.3.0 の公開元 `6ca9b4be36d26797bbf0c9fb3bd6795d4e81daf6` から、公開元 #2303 の PR の merge の commit（この行を載せた main の commit そのものなので、SHA はここに書けない。梱包の節と `docs/todo/current.md` に書く） までの main。この PR の起点 main `2b31d71b` で数えると、`git log --oneline 6ca9b4be..2b31d71b` は 81 本（first-parent も同じ 81 本・まとめ枝は rebase merge で 1 PR = 1 commit）で、うち製品とその試験・道具の 55 本はまとめ枝 55〜58 を 1 回で入れた PR #2285、残る 26 本は文書の PR（日報と引き継ぎ・仕様の D131〜D170・ADR・1.3.0 の公開の結果）。`git diff --shortstat 6ca9b4be 2b31d71b -- src` は 484 ファイル（+27,751 / −1,553）・`-- tests` は 149 ファイル（+25,069 / −470）。公開元までに、この PR のほかに PR #2302（版を 1.4.0 に・`released_v8_settings`）と PR #2300（README・手引き・掲載文）が入る。公開元での本数は 85 本（main `b27f92e6` で数えて 83 本 ＋ この PR ＋ #2303 の PR）。

| まとめ枝 / 単独 | PR（merge） | 製品の変更（Issue / main） |
| --- | --- | --- |
| 55（#2203）・56（#2217）・57（#2222）・58（#2240） | PR #2285（2026-12-16 07:23 JST rebase merge・main `ef1994da` の上に 55 commit・最後の commit は main `6e3d4821`。枝 `chore/2240-integration-58`・先端 `4ad032719f14cf9d4023d71d82500b0e6141477e`。merge の前に main `ef1994da` の上へ組み直した。組み直す前の先端 `e3899807` との差は文書だけで、`git diff e3899807 4ad03271 -- . ':!docs' ':!SPECIFICATION.md' ':!CLAUDE.md' ':!README.md'` は空・PR #2285 の本文） | 下の 4 行 |
| 55（7 commit） | 同上 | PowerShell の言語サーバー（#2136 / PR #2144 / `27bc687c`）・Emmet の展開 段 1（#2138 / PR #2145 / `28a0aa99`）・窓の位置と大きさ `window.v1`（#2108 / PR #2146 / `f84d9853`）・ゴーストテキスト 段 1（#2137 / PR #2184 / `4d9ca4cc`）・`ZZ` `ZQ` `:up` `:qa` `:qa!`（#2190 / PR #2201 / `a1b2b9fe`）・clang-format（`a53e53ce`）と Debug の記号の許可の表の `memchr`（`102c26cc`・どちらも #2203） |
| 56（10 commit） | 同上 | エクスプローラーのキー 段 1（#2119 / `b802c43a`）・またいだ窓の DPI（#2207 / `dbde52b9`）・自動退避の試験の上限を引数に（#2049 / `874a227a`・試験だけ）・`:` と `/` の行の編集と `@:` `":`（#2192 / `5b7bfbae`）・外で書き換わったファイルを保存の時に聞く 段 1 と `:e!`（#2166 / `1631a1b4`）・替え玉 `GatedFiles`（#2217 / `2d14e808`・試験だけ）・起動画面の遊びの演出（#2205 / `7b874bfe`）・`:set whichwrap=`（#2213 / `c4af6f84`）・`:m` `:t` `:j` `:>` `:<` `:pu` と `:g` の中（#2193 / `2ab6419b`）・窓のタイマーの番号の試験（#2217 / `a9a7c1a9`・試験だけ） |
| 57（9 commit） | 同上 | タブ・バッファ・分割の Ex（#2191 / `1d3d9863`）・Alt の空打ちの後の鍵（#2227 / `e7283272`）・道具 `idle-play-cpu.py`（#2222 / `af015b40`）・INSERT の `Ctrl-T` `Ctrl-D` と `smartindent`（#2194 / `347b2c6f`）・遊びの演出の直し 2 本（#2205 / `618be250` `53eca0e4`）・木の読み直し（#2226 / `b39c1b18`）・木からファイルとフォルダを作る・名前を変える・ごみ箱へ（#1014 / `5e8e13e5`）・ADR 0204 の覚え書き（#2222 / `715614fa`・文書だけ） |
| 58（29 commit） | 同上 | Ctrl+P の `!` の検索語の解放済みの記憶の読み（#2244 / `1a6fae7b`）・行コメントの切り替え（#2150 / `1f6a48fa`）・分割の操作中の枠の見分け（#2233 / `f8715473`）・全画面（#2234 / `2ab26e83`）・字下げの一括の変換と `:retab`（#2231 / `02af3c57`）・操作の途中の判定を 1 本に（#2241 / `ba55710c`）・名前を変えたタブの言語サーバーの文書（#2230 / `b1d89a06`）・行番号の欄の幅（#1936 / `6556b56d`）・**`settings.v8`** とクリップボードの共有の既定オン（#2232 / `cac9428d`）・選んだ文字のドラッグ 段 1（#2252 / `b072daab`）・通常モードの Tab / Shift+Tab / Backspace の字下げ（#2250 / `07b933ef`）・名前の変更を断る知らせ（#2260 / `96526566`）・囲む形のコメント（#2261 / `7ab65e56`）・設定の面の行の名前（#2262 / `c879879c`）・言語サーバーの補完のスニペット（#2258 / `62f72ee9`）・打ち始めの補完（#2257 / `d2810c27`）・README と手引き 08（#2265 / `aacce428`・文書だけ）・自分で登録するスニペット（#2264 / `527beee0`）・補完の別の書き換え（自動の import・#2266 / `30fd7c63`）・補完の面の補足の切り方（#2267 / `029e67b3`）と左端（#2268 / `07e08127`）・補完とスニペットの不具合 6 件（#2269 / `03d53b8b`）・スニペットを最初の frame の後に読む（#2273 / `c280ef03`）・画面の先頭の送りを打鍵の replace から外す（#2274 / `24e587e6`）・速さの守り `--pair` と 1 打鍵の確保の回数（#2276 / `0a357b6f`・道具と試験）・分岐の網羅率の試験（#2275 / `b6201e92`・試験だけ）・名前を持たない失敗の文（#2281 / `02d509f0`）・Ctrl+P の面が止めた読み直し（#2282 / `c83c0cd7`）・`--pair` の 2 つ目の脚の DPI の宣言（#2286 / `6e3d4821`・道具と試験だけ） |
| 単独 | PR #2302（2026-12-16 09:09 JST・main `b27f92e6`） | 版を 1.4.0 に上げる・1.4.0 の書く `settings.v8` の見本 `released_v8_settings`（#2296） |
| 単独 | PR #2300（2026-12-16 07:39 JST・main `a04f5c20`） | README・手引き・Store の掲載文と申請の文書を 1.4.0 に合わせる（#2297・文書だけ） |

製品の外: 文書の PR 26 本（日報と引き継ぎ・仕様の D131〜D170・ADR 0200〜0203 ほかの下書きと追補・1.3.0 の公開の結果 #2139 と README #2134）。`eng/` の差は 15 ファイル（`git diff --stat 6ca9b4be 2b31d71b -- eng`）: `architecture.json`（#2108）・`compare-probes.py`（#2166）・`conformance-rules.json`（#2205）・`conformance.py` と `sdk-abi-signatures.json`（#1014・SDK-ABI の印の置き場に `src/adapters/win32/`）・`idle-play-cpu.py`（#2205 #2222・新しい道具）・`measure-speed.py`（#2137 #2232 #2257 #2276・任意のベンチと `--pair` と 1 打鍵の確保の回数）・`release/README.txt.in`（#2108 #2232・ZIP の `README.txt` の設定のファイルの名前と `window.v1`）・`symbol-allowlist.json`（#2203・`memchr`）・`verify-ex.py` `verify-palette.py` `verify-settings.py` `verify-user-themes.py`（#2232・`settings.v8` に合わせた確かめの道具）・`vim-oracle.py`（#2194）・`window_driver.py`（#2108 #2232 #2286・`settings.v8` と `window.v1`・道具の profile のクリップボードはオフ・DPI の宣言）。梱包の道具（`eng/package-release.{ps1,py}` `eng/package-msix.{ps1,py}`）は 1.3.0 の公開元から変わっていない。`third_party/` も変わっていない。

**中身の一覧**（使う人から見える物。言語サーバーの機能は言語サーバーがオフ（既定・D60）なら見えない。根拠の `file:line` は `D:/NeNeNib/evidence/v1.4.0-release/whats-in-1.4.0.md` の A1〜A28・F1〜F5・C1〜C11）:

| 群 | 変更 | Issue |
| --- | --- | --- |
| エクスプローラー | 左の木からファイル（`a`）とフォルダ（`A`）を作る・名前を変える（`r` / F2）・ごみ箱へ送る（`d` / Delete・y / n で確かめる）。同じ操作が F1 と木の右クリックのメニューに在る（D130・D138・D154） | #1014 #2260 #2281 |
| エクスプローラー | `gg` `G`・Home End・PageUp PageDown・`/` `?` と `n` `N`（見えている行だけ）。木は保存・窓が前面に戻ったとき・`R`・F1 で読み直す（D137） | #2119 #2226 #2282 |
| ファイル | 外で書き換わった・消されたファイルを保存の時に確かめて聞く・`:e!` と F1「読み直す」（D134 の段 1・`:w!` などは聞かずに上書き） | #2166 |
| 窓 | 窓の位置・大きさ・最大化を覚えて次の起動で戻す（既定オン・`window.v1`・`:set norestorewindow`）・F11 の全画面・分割したとき操作中の枠の線と他方の幕 | #2108 #2207 #2234 #2233 |
| 起動画面 | 約 5 分さわらずにいると遊びの演出（3 案・既定オン・`:set noidleplay`・D135・D140） | #2205 |
| 編集 | 行コメントの切り替え（通常モードの Ctrl+/・Vim の `gc`・D150）・字下げの一括の変換（F1 の 2 操作と `:retab`・D149）・通常モードの Tab / Shift+Tab / Backspace を VS Code に合わせる（D144）・選んだ文字のドラッグ（段 1・既定オン・D146）・Emmet の展開（F1 だけ・D133 の段 1） | #2150 #2261 #2231 #2250 #2252 #2138 |
| Vim | `ZZ` `ZQ` `:up` `:qa`・`:m` `:t` `:j` `:>` `:<` `:pu` と `:g` の中・タブ・バッファ・分割の Ex と `Ctrl-^` `g<Tab>` `Ctrl-W n` `x`・`:` と `/` の行の編集と `@:` `":`・INSERT の `Ctrl-T` `Ctrl-D` と `smartindent`・`:set whichwrap=`（D136）・`softtabstop` | #2190 #2193 #2191 #2192 #2194 #2213 #1991 |
| 設定 | 字下げ（`shiftwidth` `expandtab` `shiftround` `softtabstop` `smartindent`）・`whichwrap`・クリップボードの共有を `settings.v8` に保存し、設定の面の「編集」の節から選べる。**Vim のクリップボードの共有は既定オン**（D142・D148・D155） | #2232 #1991 |
| 言語サーバー | 補完のゴーストテキスト（既定オン・D131）・名前の打ち始めで補完が開く（通常モードは既定オン・Vim は既定オフ）・補完のスニペットを穴埋めで入れる（既定オン）・補完の確定と一緒の別の書き換え（自動の import・既定オン）・補完の面の左端と補足の切り方（D152・D168）・PowerShell の言語サーバーと VS Code の拡張の置き場（D132 の (2)） | #2137 #2257 #2258 #2266 #2267 #2268 #2269 #2136 |
| スニペット | 自分で登録するスニペット（`%LOCALAPPDATA%\NeNeNib\snippets` の VS Code 形式・補完の面と prefix ＋ Tab・最初の frame の後に裏で 1 回読む・D169） | #2264 #2273 |
| 直し | Alt の空打ちの後に次の鍵 1 つが消えた（1.3.0 で再現）・Ctrl+P の `!` で 16 バイト以上の検索語の解放済みの記憶の読み（1.3.0 にも在った）・10 万行以上の行番号の上の桁の欠け（D153） | #2227 #2244 #1936 |

使う人から見えない物: 自動退避の試験の上限（#2049）・替え玉と窓のタイマーの番号の試験（#2217）・Debug の記号の許可の表と clang-format（#2203）・道具 `idle-play-cpu.py`（#2222）・操作の途中の判定を 1 本に（#2241）・名前を変えたタブの言語サーバーの文書を古い URI で閉じる（#2230）・設定の面の行の名前の切り方（#2262）・画面の先頭の送りを打鍵の replace から外す（#2274・#2269 で落ちた連打の速さを戻した）・速さの守り（#2276 #2286）・分岐の網羅率の試験（#2275）・README と手引き（#2265 と PR #2300・リポジトリの文書で製品には入らない）。

入らない物: 上の「決め」の「入らない物」。

**この版が書く設定の版と鍵の集合**（ADR 0170 の 2026-11-16 と 2026-12-09 の追補）: 1.4.0 は `settings.v8` を書く最初の公開版で、v8 の鍵の集合はここで閉じる（D141・D155）。鍵は、`encode_settings`（`src/adapters/win32/SettingsCodec.cpp`）が書く順に `version`（`8`）`colorscheme` `font_family` `font_size` `guide` `wrap` `ui_language` `lsp` `explorer` `root` `features` `ignorecase` `smartcase` `relativenumber` `scrolloff` `explorer_width` `autoindent` `finder_preview` `caret_motion` `caret_motion_time` `caret_sparks` `pane_resize_step` `pane_resize_step_vim` `indent_guide_style` `indent_guide_color_count` `indent_guide_highlight_current` `indent_guide_width` `list_eol` `list_tab` `list_wide_space` `list_space`（ここまでが v7 の鍵・1.3.0 の記録の同じ段）と、v8 で足した 7 つ `shiftwidth`（既定 `8`）`expandtab`（既定 `off`）`shiftround`（既定 `off`）`softtabstop`（既定 `0`）`smartindent`（既定 `off`）`whichwrap`（既定 `b,s`）`clipboard`（既定 `unnamed`・空ならオフ）（#1991・#2232・ADR 0196 の 2026-12-09 の追補・ここまで 38 行）。その後ろに `lsp.<language>.command` の行（言語の名前の順）、既定と違うときだけの `mapleader`、`map.<mode>.<lhs>` の行。読む側の鍵の名前の表は同じファイルの `field_names`（`mapleader` を入れて 39 欄）と接頭辞 `lsp.` `map.`。
`features=` に 1.4.0 で足した名前（`src/core/FeatureCosts.hpp`・どれも `FeatureStorage::listed`・`git diff 6ca9b4be` で数えた 12 個）: `ghosttext`（既定オン）`idleplay` `idleplay_ink` `idleplay_pen` `idleplay_unravel`（4 つとも既定オン）`dragdrop`（既定オン）`snippets`（既定オン）`quicksuggest`（既定オン）`quicksuggestvim`（既定オフ）`snippettab`（既定オン）`snippettabvim`（既定オフ）`autoimport`（既定オン）。`features=` の名前は版を上げずに足せる族（D91）なので、v8 を閉じた後も足せる。クリップボードの共有は `features=` の名前ではなく v8 の鍵 `clipboard`（`FeatureStorage::own_key`）。
1.4.0 が書く形の見本は `released_v8_settings`（PR #2302 が置く・`tests/adapters/SettingsReleasedEightTests.{hpp,cpp}` の `verify_released_v8_codec`・`nib_adapter_tests` の中で回る。v8 として読めて値が合うこと・書き戻すと同じバイト列になること・未知の鍵と形の違う値の拒否・v7 として読ませないこと・欠けた鍵の補いを縛る）。1.3.0 の見本 `released_v7_settings`、1.2.0 の `released_v6_settings`、1.1.0 の `released_v5_settings`、1.0.0 の `released_v4_settings` の見本のバイト列は変えておらず、v7 と v6 の見本の試験は「読んで書き戻すと v8 の形になる」に期待を合わせた（`git diff 6ca9b4be -- tests/adapters/SettingsReleased*` は期待の 2 か所だけ）。1.4.0 の後は `settings.v8` に鍵を足さない（足すなら `settings.v9`・CLAUDE.md §2）。**閉じた後も版を上げずに足せる族**は 3 つ: `features=` の名前・`lsp.<name>.command` の行・`map.<mode>.<lhs>` の行。
読む順は `Win32SettingsAdapter.cpp` の `reading_order`（v8 → v7 → v6 → v5 → v4 → v3 → v2 → v1）。`settings.v7`（1.3.0 の書く形）・`settings.v6`（1.2.0）・`settings.v5`（1.1.0）・`settings.v4`（1.0.0）は `settings.v8` が無いときだけ厳密に読み、v7 以前は v8 の 7 つの鍵を既定で補い、bytes のまま残す（`LocalSettingsPath.cpp` の `published` が v7 の経路）。`session.v2` `history.v1` `autosave.v1` と `bookmarks.v1` `folders.v1` の codec は 1.3.0 から変わっていない（`git diff 6ca9b4be 2b31d71b -- src/adapters/win32/{Session,History,Autosave,Bookmark}Codec.*` は空）。新しく書くファイルは `window.v1`（窓の位置と大きさ・`WindowPlacementCodec`・`%LOCALAPPDATA%\NeNeNib\`・窓を閉じるときに書く・1.3.0 は読まない・#2108・ADR 0199）。新しく読む物は `%LOCALAPPDATA%\NeNeNib\snippets\` の下の `<言語>.json` と `*.code-snippets`（使う人が置く・Nib は読むだけで、F1「スニペットのフォルダを開く」がフォルダを作る・#2264・D169）。

Vim の fixture は `tests/vim/fixtures.json` が 7,703 件（1.3.0 の公開元の 7,101 件から +602・`softtabstop` の `soft-tab-*`・`:retab` の `retab-*` ほか）、折り返しの窓の `tests/vim/wrap-fixtures.json` は 402 件で 1.3.0 と同じ（`2b31d71b` と、この PR の直前の main `b27f92e6` で数えて同じ）。

## 公開元

| 項目 | 値 |
| --- | --- |
| 公開元の commit（main） | #2303 の PR の merge の commit（この行を載せた main の commit そのものなので、SHA はここに書けない。梱包の節と `docs/todo/current.md` に書く）（main `2b31d71b` の上に PR #2302・PR #2300・PR #2299・#2303 の PR が入った main の commit。梱包は未実施） |
| 前の公開 | `v1.3.0`（`6ca9b4be36d26797bbf0c9fb3bd6795d4e81daf6`・GitHub 2026-12-05 22:57 JST・Store で公開済み・[記録](release-1.3.0-2026-12-02.md)） |
| 版（`project()`） | `1.4.0`（PR #2302・#2296・main `b27f92e6`） |
| 梱包の作業木 | 未実施 |

## 根拠（再利用する検証）

製品の変更は、まとめ枝ごとの (a)〜(c) と、各変更の独立レビューで受けた。まとめ枝 55〜58 は main の先に積み重ね、hide の試用の後に PR #2285 で 1 回で main に入れた（CI もそのときの 1 回・ADR 0021 の追補）。この PR（#2298）は文書だけで、製品と梱包の道具は変えていない。記録の所在の `O` は `D:/NeNeNib/outputs`。

- (a) 速さのゲート（QLT-014・`eng/measure-speed.py --check`・測る間にビルドの process を数え、無効の条件は結果を見ずに決める）。**判定は、main に入った製品の木 `19d5e815`（まとめ枝 58 の先端の製品の木・main の `6e3d4821` との差は道具の 2 ファイルだけ）の 1 回で、8 benches checked・0 regression・0 unmeasurable**:

  | 木 | 記録 | 起動 / 窓 / 単打（中央値 ms・括弧は 16 MiB を開く） |
  | --- | --- | --- |
  | 58 `19d5e815`（2026-12-15 11:55・有効な 1 回目・ビルドの process 0 / 23） | `O/20261215/gate/gate-int58-19d5e815-valid.log` | **45.547 / 34.421 / 0.508（53.520）**。ほかは burst-200 2.916・burst-200-16mib 3.840（上限 4.340 の内・標本が散った。交互の測り A B C C B A で `59406870`・#2274 だけの版・`19d5e815` に差が無いことを見た・`O/20261215/int58-16mib/`）・palette-5000 1.113・single-long-line 1.134 |
  | 55 `bde725f6`（2026-12-06 23:24・2 回目・0 / 21） | `O/20261206/gate/gate-int55-valid.log` | 43.686 / 32.347 / 0.659（49.896）・0 regression。**1 回目（23:01・`first-gate-int55-valid.log`）は 3 本落ちた**（起動 57.510・16 MiB 72.186・burst-200-16mib 4.49。ビルドの process は 0 / 22 だが、ほかのアプリが約 1 コアを使っていた。それを止めて 1 回だけ測り直した・日報 12-06） |
  | 56 の先端（Release の exe は `a57d5f10`・2026-12-08 12:24・有効な 1 回目・0 / 23） | `O/20261208/gate-int56-valid.log` | 45.405 / 34.534 / 0.575（54.318）・0 regression |
  | 57 | 57 だけのゲートは回していない（58 まで積んでから 1 回・日報 12-08〜12-10） | — |
  | 58 `65b7e4ea`・`59406870`（2026-12-11） | `O/20261211/gate/gate-int58-65b7e4ea-valid.log`（1 回目はビルドの process が在り無効）・`gate-int58-59406870-valid.log` | 44.287 / 32.419 / 0.501（50.308）・43.192 / 32.266 / 0.623（50.150）・どちらも 0 regression |
  | 58 `abc4cb4f`（2026-12-11 23:29・有効・0 / 22） | `O/20261211/gate/gate-int58-abc4cb4f-valid.log` | 43.428 / 32.989 / 0.589（50.187）・**2 本落ちた**（burst-200 4.281・burst-200-16mib 4.506）。原因は #2269 の `replace` で、#2274 で直した（16 MiB の交互の測り `O/20261215/2274-16mib/`）。設計席が #2269 を測らずに受理した誤り（日報 12-11） |
  | 58 の基準の確かめ `59406870`（2026-12-15 08:16・0 / 35） | `O/20261215/gate/gate-base2-59406870-valid.log` | 45.440 / 32.255 / 0.572（56.016）・0 regression。その前の 1 回（07:19）は測定の窓に hide の入力が入ったので、結果を見ずに無効とした（`gate-base-59406870-a1-INVALID-user-input.log`） |

  まとめ枝 55 の PR ごとの測り（`O/20261206/gate/`）: #2108・#2137・#2190 は 0 regression。#2136 と #2138 は 1 回目に 16 MiB を開くが 1 本落ち（66.734 / 65.523 ms・上限 62.236）、機械が落ち着いた後の 1 回だけの測り直しで 0 regression。56〜58 の PR ごとの単独のゲートは無い（まとめ枝の木で受けた）。
  公開元の木と `19d5e815` の製品の入力の差: `git diff 19d5e815 2b31d71b -- src tests eng third_party CMakeLists.txt` は `eng/window_driver.py` と `tests/conformance/test_speed.py` の 2 ファイル（#2286・道具だけ）。#2296 の後は、`git diff 19d5e815 b27f92e6 -- src tests eng third_party CMakeLists.txt` は 6 ファイル（+283 / −5）: 上の道具の 2 ファイルと、#2296 の `CMakeLists.txt`（版の 1 行と試験の翻訳単位 1 つ）・`tests/adapters/` の 3 ファイル（1.4.0 の見本の試験）。`src` と `third_party` の差は空で、製品の exe に効く差は版の数字だけ。よって `19d5e815` の全件・網羅率・速さのゲートの結果を再利用し、測り直さない（QLT-012）。この文書 PR は `docs/` と `CLAUDE.md` と `SPECIFICATION.md` だけを変える（`git diff b27f92e6 <公開元> -- src tests eng third_party CMakeLists.txt` が空であることを梱包の照合で確かめる）。梱包の exe では測らない（1.0.0〜1.3.0 と同じ形）。
- (b) 独立レビュー（読むだけの席・所在の文書が正本。判定は M / m / n＝必須 / 推奨 / 細かい の数で、日報の表か文書の頭の値）:

  | 変更 | レビュー（`O/` の下） | 判定（その後） |
  | --- | --- | --- |
  | #2190（PR #2201） | `20261206/review-2201.md` | 止める 0・直した方がよい 2・細かい 4 → 依頼書 `D:/NeNeNib/briefs/20261206/2201-review-fixes.md` で直した |
  | #2136 #2138 #2108 #2137（PR #2144〜#2146・#2184） | レビューの本文は残っていない。判定の言葉は `D:/NeNeNib/briefs/20261206/{2136,2138,2108,2137}-review-fixes.md` の頭 | どれも「直すべき不具合なし」「統合を止める物なし」（数の記載なし）→ 指摘を各 PR の中で直した |
  | #2207 / #2049 / #2119 段 1 | `20261207/reviews/review-2207.md` / `review-2049.md` / `review-2119-stage1.md` | 0 / 1・0 / 1・0 / 3 → 直した |
  | #2192 / #2166 段 1 | `20261207/reviews/review-2192.md` / `review-2166-stage1.md` | 1 / 4・1 / 4 → M は試験で再現してから直した |
  | #2205 段 1 / 段 2・3 / 窓の絵の写し | `20261207/reviews/review-2205-stage1.md`・`20261208/reviews/review-2205-stage2-3.md`・`20261209/reviews/review-2205-backdrop.md` | 0 / 5・0 / 2 / 6・0 / 3 / 6 → 直した |
  | #2213 | `20261207/reviews/review-2213.md`・`20261208/reviews/review-2213-fixes.md` | 1 / 4 → 再レビュー 1 / 2 / 4 → 直した |
  | #2193 段 1 / #2191 / #2194 段 1 / #2226 | `20261208/reviews/review-2193-stage1.md` / `review-2191.md` / `review-2194-stage1.md` / `review-2226.md` | 1 / 8 / 4・1 / 2 / 9・0 / 3 / 6・0 / 4 / 9 → 全部直した（#2191 の M は `:tabonly!` が未保存を捨てる件で、依頼書の誤り） |
  | #1014 | `20261208/reviews/review-1014.md`・`20261209/reviews/review-1014-b4.md`・`20261210/reviews/1014-b5-review.md` | 1 回目（数は日報に無い）→ 0 / 3 / 8 → 0 / 0 / 5（n-2 は #2241 に起票して 58 で直した） |
  | #2233 / #2234 / #2241 / #2230 | `20261210/reviews/2233-split-review.md` / `2234-fullscreen-review.md` / `2241-midway-review.md` / `2230-lsp-rename-review.md` | 0 / 1 / 7・1 / 3 / 8・0 / 1 / 6・0 / 1 / 6 → 直して受理 |
  | #2231 / #2150 | `20261210/reviews/2231-retab-review.md`・`-2.md` / `2150-comment-review.md`・`-2.md` | 1 / 4 / 5 → 0 / 3 / 4・1 / 4 / 7 → 0 / 0 / 5（`gcgc` は入れず #2245） |
  | #1936 / #2252（#2186 段 1）/ #2250 | `20261210/reviews/1936-gutter-width-review.md` / `2186-drag-stage1-review.md` / `2250-normal-indent-review.md` | 0 / 4 / 6・0 / 4 / 9・0 / 5 / 9 → 直して受理 |
  | #2232（設定 v8・#1991 の段 A・B） | `20261210/reviews/1991-v8-stage-a-review.md`・`1991-v8-stage-b-review.md`・`-2.md` | 段 A 1 / 3 / 5・段 B 0 / 4 / 7 → 0 / 2 / 6 → oracle の実測で決めて直した |
  | #2258 / #2257 | `20261211/reviews/2258-snippet-review.md`・`-2.md` / `2257-quick-suggest-review.md`・`-2.md` | 1 / 5 / 9 → 0 / 1 / 6・1 / 3 / 7 → 0 / 1 / 4 → 直した |
  | #2260 #2261 #2262 | `20261211/reviews/2259-eye-fixes-review.md` | 0 / 2 / 6 → 直した |
  | #2264 / #2266 | `20261211/reviews/2264-user-snippets-review.md`・`-2.md` / `2266-additional-edits-review.md`・`-2.md` | 1 / 6 / 11 → 2 / 1 / 7 → 直した・1 / 4 / 7 → 0 / 3 / 5 → 直した |
  | #2267 #2268 | 専用の文書は無い（日報 12-11 の表に 0 / 0・受理） | 0 / 0 |
  | #2269 | `20261211/reviews/2269-eye3-fixes-review.md` | 0 / 3 / 8。席の直しは設計席が差分を読んで受理し、再レビューは出していない（速さの退行が後で #2274 になった） |
  | 独立レビューなし | #2227・`idle-play-cpu.py`（#2222）・#2244（差分 8 行・日報 12-10）・#2273・#2274・#2275・#2276・#2281・#2282・#2286・#2203 と #2217 の取り込みの直し | 設計席が差分を読んで受理（#2227 と #2222 の道具は日報に理由の記載が無い） |

- (c) CI と手元の全件: CI は PR #2285 の merge の道具の 1 回 [49575517965](https://github.com/hideyukiMORI/nene-nib/actions/runs/49575517965)（`workflow_dispatch`・PR の head `4ad03271`・2026-12-16 00:24〜01:42 JST・success・ログ `O/20261216/merge-2285.log`）。55・56・57 はまとめ枝ごとの CI を回していない（58 と一緒の 1 回）。
  手元の全件の検証（`eng/check.ps1 -Full` の段）:
  - **58 `19d5e815`**: 13 段（conformance・test-conformance・validate-git・format-check・Debug の configure と build・conformance `--build-dir`・symbols・ctest・probe-smoke・coverage・prove-gates・diff-check）が全部 OK。CTest 29 / 29（TIMEOUT 0）・probe-smoke 293 / 293・prove-gates 33。Release（`NeNeNib` `nib_fake_language_server`）は警告 0（exe 5,903,872 バイト・SHA-256 `399e408cd64e38e621215bc20e6f75592bbf441fc487f5f76d24b6cee09638d4`）。記録 `O/20261215/prepr/report.md`。表の数: contracts 167・scopes 192・groups 68（PR #2285 の本文）。
  - 58 `abc4cb4f`（12-11）: 速さの 2 本と網羅率 89.78%（37,907 / 42,224）で 2 段が落ち、#2274 と #2275 で直した（`O/20261211/prepr/report.md`）。
  - 56 の先端: 全件 `verify-8`（ctest 27 本のうち `nib_window` の件数の試験 1 本を直して合格・symbols 0・conformance 0・Release の全 target・日報 12-08）。55 `bde725f6`: fixture の全件の再生・Debug と Release のビルド・conformance・symbols・format（日報 12-06・段ごとの表は無い）。57 だけの全件は無い（12-09 の試しの全件は clang-cl が `0xc0000142` で落ちて無効・日報 12-09）。
  - 組み直した `4ad03271`: `git diff e3899807 4ad03271 -- . ':!docs' ':!SPECIFICATION.md' ':!CLAUDE.md' ':!README.md'` が空なので、`19d5e815` の 13 段・Release・速さのゲートを再利用した（ADR 0021）。組み直した後に conformance 0・`validate-git.ps1`（55 commit）・PR 本文の検査を回した（日報 12-16）。
  網羅率（QLT-009・90%）: `19d5e815` の 13 段の coverage で **90.683%**（分岐 38,319 / 42,256）で合格。1.3.0 の公開の候補の木は 90.24%（32,851 / 36,404）。閾値と `eng/coverage-policy.json` は変えていない。
- (d) 施主の試用（D41）: **55〜58 を 1 回で**、2026-12-15 の夕方〜夜に hide が試用の exe `D:/NeNeNib/evidence/int58-trial/NeNeNib-19d5e815.exe`（SHA-256 を記録と照合して一致）で見て「試用した。大丈夫そう。」（手引き `D:/NeNeNib/evidence/int58-trial/playground/TRIAL.md`・遊び場は同じ `playground/`・日報 2026-12-16）。不具合の指摘は無い。その前に、55 と 56 を一緒にした exe（`D:/NeNeNib/evidence/int56-trial/`・`a57d5f10`）を 2026-12-09 に hide が使い、感想 8 つ（D142）が 58 の #2150 #1991 #2231 #2232 #2233 #2234 になった。
  - 実機で見ていない物: 複数モニター・DPI の違う画面での窓の位置（55 は設計席が 4 台で見た・`D:/NeNeNib/evidence/int55-eye/`）・2 枠・clangd ほか（引き継ぎ 12-11）。本番の MSIX での確かめ: 未実施（梱包の後・上の「決め」のとおり自己署名での導入は回さない）。
- (e) 梱包の道具の試験と、この PR の検証: 梱包の道具（`eng/package-release.{ps1,py}` `eng/package-msix.{ps1,py}`）は 1.3.0 の公開元から変わっていない（`git diff 6ca9b4be 2b31d71b -- eng` は上の「製品の外」の 15 ファイル）。その後 #2303 で `eng/package-release.py` の `platform_dlls` とその試験だけを直した（製品のソースは変えていない）。`eng/test-package-release.py` と `tests.conformance.test_package_msix` は test-conformance の中で、`nib_tests --version-info` は全件で、版を上げた木（PR #2302・手元は `nib_adapter_tests` pass 2362 checks・CTest の `nib_adapters` と `nib_themes` 2/2・test-conformance 634 OK・CI の走り [49667439096](https://github.com/hideyukiMORI/nene-nib/actions/runs/49667439096) は `check` と `build-and-test` が success）で回る。
  この PR（#2298・文書だけ）の検証は PR の本文（`python eng/conformance.py`・`eng/validate-git.ps1`・`git diff --check`）。製品を変えないのでビルドと試験は回していない。

## 既知の限界

1.3.0 の記録の「既知の限界」を引き継ぐ。下は 1.4.0 で外す物と足す物（どれを公開の文に書くかは設計席が決める。公開の文の下書きは `D:/NeNeNib/evidence/v1.4.0-release/release-notes.md` の「既知の制限」で、文書の席が 2026-12-16 に main と照らした・根拠は `whats-in-1.4.0.md` の D）。

**1.3.0 の限界から外す物**（1.4.0 で入った・直った）:

- 「Vim の `shiftwidth` `expandtab` `shiftround` は保存せず、起動し直すと既定に戻る。`expandtab` でも INSERT の Tab は Tab の 1 文字のまま」（#2232 で保存・#1991 で `softtabstop` と `expandtab` の Tab。`tabstop` が 8 のままなのは残る）。
- 「補完は…スニペットの跳び先を入れない」（#2258）。
- 「左の木は新しいファイルを保存してもフォルダを開き直すまで変わらない」「木からファイルを作る・名前を変える・消すことは出来ない」（#2226・#1014）。
- 「`:g` のほかの命令と `:sort` は断る」は「`:g` の中は `d` `s` `m` `t` `j` `>` `<` まで」に狭めた（#2193）。

**1.4.0 で足す物**（細目は `release-notes.md` の「既知の制限」の「この版の新しい物」「この版で足した編集の物」）:

- 外で変わったことに気付くのは保存の時だけ（窓に戻ったときの知らせ・タブの印は後の段・D134 の (4)）。64 MiB を超えるファイルは読み直せない。自動退避から戻した文書の最初の保存は確かめない。
- エクスプローラーの `/` `?` は見えている行だけ。切り取り・コピー・貼り付け・ドラッグ・Nib の中の undo は無い（ごみ箱から戻すのは Windows）。名前を変えたファイルの脇のタブは、アクティブになるまで言語サーバーの診断が出ない（#2230）。
- 窓を 2 つ開いていたら、最後に閉じた窓の位置が残る。全画面の間、設定の面と右クリックのメニューが開いていると F11 が効かない。
- 選んだ文字のドラッグは通常モード・1 つの文書・操作中の枠の中だけ。帯とステータスバーの上で離すと端の行へ落ちる（#2259・設計どおり・形は 1.4.0 の後に決める）。
- コメントの切り替えに `gcgc` `gcu` と `gc` のテキストオブジェクトは無い・ブロックの記号の言語は 1 行ずつ囲む。字下げの一括の変換にキーは無く、`:retab` は幅 `0` `8` だけ。Emmet にキーは無い（F1 から）。
- 補完とスニペットの限界（場所 64・深さ 16・鏡と選択肢と変換は無い・録画中は穴埋めにならない・打ち始めの補完は `:syntax off` と巨大な行でコメントと文字列を見分けない・別の書き換えは矩形の INSERT と録画と再生と `.` では当てない・rust-analyzer の import の候補は出ない #2270・自分で登録するスニペットの `include` `exclude` と日付・クリップボード・乱数の変数は無い・フォルダを見張らない・**Store 版のスニペットの置き場は未実測**）。
- ゴーストテキストは行末だけで、Vim の `Ctrl-N` の一覧では出ない。PowerShell Editor Services は `%TEMP%\PowerShellEditorServices\` にログを残し、VS Code が拡張を更新すると選び直しが要る。
- 設定の互換（D91・D141）: 1.4.0 で設定を変えると `settings.v8` ができ、それ以後 1.3.0 で変えた設定（`settings.v7` に入る）は 1.4.0 から見えず、1.4.0 で変えた設定は 1.3.0 から見えない。`window.v1` は 1.3.0 が読まない。1.3.0 の exe に `settings.v8` が在る置き場を渡して壊れないかは、実機で確かめていない（`D:/NeNeNib/evidence/v1.4.0-release/README.md` の未確認 15）。
- **frame の待ちが 1 秒で切れると、作り直しを試さずに「描画できなくなったので閉じます」へ入る**（#2287・1.4.0 に入れない・設計席の決め 2026-12-16。直しの枝 `fix/2287-frame-wait-recovery` は検査 13 段と速さのゲートまで済み、ADR 0133 の追補を含むので 1.4.0 の後）。「保存しますか」は通るので、本文は失わない。
- 2 枠の間を F6 で行き来すると、戻った枠の選択が消える（#2283・1.3.0 でも同じ・ADR 0148 の決定 3 どおり・hide の答え待ち）。
- 各レビューの「後続」と「軽い指摘」のうち公開の文に書く物は `release-notes.md` の「既知の制限」の節のとおり。

## 残るリスク（公開の前）

- **自己署名での導入の確かめと WACK は、この公開では回していない**（管理者の手が要り、hide が外回り。hide の決め 2026-12-16「Wack無しで今回はいい」）。1.3.0 は WACK `PASS`。1.4.0 は通信・購入・広告を足していないが、新しく読み書きするファイル（`window.v1`・`snippets` の下）と、packaged のとき `%LOCALAPPDATA%` がどこに写るか（ADR 0186・Store 版のスニペットの置き場）は Store 版の実機で見ていない。packaged の確かめの代わりに何を見たかは、梱包の後に設計席が「梱包」の節に書く。
- hide の試用は 55〜58 を 1 回で、答えは「大丈夫そう」の一言（2026-12-16）。個々の観点（#2259 の落とし先・ドラッグの既定オン・分割の線と幕の濃さ・全画面）は今の形で確定したと読んだ。実機でまだ誰も見ていない物（複数モニター・DPI の違う画面・2 枠・clangd ほか）は引き継ぎ `docs/handoffs/2026-12-11.md` のとおり。
- 試用の exe と速さのゲートと全件の 13 段は `19d5e815` の木。main との差は道具の `eng/window_driver.py` と `tests/conformance/test_speed.py` の 2 ファイルだけ（`git diff 19d5e815 2b31d71b -- src tests eng third_party CMakeLists.txt`・#2286 の `become_dpi_aware`・+48 / −3）で、製品の入力は同じ。#2296 の後は、`git diff 19d5e815 b27f92e6 -- src tests eng third_party CMakeLists.txt` は 6 ファイル（+283 / −5）: 上の道具の 2 ファイルと、#2296 の `CMakeLists.txt`（版の 1 行と試験の翻訳単位 1 つ）・`tests/adapters/` の 3 ファイル（1.4.0 の見本の試験）。`src` と `third_party` の差は空で、製品の exe に効く差は版の数字だけ。
- #2284（Debug の `nib_probe_expectations` が約 50 秒で CTest の TIMEOUT 60 秒に近い）は 1.4.0 に入れない。製品のコードではなく試験の所要。直しの枝 `fix/2284-probe-expectations-split` は 1.4.0 の後。
- #2276 の 1 打鍵の確保の回数（Release の列も判定する）は、PR #2285 の CI（走り 49575517965）が success だった。CI の Release でその列が手元と同じ値だったかは、この席は CI のログで確かめていない（PR #2285 の本文の「未了」）。言語サーバーありのベンチ（`lsp-single-key` の起点と枝・`feature_costs`）は測っていない（打ち始めの補完がならしの `w` で要求を 1 通出す・基準値は動かさない）。
- Vim のクリップボードの共有が既定オンになったので、1.3.0 から上げた人の `x` `dd` `y` が Windows のクリップボードを書き換える（D148・公開の文の「変わった所」に 1 行）。
- 1.3.0 の申請の持ち越し（Partner Center の「新しい申請」のボタンの名前・貼れなかった欄・年齢区分のアンケート・`runFullTrust` の理由の欄は毎回貼る・`D:/NeNeNib/evidence/v1.3.0-release/lessons-for-next.md` の 5）は hide の確かめ。

## 梱包

2 回目（公開元 `1b699c86`・作業木 `D:/NeNeNib/worktrees/v1.4.0`）で通った。物は exe `NeNeNib.exe`（5,903,872 bytes・SHA-256 `1a1b9d59e9e1fa7de71f8265f3925002038f176cdba23f6ad7c62a8a349aa8c4`）・ZIP `NeNeNib-1.4.0-windows-x64.zip`（2,408,119 bytes・`ddeedb5e42fd8903f89ac9892db22bed21925f2b496477d30adcfac986b8b90e`）・Store 用 MSIX `NeNeNib-1.4.0.0-windows-x64-store.msix`（2,556,415 bytes・`abc7e32380caa67b1060deab121ec11d5baffe53116a80b4b3da3f26ddb814ca`）。照合の全部は `D:/NeNeNib/evidence/v1.4.0-release/final-verification.md`（短い起動 pass・自己署名の導入と WACK は回していない）。

**1 回目（2026-12-16 09:12〜09:19 JST・公開元を `02bd8084` とした木）は失敗**: Release のビルドは通り、`eng/package-release.py` の import の検査が `Missing or undeclared dynamic imports: {'api-ms-win-shcore-scaling-l1-1-1.dll'}` で止めた。ZIP と MSIX は作っていない。`shcore` は #2108 で `eng/architecture.json` に宣言済み（ADR 0199 の決定 5）だが、exe には API set の名前で載り、検査は「宣言の名前 + `.dll`」としか比べていなかった。#2303 で、宣言した library と API set の名前の表を 1 行置いた。library を宣言していない木と、表に無い API set は今までどおり落ちる（`eng/test-package-release.py`）。1 回目の exe の import 16 個は、直した検査で全部が宣言済みと出た。途中の出力は `D:/NeNeNib/releases/v1.4.0-failed-02bd8084/`。

## GitHub の公開

tag `v1.4.0` → 公開元 `1b699c862dc4976801a96040c8e5c3698643c33b`・https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.4.0 ・publishedAt 2026-12-17T23:57:09Z（2026-12-18 08:57 JST）・release id 487193595・添付は `NeNeNib-1.4.0-windows-x64.zip`（SHA-256 `ddeedb5e42fd8903f89ac9892db22bed21925f2b496477d30adcfac986b8b90e`）と `SHA256SUMS`。本文は日本語・英語・簡体中文の 3 段（D129 の (2)）。再取得の照合 `verify-publication.py` は pass（記録 `D:/NeNeNib/releases/v1.4.0/zip/publication-verification.json`・ログ `D:/NeNeNib/outputs/20261218/verify-publication-140.log`）。公開は hide の許可（2026-12-17）を受けて設計席が行った。

## Microsoft Store の提出

更新の申請（Submission 6）は 2026-12-16 10:53 JST ごろ提出した（hide の了承 2026-12-16・載せた物と変えていない物は `D:/NeNeNib/evidence/v1.4.0-release/final-verification.md`・[submission.md](../store/submission.md)）。**2026-12-18 08:56 JST に、公開の目録（displaycatalog・市場 JP と US）が 1.4.0.0 に変わったのを設計席が確かめた**（08:46 の時点は 1.3.0.0）。認定の時刻そのものは紙に無い。WACK は回していない（hide の決め 2026-12-16）。この PC の Store 版は確かめた時点で `1.3.0.0`（`Get-AppxPackage *NeNeNib*`・更新はしていない）。

## 公開の結果

公開版は 1.4.0（Microsoft Store と GitHub）。公開元は main `1b699c862dc4976801a96040c8e5c3698643c33b`。GitHub の再取得の照合は pass。`settings.v8` の鍵の集合はこの版で閉じた（足すなら `settings.v9`・見本 `released_v8_settings`）。main の凍結はここで解き、次の版（1.5.0・D142 D143 D171）の PR を入れる。
