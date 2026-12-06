# 1.3.0 の公開（2026-12-02・公開の記録の前半）

公開の記録の前半（席 P6・#2124・節立ては [release-1.2.0-2026-11-25.md](release-1.2.0-2026-11-25.md) と同じ）。この PR で書いたのは「決め」・「範囲」と表・「中身の一覧」・「この版が書く設定の版と鍵の集合」・「公開元」の分かる所・「根拠」・「既知の限界」・「残るリスク」で、**「梱包」「GitHub の公開」「Microsoft Store の提出」「公開の結果」は設計席が本番の梱包と公開の後に埋める**。**この記録を置いた時点では、1.3.0 はまだ梱包も公開も申請もしていない**（公開版は 1.2.0・公開元 `b8f0a919`）。
**追記（2026-12-05・#2139）**: 梱包・Store の申請と認定・GitHub の公開まで済み、下の 4 節を埋めた。公開版は 1.3.0。
この文書 PR（#2124）の merge の commit が 1.3.0 の公開元になる（1.0.0 / 1.1.0 / 1.2.0 と同じ形）。1.3.0 は Microsoft Store の 4 回目の申請（3 回目の「更新」）。手順の正本は [DEVELOPMENT_WORKFLOW.md](../DEVELOPMENT_WORKFLOW.md) の公開の節、Store の欄は [submission.md](../store/submission.md) と [msix.md](../store/msix.md)、掲載文は [listing.md](../store/listing.md)（PR #2118）、スクリーンショットは [screenshots.md](../store/screenshots.md)（PR #2123）、リポジトリの外の手順と道具は `D:/NeNeNib/evidence/v1.3.0-release/`（手順書 `README.md` `hide-checklist.md`・決めの一覧 `open-questions.md`・公開の文の下書き `release-notes.md`）。

## 決め（2026-12-01〜12-02・施主 hide）

- **次の版は 1.3.0**（MSIX と Store の版は `1.3.0.0`・SPECIFICATION の D127）。版の入力は `CMakeLists.txt` の `project(... VERSION)` の 1 か所で、PR #2113（#2112・main `fd15013f`）で `1.2.0` → `1.3.0` に上げた。
- 1.3.0 の中身（D127 とその 2026-12-01 夜の追記）: まとめ枝 53（クイックフィックスと 1.2.0 の後の直し・PR #2092）＋ hide の試用の後の不可視文字（#1977）・Vim の `shiftwidth` `expandtab` `shiftround`（#2088・D124 の段 1）・括弧の色分け（#2093）・大きさと字体のプレビュー（#1731）・マークの一覧（#1932 の段 M1・#2100）（ここまでまとめ枝 54・PR #2110）＋ root のブックマーク（#1978 の段 R1・#2102・単独の PR #2109）。マークの一覧と root のブックマークの形は D128（見本の 5 問ともおすすめ）。
- **1.3.0 は `settings.v7` を書く最初の公開版で、v7 の鍵の集合はこの版で閉じる**（D129 の (1)・D91 の続き・下の「この版が書く設定の版と鍵の集合」）。字下げの幅と Tab / 空白の保存（D124 の段 2）は `settings.v8` で足す。
- **GitHub の Release の本文は日本語・英語・簡体中文の 3 段**（D129 の (2)・D120 の 2 言語から変えた）。
- **Store のスクリーンショットは公開元の Release の exe で撮り直す**（D129 の (3)）。撮り直した 5 枚 × 3 言語と、hide の 2026-12-02 夜の決めで足した 6 枚目（既定オフの飾り 3 つを点けた絵・説明に既定オフと書く）は PR #2123（#2122・main `a3a55317`）の `screenshots.md` と `D:/NeNeNib/evidence/store-1.3.0/manifest.json`（撮った exe は main `e4679381` の Release・製品の入力は公開元と同じ・下の「公開元」）。
- 入らない物: 字下げの段 2 以降（`softtabstop` と INSERT の Tab の鍵・`:setlocal`・推し当て・保存）・ブラケットペアガイド（#1976・D125）・構文の色の役の分け（#1974・D126）・フォルダの一覧のプレビュー（ADR 0198 の決定 6・段 R2）。
- 1.3.0 で main を凍結するかは設計席が CLAUDE.md §6 に書く（1.2.0 は D116 で凍結し、公開で解いた）。

**範囲**: 1.2.0 の公開元 `b8f0a919917a1f645bb29e0e65ce0872e9094354` から、公開元 この文書 PR（#2124）の merge の commit（この記録を載せた main の commit そのものなので、SHA はここに書けない。梱包の節と `docs/todo/current.md` に書く） までの main。この PR の起点 main `a3a55317` で数えると、`git log --oneline b8f0a919..a3a55317` は 39 本（first-parent も同じ 39 本・まとめ枝は rebase merge で 1 PR = 1 commit）、`git diff --shortstat b8f0a919 a3a55317 -- src` は 185 ファイル（+7,066 / −996）・`-- tests` は 72 ファイル（+6,598 / −414）。公開元での本数は 39 本 ＋ この文書 PR の 1 本 = 40 本（この PR は文書だけなので `src` の数は変わらない）。製品の変更は次のまとめ枝と単独の PR で入った（日付は JST・「main」は main に入った commit・「枝」はまとめ枝の上の SHA で rebase merge の後の main の SHA ではない）。

| まとめ枝 / 単独 | PR（merge） | 製品の変更（Issue / 元の PR / main） |
| --- | --- | --- |
| 単独 | PR #2080（2026-11-28 21:19 squash merge・main `8232f90f`） | 日本語の画面ではキーを「鍵」ではなく「キー」と書く（#2079・日本語の 3 文の字面と試験 3 か所） |
| 53（#2085） | PR #2092（2026-12-01 12:49 rebase merge・main `e1cf4ce8`・10 commit。枝 `chore/2085-integration-53`・起点 main `8232f90f`・先端 `31b4ed0f`・`git diff 31b4ed0f e1cf4ce8` は空） | 言語サーバーの編集の写しにパスを持たせ、名前を付けて保存の後の当て先を断る（#2042 / PR #2056 / `bc95e946`）・言語サーバーの記録の行の ESC の列と U+2028 / U+2029（#2017 / PR #2043 / `2e9141b9`）・`let mapleader=` の値を Vim の文字列として 1 字ずつ（#2018 / PR #2044 / `dd6f219f`）・Ex の範囲の番地と足しと区切りの前の空白（#2019 / PR #2045 / `62739f94`）・全面プレビューの間の起動の問いの答えとブックマーク（#2031 / PR #2046 / `76172d35`・試験と ADR 0155）・クイックフィックス（#2005 / PR #2022 / `b7d3480b`・Ctrl+. と `gra`・Ctrl+P の `=`）・全面のプレビューに入った後に届いた整形と名前の変更の答えを断る（#2057 / PR #2060 / `a3cdbd4a`）・README・仕様・ADR の食い違い（#2081 / PR #2086 / `04891554`・文書だけ）・autoindent の説明と LSP の案内の文（#2087 / PR #2090 / `259324e4`）・範囲だけの Ex の行（#2048 / PR #2089 / `e1cf4ce8`） |
| 54（#2105） | PR #2110（2026-12-02 16:14 rebase merge・main `e32b7f6d`・6 commit。枝 `chore/2105-integration-54`・main `eff68bb0` の上に積み直した先端 `4cd6917b`・`git diff 4cd6917b e32b7f6d` は空） | 不可視文字の印（#1977 / PR #2047 / 枝 `7df28ff2` / main `1d4d720f`・既定オフ・`settings.v7`）・括弧の色分け（#2093 / PR #2096 / 枝 `c3d97ac0` / main `4b358589`・既定オフ・`:set bracketcolors`）・Vim の `shiftwidth` `expandtab` `shiftround`（#2088 / PR #2091 / 枝 `c599540a` / main `9edb5c62`）・`:set fontsize=` と `:set guifont=` の候補を決める前に本文で見せる（#1731 / PR #2097 / 枝 `7cef9967` / main `cce57e39`）・マークの一覧と `:marks` `:delmarks`（#2100 / PR #2101 / 枝 `1278cc86` / main `b3715e38`）・設計席の試験の直し（枝 `4cd6917b` / main `e32b7f6d`・製品のコードは不変・プローブの写しと期待・`settings.v6.lock` の片付け） |
| 単独 | PR #2113（2026-12-02 17:33 squash merge・main `fd15013f`） | 版を 1.3.0 に上げる（#2112・製品の入力は `CMakeLists.txt` の版の 1 行・README と manual 3 言語の `settings.v7`） |
| 単独 | PR #2114（2026-12-02 18:13 squash merge・main `5c1d0a63`） | 1.3.0 の書く `settings.v7` の見本 `released_v7_settings`（#2111・試験だけ） |
| 単独 | PR #2109（2026-12-02 21:42 squash merge・main `b467b369`・head `04db0a20`） | root をブックマークし、Ctrl+P の `*` の一覧で選ぶと root を切り替える（#2102・ADR 0198 の決定 1〜5・新しいファイル `folders.v1`） |

製品の外: 文書の PR（日報と引き継ぎ・仕様の D124〜D129・ADR 0197 / 0198・1.2.0 の公開の結果・README・手引き `docs/manual/` の日英中 10 章 #2077・画像・Store の掲載文 #2117 とスクリーンショット #2122・宣伝の履歴 #2120）。`eng/` の差は `conformance.py`（#1977）・`measure-speed.py`（#1977 #2093・任意のベンチ `list-single-key` `bracketcolors-single-key`）・`verify-settings.py`（#1977）・`window_driver.py`（#1977 #2102・`settings.v7` と `folders.v1` に合わせた確かめの道具）・`eng/release/README.txt.in`（#1977 #2102・ZIP の `README.txt` の設定のファイルの名前・3 行の置き換え）の 5 ファイルで、梱包の道具（`eng/package-release.{ps1,py}` `eng/package-msix.{ps1,py}`）は 1.2.0 の公開元から変わっていない。

**中身の一覧**（使う人から見える物。言語サーバーの機能は言語サーバーがオフ（既定・D60）なら見えない）:

| 群 | 変更 | Issue |
| --- | --- | --- |
| 本文の飾り | 不可視文字の印（改行・Tab・全角空白・空白。既定オフ・`:set list`・種類ごとのスイッチ `:set nolisteol` `nolisttab` `nolistwidespace` `listspace=`） | #1977 |
| 本文の飾り | 括弧を深さで虹の色に塗る（既定オフ・`:set bracketcolors`・文字列とコメントの中は数えない） | #2093 |
| Vim | `:set shiftwidth=` `expandtab` `shiftround` が `>` `<`（行・VISUAL・矩形・回数・`.`）と autoindent に効く（既定は今まで同じ `sw=8 noet nosr`・窓を閉じるまで覚え、保存しない・D124 の段 1） | #2088 |
| Vim | マークの一覧（Ctrl+P の `'`・`:marks`・`:delmarks` `:delmarks!`・D128） | #2100 |
| Vim | 範囲だけの Ex の行（`:+2` `:'a` `:1,3` `:%`）は最後の番地の行の最初の字へ動く（オペレータの後も同じ行き先） | #2048 |
| Vim | Ex の範囲で番地・足し・区切りの前の空白を読み飛ばす・`let mapleader=` を Vim の文字列として 1 字ずつ読む | #2019 #2018 |
| 設定 | `:set fontsize=` と `:set guifont=` の候補に焦点を動かすと、決める前に本文で見せる（8〜40 pt の 0.5 刻み・Esc で戻る・保存は Enter のときだけ） | #1731 |
| ブックマーク | root のフォルダのブックマーク（F1 の「今のフォルダのブックマーク」・Ctrl+P の `*` でフォルダが先・選ぶと root が変わる・`folders.v1`・D128） | #2102 |
| 言語サーバー | クイックフィックス（Ctrl+.・Vim の `gra`・F1・Ctrl+P の `=`・選ぶと当て、元に戻すで戻る） | #2005 |
| 言語サーバー | 名前を付けて保存で別のパスにした後に届いた答えを当てずに断る（1.2.0 の既知の限界の穴・#2042）・全面のプレビューに入った後に届いた整形と名前の変更の答えを断る | #2042 #2057 |
| 言語サーバー | 言語サーバーの記録（`:LspLog`）の行から端末の制御の列を落とし、U+2028 / U+2029 を見える形で写す | #2017 |
| 画面の文 | 日本語の画面でキーを「キー」と書く・autoindent の説明を「Vim のモードで」・LSP がオフのときの案内を `:set lsp` に | #2079 #2087 |

使う人から見えない物: 全面プレビューの間の起動の問いの答えとブックマークの試験と ADR 0155 の根拠（#2031）・`released_v7_settings`（#2111）・まとめ枝 54 の試験の直し・文書の食い違いの直し（#2081）。手引き `docs/manual/`（#2077）はリポジトリの文書で、製品には入らない。

入らない物: 上の「決め」の「入らない物」。

**この版が書く設定の版と鍵の集合**（ADR 0170 の 2026-11-16 の追補の 4）: 1.3.0 は `settings.v7` を書く最初の公開版で、v7 の鍵の集合はここで閉じる（D129）。鍵は、`encode_settings`（`src/adapters/win32/SettingsCodec.cpp`）が書く順に `version` `colorscheme` `font_family` `font_size` `guide` `wrap` `ui_language` `lsp` `explorer` `root` `features` `ignorecase` `smartcase` `relativenumber` `scrolloff` `explorer_width` `autoindent` `finder_preview` `caret_motion` `caret_motion_time` `caret_sparks` `pane_resize_step` `pane_resize_step_vim` `indent_guide_style` `indent_guide_color_count` `indent_guide_highlight_current` `indent_guide_width`（ここまでが v6 の鍵・1.2.0 の記録の同じ段）と、v7 で足した不可視文字の `list_eol`（既定 on）`list_tab`（既定 on）`list_wide_space`（既定 on）`list_space`（既定 `trail`・ほかに `all` `off`）の 4 つ（#1977・ADR 0193 の決定 4 と 2026-11-24 の追補 2・ここまで 31 行）。その後ろに `lsp.<language>.command` の行（言語の名前の順）、既定と違うときだけの `mapleader`、`map.<mode>.<lhs>` の行。読む側の鍵の名前の表は同じファイルの `field_names`（`mapleader` を入れて 32 欄）と接頭辞 `lsp.` `map.`。印を出すかどうか（`list`）と括弧の色分け（`bracketcolors`）は値の鍵ではなく `features=` の名前（`src/core/FeatureCosts.hpp` の `FeatureStorage::listed`）。Vim の `shiftwidth` `expandtab` `shiftround` は保存しないので鍵は無い（保存は D124 の段 2 で `settings.v8`）。
1.3.0 が書く形の見本は `released_v7_settings`（`tests/adapters/SettingsReleasedSevenTests.hpp`・v7 の 4 つと v6 の 9 つの鍵が全部既定でない値・`features=minimap,indentguides,list,bracketcolors`・表に無い言語の `lsp.later-lang.command` の行・`mapleader`・`map.i.jj` の行）で、試験 `verify_released_v7_codec`（`verify_settings_v7_codec` から呼ぶ）が、読むと値が戻る・書き戻すとバイト列が一致する・未知の鍵（v8 の予定の `shiftwidth` `expandtab` と公開前の古いインデントガイドの名前を含む）と v7 の 4 つの鍵の形の違う値と 2 行目は `malformed`・v7 を v6 として、1.2.0 の v6 を v7 として読まない（`unsupported_version`）・後から足した 13 の鍵の行が欠けたら既定を補う、を縛る（PR #2114）。1.2.0 の見本 `released_v6_settings`、1.1.0 の `released_v5_settings`、1.0.0 の `released_v4_settings` の試験は変えていない。1.3.0 の後は `settings.v7` に鍵を足さない（足すなら `settings.v8`・CLAUDE.md §2）。**閉じた後も版を上げずに足せる族**は 3 つ: `features=` の名前・`lsp.<name>.command` の行・`map.<mode>.<lhs>` の行。
読む順は `Win32SettingsAdapter.cpp` の `reading_order`（v7 → v6 → v5 → v4 → v3 → v2 → v1）。`settings.v6`（1.2.0 の書く形）・`settings.v5`（1.1.0）・`settings.v4`（1.0.0）は `settings.v7` が無いときだけ厳密に読み、v6 以前は `list_eol=on` `list_tab=on` `list_wide_space=on` `list_space=trail` を補い、bytes のまま残す。`session.v2` `history.v1` `autosave.v1` の codec は 1.2.0 から変わっていない（`git diff b8f0a919 a3a55317 -- src/adapters/win32/{Session,History,Autosave}Codec.*` は空）。`BookmarkCodec` は `bookmarks.v1` と新しい `folders.v1` が同じ形の読み書き `decode_bookmark_paths` / `encode_bookmark_paths` を共用するように分けた（#2102）が、`bookmarks.v1` の形（`version=1` と 1 行 1 パス・上限 1,024 行）は変えていない。`folders.v1` は新しいファイル（`%LOCALAPPDATA%\NeNeNib\`・1.2.0 は読まない・PRIVACY.md の表に足した）。

Vim の fixture は `tests/vim/fixtures.json` が 7,101 件（1.2.0 の公開元の 6,892 件から +209・範囲だけの Ex の行・字下げ・マークほか）、折り返しの窓の `tests/vim/wrap-fixtures.json` は 402 件で 1.2.0 と同じ（どちらも `a3a55317` で数えた）。

## 公開元

| 項目 | 値 |
| --- | --- |
| 公開元の commit（main） | この文書 PR（#2124）の merge の commit（この記録を載せた main の commit そのものなので、SHA はここに書けない。梱包の節と `docs/todo/current.md` に書く）（main `a3a55317` の上に、この文書 PR が入った main の commit。未実施） |
| 前の公開 | `v1.2.0`（`b8f0a919917a1f645bb29e0e65ce0872e9094354`・GitHub 2026-11-27 13:46 JST・Store で公開済み・[記録](release-1.2.0-2026-11-25.md)） |
| 版（`project()`） | `1.3.0`（PR #2113・#2112・main `fd15013f`） |
| 梱包の作業木 | 未実施 |

## 根拠（再利用する検証）

製品の変更は、まとめ枝と単独の PR ごとの (a)〜(c) と、各 PR の独立レビューで受けた。この PR（#2124）は文書だけで、製品と梱包の道具は変えていない。

- (a) 速さのゲート（QLT-014・`eng/measure-speed.py --check --repetitions 5`・道具 `D:/NeNeNib/scripts/20261201/int53/gate4.sh` `gate5.sh`・`D:/NeNeNib/scripts/20261202/int54/gate6.sh`。どれも測る間に 5 秒ごとにビルドの process を数え、D の Disk Time を記録し、無効の条件は結果を見ずに決める）。main に入った木の判定は次の 3 本で、どれも **8 benches checked・0 regression・0 unmeasurable**:

  | 木 | 記録 | 起動 / 窓 / 単打（中央値 ms・括弧は 16 MiB を開く） |
  | --- | --- | --- |
  | 53 `31b4ed0f`（枝の先端・main `e1cf4ce8` と同じ木・#2080 を含む） | `D:/NeNeNib/outputs/20261201/gate-int53-valid.log`（2026-12-01 11:40〜11:42・1 回目が有効・ビルドの process 0 / 19・D の中央値 0.1%） | 45.670 / 33.891 / 0.530（52.255） |
  | 54 `4cd6917b`（枝の先端・main `e32b7f6d` と同じ木・測った exe は `D:/NeNeNib/temp/gate-exe/int54-4cd6917b/`） | `D:/NeNeNib/outputs/20261202/gate-int54b-valid.log`（2026-12-02 15:20〜15:22・ビルドの process 0 / 20・D の中央値 13.1%・CPU を 2 秒ごとに記録 `cpu-int54b.csv`）。**その前の 1 回（`gate-int54-valid.log`・15:11〜15:13・有効・ビルドの process 0 / 22）は 1 本落ちた**（startup-first-frame 53.624 ms が上限 52.357 ms を越えた・同じ回に burst-200 の 1 本が 18.4 ms で、起動の内訳は製品の初期化より前の origin まで一様に遅い・設計席は機械の揺れと見た）。合格まで測り直さず、前提を確かめるために同じ exe を 1 回だけ測り直した（落ちた回は記録として残す・CLAUDE.md §2・走り書き 12-02 と PR #2110 の本文） | 44.598 / 32.788 / 0.510（48.331） |
  | PR #2109 `8fb82c03`（main `e32b7f6d` を merge した後・測った exe は `D:/NeNeNib/temp/gate-exe/pr2109-8fb82c03/`） | `D:/NeNeNib/outputs/20261202/gate-pr2109m-valid.log`（2026-12-02 17:58〜18:00・ビルドの process 0 / 22・D の中央値 2.5%） | 41.896 / 30.233 / 0.630（51.904） |

  PR ごとの測り（main に入る前の各 PR の木・どれも有効で 8 本とも悪化 0。判定は上の 3 本）: PR #2096 `afa0a694`（`20261201/gate-pr2096-valid.log`・21:30〜21:32 の a3。16:31 の有効な 1 回は道具の書き換えの誤りで上書きされ、数字は走り書き 12-01 の 17:50 の節と PR #2096 のコメント）・PR #2097 `1f21e015`（`gate-pr2097-valid.log`）と `a12639b8`（`gate-pr2097c-valid.log`。その前の `gate-pr2097b-valid.log` は有効で open-large-file-16mib 63.592 ms が 1 本落ち、1 回だけ測り直した）・PR #2101 `31b90f2e`（`gate-pr2101-valid.log`）・PR #2109 `304ba995`（`20261202/gate-pr2109-valid.log`）。まとめ枝 53 の PR（#2022 ほか）は PR ごとには測らず、53 のゲートで受けた。PR #2080（日本語の 3 文の字面）は単独では測っておらず、その木は 53 の木に含まれる（`8232f90f` は 53 の起点）。
  公開元の木と最後にゲートを測った木の製品の入力の差: `git diff 8fb82c03 a3a55317 -- src third_party eng` は空、`CMakeLists.txt` は版の 1 行（`1.2.0` → `1.3.0`・PR #2113）と試験の target `nib_adapter_tests` に `SettingsReleasedSevenTests.cpp` を足した 1 行（PR #2114）、`tests` は `released_v7_settings` の 3 ファイル（PR #2114）。版の字は F1 の版の表示と梱包が引くだけで、起動と打鍵の道を変えないので、設計席は `8fb82c03` の結果を再利用した（ADR 0021・走り書き 12-02）。この文書 PR は `docs/` だけを変える（`git diff a3a55317 <公開元> -- src tests eng third_party CMakeLists.txt` が空であることを梱包の照合で確かめる）。梱包の exe では測らない（1.0.0〜1.2.0 と同じ形）。
- (b) 独立レビュー（読むだけの席・所在の文書が正本・判定の数はその文書の頭の行）:

  | PR | レビュー | 判定（その後） |
  | --- | --- | --- |
  | #2080（#2079） | 独立レビューなし | 日本語の 3 文の字面と試験 3 か所（PR #2080 の本文）。merge の道具の CI で build-and-test を通した（(c)） |
  | #2022（#2005） | `D:/NeNeNib/outputs/20261124/review-2022.md`（R8）・`20261125/review-2022-fixes.md`（R10）・`20261125/review-2056-2022.md`（R13） | R8 必須 3 → 直して R10 必須 2 → 直して R13 必須 0・推奨 2 |
  | #2056（#2042） | `…/20261125/review-2056-2022.md`（R13） | 必須 0・推奨 2 |
  | #2043 #2044 #2045（#2017 #2018 #2019） | `…/20261125/review-2043-2045.md`（R11） | 3 本とも必須 0 |
  | #2046（#2031） | `…/20261125/review-2046.md`（R14） | 必須 0・推奨 3 |
  | #2060（#2057） | `…/20261201/review-2060.md`（R15） | 必須 0・推奨 3 → 設計席の裁定で R1 R2 を入れ、R3 は文書に書いた（走り書き 12-01 の 07:27） |
  | #2089（#2048） | `…/20261201/review-2089.md`（R16） | 必須 1・推奨 3 → 全部直した（走り書き 12-01 の 09:11） |
  | #2086 #2090（#2081 #2087） | 独立レビューなし | 設計席が差分を読んで受理（README 14 行・仕様 2 行・ADR 2 行・画面の文 6 行・走り書き 12-01 の 08:48） |
  | #2047（#1977） | `…/20261125/review-2047.md`（R12） | 必須 2（未実行の検査は席が回して成功していた・merge の時点で古くなる文書）・推奨 7 → 直した（走り書き 11-25 の 15:41 と 17:31） |
  | #2096（#2093） | `…/20261201/review-2096.md`（R18） | 必須 0・推奨 2。推奨 1（深さが経路に依る）は受理せず、経路に依らない「錨」の形に直させた（走り書き 12-01 の 13:19 と 14:15） |
  | #2091（#2088） | `…/20261201/review-2091.md`（R17） | 必須 2・推奨 5 → M1 M2 R1〜R4 を直した（R5 は動かさない・走り書き 12-01 の 10:25 と 11:37） |
  | #2097（#1731） | `…/20261201/review-2097.md`（R19）・`review-2097-2.md`（R21） | R19 必須 1・推奨 4 → 直して R21 必須 0・推奨 3 → 直して受理（走り書き 12-01 の 21:10） |
  | #2101（#2100） | `…/20261201/review-2101.md`（R20） | 必須 0・推奨 4 → 全部直して受理（走り書き 12-01 の 19:00） |
  | #2109（#2102） | `…/20261202/review-2102.md`（R22） | 必須 1（席の状態のファイルが差分に入っていた）・推奨 4 → 全部直して受理（走り書き 12-02 の 10:41）。その後 Release の clang-tidy（関数長）で落ち、直して受理（11:09） |
  | #2113 #2114 | 独立レビューなし | 設計席が差分を読んで受理（#2113 は版の 1 行と文書・#2114 は試験だけ・走り書き 12-02） |
  | まとめ枝 54 の設計席の直し（`4cd6917b`） | 独立レビューなし | 試験 5 ファイルだけ（製品のコードは不変・PR #2110 の本文） |

- (c) CI（merge の道具の run・どれも `verifiedCI` が success・`workflow_dispatch`）: PR #2080 [46138933001](https://github.com/hideyukiMORI/nene-nib/actions/runs/46138933001)・まとめ枝 53 [46563188682](https://github.com/hideyukiMORI/nene-nib/actions/runs/46563188682)（ログ `D:/NeNeNib/outputs/20261201/merge-2092.log`）・まとめ枝 54 [46824256783](https://github.com/hideyukiMORI/nene-nib/actions/runs/46824256783)（`20261202/merge-2110.log`）・PR #2113 [46832382461](https://github.com/hideyukiMORI/nene-nib/actions/runs/46832382461)（`merge-2113.log`）・PR #2114 [46842516986](https://github.com/hideyukiMORI/nene-nib/actions/runs/46842516986)（`merge-2114.log`）・PR #2109 [46874149041](https://github.com/hideyukiMORI/nene-nib/actions/runs/46874149041)（`merge-2109.log`）。
  手元の全件の検証（`eng/check.ps1 -Full` の段・速さとカバレッジは別）:
  - まとめ枝 53: 木 `31b4ed0f` で 1 回（2026-12-01・道具 `D:/NeNeNib/scripts/20261201/int53-full.ps1`）。conformance 0 violation・test-conformance 592 件・validate-git・format-check・configure・build・conformance `--build-dir`・symbols・ctest 26 / 26・probe-smoke・Release のビルド・prove-gates 33・diff-check の 14 段すべて exit 0。正本は PR #2092 の本文（記録 `D:/NeNeNib/worktrees/int53/out/verify-int53/check.log` は 2026-12-01 16:04 に作業木 `int53` を外したときに消えた・`D:/NeNeNib/outputs/20261201/worktrees-removed.log`）。
  - まとめ枝 54: 木 `4cd6917b` で 4 回目に全部の段が 0（2026-12-02・道具 `D:/NeNeNib/scripts/20261202/int54/int54-full.ps1`・記録 `D:/NeNeNib/outputs/20261202/int54-out/verify-int54/check.log`、落ちた回は `check-run1.log`〜`check-run3.log`）。1〜3 回目は test-conformance 1 件（`test_probe_candidates`）・ctest 2 件（`nib_themes` の `settings.v6.lock` の片付け・`nib_probe_expectations` の `command-input-controller-fill-64`）・probe-smoke 2 本（`palette-choice-builtin-all-512` `palette-choice-custom-all-128`）が落ち、どれも PR の枝の時点からの試験の側の見落としで、試験 5 ファイルの直し `4cd6917b` で直した（製品のコードは不変）。ctest は 1 回目に通った 24 件を再利用し、落ちた 2 件を回し直した（ADR 0021・PR #2110 の本文）。表の数: contracts 152・scopes 177・groups 63・UiMessage 478。
  - PR #2109: `8fb82c03`（main `e32b7f6d` を merge した後）で conformance 0・test-conformance 595・format-check・`git diff --check`・`--build-dir` 0・symbols 0・`nib_tests --every-scope` 2,446,900 checks・引数なし 2,438,859 checks（fixtures と wrap の differing 0）・`nib_adapter_tests` 1,991・`nib_window_tests` 16,260 checks 0 failures・`ctest -R "nib_probe_expectations|nib_themes|nib_adapters"` 14 / 14・probe-smoke 286 / 286・Release の `NeNeNib` のビルド成功。main `9724af33` を merge した `04db0a20` の後は、重なる adapters だけ（`nib_adapter_tests` 2,034・`ctest -R "nib_adapters|nib_themes"` 13 / 13・conformance 0・test-conformance OK）を回し、ほかは `8fb82c03` を再利用した（PR #2109 の本文）。
  - PR #2113（版）: conformance 0・test-conformance 595・validate-git・`git diff --check`・Debug の configure（版 1.3.0）。PR #2114（見本）: `nib_adapter_tests` 2,034 checks・`ctest -R "nib_adapters|nib_themes"` の 2 本・conformance・test-conformance・format-check（各 PR の本文）。
  網羅率（QLT-009・90%）: 公開元の候補 main `a3a55317` の木で `python eng/coverage.py --jobs 4` を 1 回（2026-12-02 22:14〜22:24・作業木 `D:/NeNeNib/worktrees/coverage-130`（detached）・Debug の configure の `compile_commands.json` から・exit 0・記録は同じ作業木の `out/coverage.log` と `out/coverage/results.json`）: **90.24%**（32,851 / 36,404・core 91.28%（24,077 / 26,376）・application 87.50%（8,774 / 10,028））で合格。反例（`--coverage-negative`）は 0.49% で閾値を割った（正しく落ちた）。閾値と `eng/coverage-policy.json` は変えていない。1.2.0 の公開の木（`5ad83876`）は 90.43%（31,720 / 35,078）で、分岐は 1.2.0 から 1,326 増え、余裕は 0.24 ポイント（分岐で約 87）。この測りの間、設計席は速さのゲートを回していない（`D:/NeNeNib/temp/gate-hold` は無かった）。
- (d) 施主の試用（D41）: hide が試用の exe（リポジトリの外・どれも空の別の profile）で見た。
  - 2026-12-01 の 23:35 に「全部 OK」（手引き `D:/NeNeNib/evidence/20261201-trial/README.md`）: A 不可視文字 #2047 ＋ 括弧の色分け #2096（`afa0a694`）・B Vim の字下げ #2091（`78203caa`）・C 大きさと字体のプレビュー #2097（`a12639b8`）・D マークの一覧 #2101（`31b90f2e`）。
  - 2026-12-02 の夜に「全部 OK」（手引き `D:/NeNeNib/evidence/20261202-trial/README.md`）: E root のブックマーク #2109（E-1〜E-9・exe は `8fb82c03` に差し替えた後）・F まとめ枝 54 の 5 本を重ねた形（F-1〜F-4・`4cd6917b`）。F-4 の紙の文（`bracketcolors` を保存しない）は誤りで、試用の前に「`list` と `bracketcolors` が両方 `settings.v7` の `features=` に残る」に直した（走り書き 12-02）。
  - 実機で見ていない物: まとめ枝 53 の言語サーバーの物（クイックフィックスの一覧と当てる形・名前を付けて保存の後の断り・全面のプレビューの間の断り）と範囲だけの Ex の行のキャレット（PR #2092 の「残るリスク」）、日本語の「キー」の字面（#2079）。本番の MSIX での確かめ（手順書 `D:/NeNeNib/evidence/v1.3.0-release/hide-checklist.md`）: 未実施（梱包の後）。
- (e) 梱包の道具の試験と、この PR の検証: 梱包の道具（`eng/package-release.{ps1,py}` `eng/package-msix.{ps1,py}`）は 1.2.0 の公開元から変わっていない（`git diff b8f0a919 a3a55317 -- eng` は上の「範囲」の 5 ファイル）。`eng/test-package-release.py` と `tests.conformance.test_package_msix` は test-conformance の中で、`nib_tests --version-info` は全件で、版を上げた木（PR #2113 の CI と、版の後の PR #2114・#2109 の CI）で回る。
  この PR（#2124・文書だけ）の検証は PR の本文（`python eng/conformance.py`・`python eng/test-conformance.py`・`eng/validate-git.ps1`・`git diff --check origin/main`）。製品を変えないのでビルドと試験は回していない（網羅率の 1 回は公開元の候補の木の測りで、この PR の検証ではない）。

## 既知の限界

1.2.0 の記録の「既知の限界」を引き継ぐ。下は 1.3.0 で外す物と足す物（どれを公開の文に書くかは設計席が決める。公開の文の下書きは `D:/NeNeNib/evidence/v1.3.0-release/release-notes.md` の「既知の制限」で、席 P4 が 2026-12-02 に現物と照らした・`P4-report.md`）。

**1.2.0 の限界から外す物**（1.3.0 で入った・直った）:

- 「クイックフィックスは無い」（#2005）。
- 「タブを閉じずに『名前を付けて保存』で別のパスにした形は塞がっていない」（#2042 で塞いだ）。
- 「不可視文字の印と括弧の色分けは無い」（#1977 #2093）。

**1.3.0 で足す物**:

- Vim の `shiftwidth` `expandtab` `shiftround` は保存せず、起動し直すと既定に戻る。`expandtab` でも INSERT の Tab は Tab の 1 文字のままで、`tabstop` は 8 のまま（D124 の段 2 以降・ADR 0196）。
- マークは窓を閉じると残らず、行番号の横にマークの字はまだ出ない。`:delmarks <` `>` は断る（ADR 0197 の追補）。
- 括弧の色分けは見えている最初の行で決まる「錨」（200〜455 行上）から数えるので、それより前で開いた括弧は数えない（ADR 0193 の決定 11 の追補）。
- 不可視文字と括弧の色分けは格子表示・巨大な行・IME の変換中の行には出ず、Vim のモードではファイルの最後の行に改行の印を出さない。
- 字の大きさを見せた後に Esc で戻すと、窓の最初の行が見せる前と違うことがある（ADR 0150 の追補）。見せるのは生成した候補の行に焦点があるときだけで、打った途中の値では見せない。
- フォルダのブックマークは、焦点を動かしてもフォルダの中身をプレビュー欄に出さない（ADR 0198 の決定 6・段 R2）。root を変えても動いている言語サーバーは止めない。
- クイックフィックスはサーバーが出した項目を全部並べるので、選んでも何も起きない項目（文書を開く物など）が混ざることがある。Vim の VISUAL の `gra` は無い（Ctrl+. で選択の範囲を頼める）。
- 範囲だけの Ex の行は、NORMAL で打った `:'<,'>` では動かない（本物の Vim と同じ・R16 の実測・ADR 0022 の追補の決定 5）。番地の検索（`:/pat/`）は別の Issue #2084。
- 設定の互換（D91・D129）: 1.3.0 で設定を変えると `settings.v7` ができ、それ以後 1.2.0 で変えた設定（`settings.v6` に入る）は 1.3.0 から見えず、1.3.0 で変えた設定は 1.2.0 から見えない。どちらも壊れない。フォルダのブックマーク `folders.v1` は 1.2.0 が読まない。
- 各レビューの「後続」と「軽い指摘」のうち公開の文に書く物は `release-notes.md` の「既知の制限」の節のとおり。

## 残るリスク（公開の前）

- **まとめ枝 53 の言語サーバーの物は hide の実機の目視を通っていない**（クイックフィックスの一覧と当てる形・Ctrl+Z の回数・clangd が出す直し方）。手順書の 6-E-8 と、P4 が残した「hide の確かめ」の行（`open-questions.md` の「残す」の表）で、本番の MSIX で見る。→ 2026-12-03 に全部 OK（下の「Microsoft Store の提出」）。
- `nib_autosave` の flush の試験がディスクの混んだ機械で落ちる件（Issue #2049）は開いたまま。まとめ枝 53 と 54 の手元の全件では ctest が 26 / 26 で通り、CI でも通った。ゲートは弱めていない。
- 速さのゲートの 2 本（まとめ枝 54 の 1 回目・PR #2097 の 1 回）が、ビルドの process 0 の有効な測りの中で 1 本ずつ落ち、同じ exe の 1 回だけの測り直しで合格した。どちらも同じ回のほかのベンチにも外れ値があり、設計席は機械の揺れと見た（上の (a)）。ほかのプロダクトの席が同じ機械で動いている日が続いている。
- 網羅率の余裕が 0.24 ポイント（90.24%・application 単独は 87.50%）。次の版で試験の薄い分岐を足すと割り得るので、まとめ枝の全件で網羅率を回す（1.2.0 の前は 2 週間判定できず 88.55% まで落ちていた・#1921）。
- `VimStep.cpp` がちょうど 3,000 行（CNF-014・PR #2110 の「残るリスク」）。次に足す PR は移し先を先に決める。
- WACK（Windows App Certification Kit）は 2026-12-03 に `PASS`（下の「Microsoft Store の提出」）。言語サーバーの物の目視も同じ日の手順書の 6-E-7〜6-E-9 で全部 OK（clangd が出した直し方は 1 種類だけで、`;` を足す直し方は見ていない）。
- Store の掲載文の「フォルダのブックマーク」の行は PR #2109 が main に入ったので残す（PR #2118 の「残るリスク」の条件を満たした）。スクリーンショット 6 枚目の説明の欄は Partner Center に 3 言語とも新しく貼る（PR #2123）。
- 1.2.0 の申請の持ち越し（Partner Center のボタンの名前・貼れなかった欄・年齢区分のアンケート・`open-questions.md` の H-1〜H-3）は hide の確かめ。→ 2026-12-03: 貼れなかった欄は無し・年齢区分は触っていない・`runFullTrust` の理由の欄は空で出て貼り直した。ボタンの名前は紙に残っていない。

## 梱包

本番の物（公開元 `6ca9b4be36d26797bbf0c9fb3bd6795d4e81daf6`・作業木 `D:/NeNeNib/worktrees/v1.3.0`（detached・変更 0）・置き場 `D:/NeNeNib/releases/v1.3.0/`・2026-12-02 22:38）。ログ `D:/NeNeNib/outputs/20261202/package-zip-130.log`・`package-msix-130.log`。値は設計席の照合 `D:/NeNeNib/evidence/v1.3.0-release/final-verification.md` と `package.json`・`msix.json` から写し、2026-12-03 に `stat` と `sha256sum` で読み直して同じ値。

| 物 | 名前 | bytes | SHA-256 |
| --- | --- | --- | --- |
| exe | `NeNeNib.exe` | 5,253,120 | `dd97fe55554df4572d4c43f9be5d3d305bef965c53bddb8a41a1e19b630cf657` |
| ZIP | `NeNeNib-1.3.0-windows-x64.zip` | 2,147,318 | `607266ff5bf4e4e1f0619f4b8c2d5c13c125bd73134746a78710d31fedb858ec` |
| ZIP の `SHA256SUMS` | `SHA256SUMS`（1 行） | 97 | `2b09f288e567183c7c3afacdf56be49726ae64c8c4a6e368d577c5e55b2aa486` |
| MSIX（Store 用・署名なし） | `NeNeNib-1.3.0.0-windows-x64-store.msix` | 2,287,427 | `252352d0aead169d569a3a6659e29c4b33623a279d4b19ee3992ecb32d5a73d8` |
| MSIX の `SHA256SUMS` | `SHA256SUMS`（1 行） | 106 | `e5b0806b3a05e1151dfb5b0c8c9bc4fb9d8baeb1efe1f8c00ae5a1dbc65dc5d8` |

照合:

- [x] `package.json` と `msix.json` の `commit` が公開元（`builtFromWorktree` false）
- [x] `version` `1.3.0`・`fileVersion` `1.3.0.0`・`packageVersion` `1.3.0.0`・`store` true・`AppxManifest.xml` の `Identity` が `HideyukiMori.NeNeNib`・`Version="1.3.0.0"`・x64
- [x] ZIP の中と MSIX の中の `NeNeNib.exe` の SHA-256 がどちらも上の exe の値（`extractedBytesMatch` true・`zip.executableMatches` true）
- [x] manifest の `Resources` が `en-US` `ja-JP` `zh-Hans` の順
- [x] `msix.json` の `entries` が 32 個（1.2.0 と同じ数・`unpackedMatches` true）。ZIP は `NeNeNib.exe` `README.txt` `LICENSE` `THIRD_PARTY_NOTICES.txt` の 4 個。Release のビルドの warning 0（`zip/build.log`）・import は 15 個
- [x] 展開した exe の短い起動（`release-smoke.py`・hide の了承の後に 1 回）: 2026-12-02 22:58 JST・`result` pass・本文は不変・終了コード 0・120 DPI・結果 `D:/NeNeNib/evidence/v1.3.0-smoke-6ca9b4be/result.json`
- [x] 製品の入力は速さのゲートを測った木と同じ（`git diff 8fb82c03 6ca9b4be -- src eng third_party` が空・`tests` と `CMakeLists.txt` の差は版の 1 行と `released_v7_settings` の試験）

## GitHub の公開

tag `v1.3.0` → 公開元 `6ca9b4be36d26797bbf0c9fb3bd6795d4e81daf6`・題 `NeNe Nib 1.3.0`（draft でも pre-release でもない）・2026-12-05 22:57:21 JST・https://github.com/hideyukiMORI/nene-nib/releases/tag/v1.3.0 ・添付は `NeNeNib-1.3.0-windows-x64.zip`（SHA-256 `607266ff5bf4e4e1f0619f4b8c2d5c13c125bd73134746a78710d31fedb858ec`）と `SHA256SUMS`。本文は日本語・英語・簡体中文の 3 段（D129 の (2)）。再取得の照合 `verify-publication.py` は `"result": "pass"`（`downloadedBytesMatch` true・`zipContentsMatch` true・release id 470366240）。公開は Store の認定を hide が知らせた後（2026-12-05）に、hide の「GitHub に 1.3.0 を出して」を受けて設計席が `publish.ps1` で行った。本文の Store の欄は「2026-12-03 に更新を申請し、認定されました」（公開された日付は書いていない）。

## Microsoft Store の提出

提出した物は MSIX `NeNeNib-1.3.0.0-windows-x64-store.msix`（2,287,427 bytes・SHA-256 `252352d0aead169d569a3a6659e29c4b33623a279d4b19ee3992ecb32d5a73d8`・`D:/NeNeNib/releases/v1.3.0/msix/SHA256SUMS` と同じ・hide が手順書の手順 1 と 4 で読み直して同じ値）。

| 順 | 誰 | 状態 | 日時・記録 |
| --- | --- | --- | --- |
| 手順書（`hide-checklist.md`） | hide | 手順 1〜11 まで進んだ | 2026-12-03 21:30〜23:12。結果は設計席の控え `D:/NeNeNib/outputs/20261203/hide-checklist-results.md`。NG は 0。6-E-6 の 7（名前を変えたフォルダを選んだときの知らせ）は打たずに進んだ見込みで未確認 |
| 実機の確かめ（手順 5・6） | hide | 全部 OK | Store の 1.2.0.0 の上に自己署名の 1.3.0.0 を外さずに入れた。1.2.0 の設定とタブをそのまま読み、読むだけでは `settings.v7` と `folders.v1` を作らない（`settings.v6` の指紋は不変）。1.2.0 と 1.3.0 を行き来しても壊れず、互いの変えた設定は見えない（6-D）。言語サーバー（clangd）: クイックフィックスの一覧は「remove #include directive」の 1 つ（`;` を足す直し方は clangd が出さなかった）・当てた後は Ctrl+Z も `u` も 1 回で戻る（ADR 0194 の決定 9）・名前の変更は 3 ファイル 3 か所でディスクは不変・`grn` で戻すと「there is no symbol at the given location」（#2061 と同じ） |
| WACK（手順 8） | hide | `OVERALL_RESULT="PASS"` | 報告の生成 2026-12-03 22:50:51・`APP_NAME="HideyukiMori.NeNeNib"`・`APP_VERSION="1.3.0.0"`・`APP_TYPE="Centennial"`・`PARTIAL_RUN="FALSE"`・WACK `10.0.26100.7705`・OS `10.0.26300.0`・報告 `D:/NeNeNib/releases/v1.3.0/wack/report.xml`（ID `0ba669ce03e991680f4648a9f7c98fe4`） |
| 更新の申請（Submission 5） | hide | 提出・Pre-processing | 2026-12-03 23:12 ごろ（JST・hide の画面の写し）・Partner Center。価格と提供・プロパティ・申請オプションは Unchanged、年齢区分は Complete（アンケートは触っていない）、パッケージは Validated、掲載は 3 言語とも新機能・説明・スクリーンショット 6 枚と説明を差し替えた。`runFullTrust` の理由の欄は空で出たので同じ文を貼った（[submission.md](../store/submission.md) の「1.3.0 の更新の申請」） |
| 認定・Store で公開 | Microsoft | 認定（hide の知らせ）・この PC に配られた | 2026-12-05 に hide が認定を知らせた（認定と公開の時刻は紙に無い）。同じ日に設計席が照合: この PC の Store 版は `1.3.0.0`（`SignatureKind Store`）で、`NeNeNib.exe` の SHA-256 が ZIP の exe と同じ `dd97fe55554df4572d4c43f9be5d3d305bef965c53bddb8a41a1e19b630cf657` |

GitHub の tag `v1.3.0` と Release は Store の認定の後に出した（D129 の (2)・1.2.0 と同じ順・上の「GitHub の公開」）。

## 公開の結果

公開版は 1.3.0（Microsoft Store と GitHub）。公開元は main `6ca9b4be`。GitHub の再取得の照合は pass で、Store 版と ZIP の exe は同じ。`settings.v7` の鍵の集合はこの版で閉じた（足すなら `settings.v8`・見本 `released_v7_settings`）。main の凍結（2026-12-02 夜から）はここで解き、次の版の PR を入れる。
