# Microsoft Store の申請の手順と申告の答え — NeNe Nib 1.0.0（初回）と 1.1.0・1.2.0・1.3.0・1.4.0・1.5.0（更新）

> Issue #1582・施主決定 D88。Partner Center への入力・自己署名での確かめ・WACK・申請は hide の手（管理者権限が要る）。
> ここは欄ごとの答えと順番の正本。掲載文は [listing.md](listing.md)、画像は [screenshots.md](screenshots.md)、
> プライバシーポリシーは [PRIVACY.md](../../PRIVACY.md)。
> 形は NeNe Loupe（`docs/release/store-listing.md`・2026-10-03 申請・10-04 公開）と NeNe Folio（`docs/release/store-listing/`）に合わせた。
> 1.0.0 は 2026-11-15 に初回の申請（Submission 1）をして、Store で公開された（[公開の記録](../quality/release-1.0.0-2026-11-14.md)）。
> 1.1.0 は同じ製品の「更新」の申請（#1815・下の「1.1.0 の更新の申請」）。欄の答えは 1.0.0 と同じで、変わるのはパッケージと
> 掲載文（説明・製品の機能・このバージョンの新機能）だけ。2026-11-23 に Store で公開された（[公開の記録](../quality/release-1.1.0-2026-11-17.md)）。
> 1.2.0 は 2 回目の「更新」の申請（#2050・下の「1.2.0 の更新の申請」・[公開の記録](../quality/release-1.2.0-2026-11-25.md)）。
> 欄の答えは 1.1.0 と同じで、変わるのはパッケージと掲載文（説明・製品の機能・このバージョンの新機能）だけ。2026-11-27 に Store で公開された。
> 1.3.0 は 3 回目の「更新」の申請（#2129・下の「1.3.0 の更新の申請」・[公開の記録](../quality/release-1.3.0-2026-12-02.md)）。
> 欄の答えは 1.2.0 と同じで、変わるのはパッケージと掲載文（説明・製品の機能の 19 番目・このバージョンの新機能）とスクリーンショット 6 枚。2026-12-03 に提出し、認定された（hide の知らせ 2026-12-05）。GitHub の Release は 2026-12-05 に出した。
> 1.4.0 は 4 回目の「更新」の申請（#2297・下の「1.4.0 の更新の申請」）。欄の答えは 1.3.0 と同じで、変わるのはパッケージと
> 掲載文（説明・製品の機能の 1・5・7・11 番目・このバージョンの新機能）と `runFullTrust` の理由と認定の注意書きの英語の文。スクリーンショットは 1.3.0 の 6 枚のまま。2026-12-16 に提出し（Submission 6）、2026-12-18 08:56 JST に公開の目録が 1.4.0.0 に変わったのを設計席が確かめた。GitHub の Release は 2026-12-18 08:57 JST に出した（[公開の記録](../quality/release-1.4.0-2026-12-16.md)）。
> 1.5.0 は 5 回目の「更新」の申請（#2599・下の「1.5.0 の更新の申請」）。欄の答えは 1.4.0 と同じで、変わるのはパッケージと
> 掲載文（説明・製品の機能の 9 番目・このバージョンの新機能）と認定の注意書きの英語の文。`runFullTrust` の理由は変えない。まだ申請していない。

## 身元（Partner Center で予約済み・2026-11-12 夜・hide の手）

| 項目 | 値 |
| --- | --- |
| 製品名 | `NeNe Nib` |
| Store ID | `9NCLGDTFQ529` |
| Package/Identity/Name | `HideyukiMori.NeNeNib` |
| Publisher | `CN=C37230AA-B52D-403B-9BFD-E7980F088422`（Loupe・Folio と同じ） |
| PublisherDisplayName | `Hideyuki Mori` |
| Package Family Name | `HideyukiMori.NeNeNib_3sft4ch5kzywy` |
| 版 | 1.5.0 は `1.5.0.0`（`project()` の `1.5.0` に `.0`・GitHub の ZIP は素の `1.5.0`・tag `v1.5.0`・#2593）。1.4.0 は `1.4.0.0`（`project()` の `1.4.0` に `.0`・GitHub の ZIP は素の `1.4.0`・tag `v1.4.0`・#2296）。1.3.0 は `1.3.0.0`（`project()` の `1.3.0` に `.0`・GitHub の ZIP は素の `1.3.0`・tag `v1.3.0`）。1.2.0 は `1.2.0.0`（`project()` の `1.2.0` に `.0`・GitHub の ZIP は素の `1.2.0`・tag `v1.2.0`・#2034）。1.1.0 は `1.1.0.0`（`project()` の `1.1.0` に `.0`・GitHub の ZIP は素の `1.1.0`・tag `v1.1.0`）。1.0.0 は `1.0.0.0`（D88・`project()` の `1.0.0` に `.0`）。GitHub の ZIP も同じ素の版 `1.0.0`（tag `v1.0.0`）で、1.0.0 は試験版であることを Release の題の「Beta」と pre-release の印で示した（#1596）。1.1.0 から GitHub の Release は Beta の題と pre-release の印を付けない（#1815）。同じ版の作り直しはせず、配り直すときは版を上げる |

予約は申請しないまま 3 か月で外れる（SPECIFICATION の D88）。

## 欄ごとの答え

### 価格と提供

| 欄 | 答え | 根拠 |
| --- | --- | --- |
| 価格 | 無料 | Loupe・Folio と同じ。アプリ内の購入・広告は無い |
| 市場 | すべての市場（既定のまま） | 掲載文は 3 言語。ほかの市場では英語の掲載が出る（Store の既定の振る舞い・未確認） |
| 公開の時期 | 「認定されたらすぐに公開する」 | Loupe と同じ |
| 見つけられ方 | 「Store で見つけられるようにする」 | |

### プロパティ

| 欄 | 答え | 根拠 |
| --- | --- | --- |
| カテゴリ | **開発者ツール（Developer tools）**（決定・D89） | 下の「カテゴリ」 |
| サブカテゴリ | 画面に出れば「テキストエディタ」に近いもの。無ければ空欄 | 画面の選択肢は未確認 |
| プライバシーポリシーの URL | `https://github.com/hideyukiMORI/nene-nib/blob/main/PRIVACY.md` | このリポジトリの直下 |
| Web サイト | `https://github.com/hideyukiMORI/nene-nib` | |
| サポートの連絡先 | `https://github.com/hideyukiMORI/nene-nib/issues` | |
| システム要件 | 最小: キーボード・マウス。DirectX の欄は既定のまま | GPU が無くても WARP で描く（SPECIFICATION の動作環境） |
| デバイス ファミリ | 「Windows 10/11 Desktop」だけ | 包んだ Win32 のアプリ |
| 製品の申告 | 「アクセシビリティ」は付けない（検証していない）。「ペンとインク」も付けない | 確かめていない性質を申告しない |

**カテゴリ（決定・D89）**: 開発者ツール。下は決める前に比べた理由（記録として残す）。

- 良い点: 紹介の柱（Vim の操作・構文の色分け・言語サーバー・Markdown）を求める人が探す棚で、Store の主なテキストエディタ
  （コード向けのエディタ）もこの棚に並ぶ。Vim を知っている人に届きやすい。
- 悪い点: 「メモ帳の代わり」を探す人には見つかりにくい。そこは検索語（メモ帳・notepad・记事本）で補う。
- 仕事効率化にすると、Markdown のメモを書く人には近いが、Vim と構文の色分けの価値が伝わりにくい。
- 2026-11-13 夜に hide が開発者ツールに決めた（施主決定 D89 の (3)）。

### 年齢区分（IARC のアンケート）

アプリの種類は「その他のすべてのアプリの種類」（Loupe と同じ）。設問は**すべて「いいえ」**で、期待する結果は 3+（D88）。
答えの根拠になる事実:

| 問われそうなこと | 答え | 事実 | 根拠 |
| --- | --- | --- | --- |
| 暴力・性的な内容・恐怖・賭博・薬物・粗野な言葉 | いいえ | アプリ自身は内容を持たない。使う人が開いた文書を表示するだけ | 実装 |
| 利用者同士のやり取り（チャット・投稿・共有） | いいえ | 無い。アプリは通信しない | PRIVACY.md・`out/1582/privacy-evidence.md` |
| 位置情報の共有 | いいえ | 位置の API を使わない | 実装に該当の呼び出しが無い |
| 個人情報を第三者と共有 | いいえ | 集めない・送らない | PRIVACY.md |
| アプリ内の購入・デジタル商品・広告 | いいえ | 無い | 実装 |
| Web の内容を制限なく表示する（ブラウザ） | いいえ（案・申請のときに施主が欄の言い回しを見て確かめる） | Nib の中に Web のページを表示しない（Web の内容を描く部品を持たない）。1.1.0 の Markdown プレビューのリンクは、クリックで出る札で本当の宛先を見せ、使う人が「開く」を選んだときだけ `http` / `https` を既定のブラウザに、`mailto:` を既定のメールに渡す（OS の `ShellExecuteExW`・それ以外の scheme は開かない）。ページを表示するのはそのブラウザで、Nib ではない。プレビューは `http` / `https` の画像を取りに行かない | `src/core/LinkDestination.cpp`・`src/adapters/win32/LinkOpenCall.cpp`（許す scheme は `http:` `https:` `mailto:` の 3 つ）・`src/core/LocalReference.cpp`・施主決定 D106 |

**答え直す条件**: 更新で通信・利用者同士のやり取り・購入や広告・Web の内容の表示のどれかを足すときは、アンケートを答え直す
（Loupe の記録の IARC の通知の条項）。1.2.0 もどれも足さない（設定の「言語サーバー」の節が PC で見つかったサーバーを探すのは
端末の中の PATH と決まった置き場だけで、通信しない・PRIVACY.md）ので答え直さない見込み。1.1.0 はどれも足さない（全文検索とプレビュー欄は端末の中のファイルを読むだけで、
アプリは通信しない・PRIVACY.md。Markdown のリンクは確かめた後に宛先を既定のブラウザ・メールに渡すだけで、
Nib は Web の内容を表示しない）ので答え直さない見込み。リンクを OS に渡すことが「Web の内容」の欄に当たるかは、
申請のときに施主が欄の言い回しを見て確かめる（`D:/NeNeNib/evidence/v1.1.0-release/hide-checklist.md` の 10 節）。

### プライバシーの設問

設問「この製品は個人情報へのアクセス、収集、または送信を行いますか」:

- **決定（D89）: 「はい」と答えて PRIVACY.md の URL を入れる。** Nib は使う人の文書（個人情報を含み得る）を読み書きし、
  ファイルのパスを端末に保存し、設定したときだけ文書の本文を手元の言語サーバーのプロセスへ渡す。「アクセス」に当たると読める。
  Loupe は画面の画素を読むことと規約 10.5.1 を理由に「はい」と答えて認定された。
- 「はい」と答えても、ポリシーの中身は D88 の「集めない・送らない」のまま（PRIVACY.md の冒頭の太字）。
- 「いいえ」と答える案も比べたが（その場合も Win32 のアプリにはポリシーの URL を求められる見込み・規約 10.5.1・読み）、2026-11-13 夜に hide が「はい ＋ URL」に決めた（施主決定 D89 の (3)）。

### 申請オプション

#### `runFullTrust` が必要な理由（上限 500 文字・この文は 493 文字・1.4.0 で書き換えた・#2297）

1 行で、途中に改行を入れない。

```text
NeNe Nib is an existing Win32 text editor packaged with MSIX. runFullTrust is required because the executable is a classic Win32 process (EntryPoint Windows.FullTrustApplication). It opens, saves, creates and renames files and folders the user chooses, moves them to the Recycle Bin on request, and, only if the user enables it and enters a command in the settings, starts that language server as a child process over stdin/stdout. No elevation, no network connections, no services or drivers.
```

1.3.0 までの文（481 文字）は、開いて保存することと言語サーバーを起こすことだけを書いていた。1.4.0 でエクスプローラーの木から
ファイルとフォルダを作り、名前を変え、ごみ箱へ送れるようになった（#1014）ので、それを足した。500 文字に収めるため、
`desktop` と `(C++, no UWP components)` を外し、`standard input/output` を `stdin/stdout` にした（設計席の決め・#2297）。

#### 認定の注意書き（Notes for certification）

入力欄は申請オプションのページの「認定の注意書き」の説明にある「追加のテスト情報」のリンクの先（Loupe の記録）。

```text
No account or sign-in is needed. To test: launch the app, type in the untitled document, press Ctrl+S to save it, and press Ctrl+O to open a file. Ctrl+Shift+Space (or a click on "Basic | Vim" in the status bar; "通常 | Vim" in Japanese and "标准 | Vim" in Chinese) switches between ordinary editing and Vim editing. Open a .md file and press Ctrl+Shift+M to show the Markdown preview. Ctrl+P lists open tabs, recent files and files in the same folder; F1 lists the editor's commands (files, tabs, view, encodings, find, print). The language-server feature is off by default and starts nothing unless a command is entered in the settings file. The app makes no network connections. If the start screen is left untouched for about 5 minutes, a short animation plays; any key or mouse movement stops it. On the first switch to Vim mode a question about nine keys appears; either answer is fine. Typewriter sounds are off by default.
```

1.4.0 で最後の 1 文（起動画面の演出・#2205・既定オン）を足した（審査の画面に出ることがあるため・#2297）。
1.5.0 で末尾の英文（Vim に初めて切り替えたときの 9 つのキーの問い・タイプライターの音は既定オフ）を足した（審査の画面に問いが出るため・#2599）。

WACK の任意の試験で FAIL や WARNING が出たら、その試験の名前と理由をこの欄の末尾に 1 段落で足す（Folio は「Blocked executables」の FAIL をここで説明して認定された）。

### このバージョンの新機能

初回の申請（1.0.0）では空欄にした（Microsoft の文書）。1.5.0 の文は [listing.md](listing.md) の各言語の節（「このバージョンの新機能」）。
前の版の申請で貼った文は `D:/NeNeNib/evidence/v<x.y.z>-release/store-listing/`（1.1.0・1.2.0・1.3.0・1.4.0）と git の履歴に在る。

## 申請までの順番

設計席・席がすること（リポジトリ）と、hide の手（管理者権限・Partner Center）を分ける。

| 順 | 誰 | すること | 出力・確かめ | 状態 |
| --- | --- | --- | --- | --- |
| 1 | 席 | 表示言語（#1019）を main に入れる | 3 言語が切り替わる | **済み**（T1・#1592〜#1595・#1602・ADR 0123 の追補・CNF-016） |
| 2 | 席 | アプリアイコン一式（D87・`#461136`）: `.ico` と MSIX の PNG と Store の 300×300 | `docs/images/store/store-logo-300.png` ほか | **済み**（#1580・ADR 0185） |
| 3 | 席 | MSIX を作る道具（#1581）: identity・版 `x.y.z.0`・runFullTrust・言語 `en-US`（既定）`ja-JP` `zh-Hans`・makepri・makeappx（署名なし）・unpack して exe が ZIP と同じバイト列かの照合 | `.msix`・`msix.json`・`SHA256SUMS` | **済み**（#1581・ADR 0186） |
| 3a | 席 | PRIVACY.md と 3 言語の掲載文（[listing.md](listing.md)）・この文書 | | **済み**（#1582） |
| 3b | 席 | 版を `1.0.0` に上げ、ZIP の名前から `-beta.N` を外す（#1596） | ZIP `NeNeNib-1.0.0-windows-x64.zip`・MSIX `NeNeNib-1.0.0.0-windows-x64-store.msix` | 済み（PR #1621 の merge）・予行は作業枝で 2 回（11-13・11-14・配る物ではない） |
| 3c | 設計席 | 公開元の main で ZIP と `-Store` の MSIX を作る（[DEVELOPMENT_WORKFLOW.md](../DEVELOPMENT_WORKFLOW.md) の公開の手順） | `D:/NeNeNib/releases/v1.0.0/` | 未。候補 `D:/NeNeNib/releases/v1.0.0-candidate-9944470c/`（main `9944470c`）は予行で、上げる物ではない。本番は文書の直し（#1655）と公開の記録の文書 PR が main に入った後の commit から作り、順 4・5・7 はその本番の物で行う（試した物 = 上げる物・2026-11-14 の設計席の決め） |
| 4 | hide | 自己署名の証明書で MSIX の写しに署名して入れる（証明書を `LocalMachine\TrustedPeople` に入れるのに管理者権限が要る。`.pfx` はリポジトリに置かない） | 起動する | 未 |
| 5 | hide | packaged の実機の確かめ（下の表） | 結果を設計席へ。Store 版の登録の扱いは別の ADR | 未 |
| 6 | 設計席 | スクリーンショット 5 枚 × 言語（[screenshots.md](screenshots.md)・窓を前に出すので hide の了承の後） | PNG | 撮影中（2026-11-14・席 SHOT1・候補の exe・置き場 `D:/NeNeNib/evidence/store-1.0.0/screenshots/`） |
| 7 | hide | 順 4 で自己署名で入れた物を `Remove-AppxPackage` で外してから、WACK（Windows App Certification Kit）を管理者で 1 回（[msix.md](msix.md) の §3） | FAIL 0。WARNING と任意の試験の FAIL は認定の注意書きで説明 | 未 |
| 8 | hide | Partner Center に署名なしの `-store.msix` を上げる（Store が署名する）。この文書と listing.md の欄を埋めて申請 | 「Validated」・runFullTrust の承認の警告は想定どおり | 未 |
| 9 | 設計席 | 認定の後に結果を `docs/quality/` の記録（雛形 `release-1.0.0-draft.md`）に書き、この文書の「確かめていないこと」を更新 | | 未 |

### packaged の実機の確かめ（順 5）

| 確かめること | 期待 | なぜ |
| --- | --- | --- |
| 設定・session・history・bookmarks・自動退避の置き場 | ZIP 版の `%LOCALAPPDATA%\NeNeNib` が既にあればそこ、無ければ `Packages\HideyukiMori.NeNeNib_3sft4ch5kzywy\LocalCache\Local\NeNeNib\` | Loupe の実測と同じになるはず（読み）。PRIVACY.md の Store 版の段落の根拠 |
| F1「Windows の右クリックに登録する」 | packaged ではエクスプローラーから見えない（6-C-4 で確かめた。HKCU の書き込みがパッケージ専用の場所に写るためと見ている・写り先は読み） | 見えなければ Store 版では操作を隠すか無効にする（別の ADR・D73 の段 2）。PRIVACY.md と README の FR-033 は「ZIP 版の動き・Store 版では効かない見込みで未実測」と書いてある（#1655）。結果に合わせて直す（2026-11-17: 1.0.0 の確かめ 6-C-4 で見えないと確かめ、1.1.0 から Store 版では F1 の一覧に出さない・#1809・ADR 0178 の追補） |
| 言語サーバー（`lsp=on` と clangd の命令） | 起動して診断が出る | full trust の子プロセス（読み・未実測） |
| `\\wsl.localhost\<distro>` を起点にする | 開ける | full trust はファイルの API を普通に使える（読み） |
| 保存（任意のフォルダ・一時ファイルの置き換え） | 保存できる | ADR 0135 |
| 印刷（F1） | 印刷の窓が出る | XPS の印刷 |

## 1.1.0 の更新の申請（#1815）

1.0.0 の順 1〜9 の形（上の表）を 1.1.0 の本番の物で繰り返す。手は `D:/NeNeNib/evidence/v1.1.0-release/hide-checklist.md`、
手順と道具は同じ folder の `README.md`。

| 順 | 誰 | すること | 状態 |
| --- | --- | --- | --- |
| U1 | 席 | 版を `1.1.0` に上げ、README・PRIVACY.md・掲載文・公開の記録の下書きを今の main に合わせる | この文書の PR（#1815） |
| U2 | 設計席 | 公開元の main（U1 の PR の merge の後の commit）で ZIP と `-Store` の MSIX を作る | 済（公開元 `4fcf258c`・2026-11-21・区切りはまとめ枝 46 ＋ 47 に改めた） |
| U3 | hide | 自己署名で入れて試す（packaged の確かめ・1.1.0 で増えた機能・1.0.0 の設定とタブを読めること）→ 外す → WACK | 済（2026-11-21・WACK `PASS` 18:01:42） |
| U4 | hide | Partner Center で「更新」の申請を作り、パッケージを 1.1.0.0 に差し替え、掲載文の 3 欄を貼って提出 | 提出（Submission 2・2026-11-21 18:30 ごろ JST）・認定され、2026-11-23 に Store で公開 |
| U5 | 設計席 | 認定の後に公開の記録（`docs/quality/release-1.1.0-2026-11-17.md`）の「梱包」「GitHub の公開」「Microsoft Store の提出」「公開の結果」を埋める | 済（2026-11-23・GitHub の `v1.1.0` と再取得の照合 pass まで） |

確かめていないこと（1.1.0）: Partner Center の「更新」の申請で、1.0.0.0 のパッケージを外して 1.1.0.0 を上げる画面の手順と、
前の申請から写される欄（1.0.0 の申請の値を引き継ぐか）。Loupe と Folio の更新の記録はこのリポジトリに無い。
Store から 1.0.0 を入れた PC に、自己署名の 1.1.0 を `Add-AppxPackage` で上書きできるか（署名が違う）。

## 1.2.0 の更新の申請（#2050）

1.1.0 の順 U1〜U5 の形（上の表）を 1.2.0 の本番の物で繰り返す。手は `D:/NeNeNib/evidence/v1.2.0-release/hide-checklist.md`、
手順と道具は同じ folder の `README.md`。V1〜V5 は済んだ（2026-11-27 に Store と GitHub で公開）。

| 順 | 誰 | すること | 状態 |
| --- | --- | --- | --- |
| V1 | 席 | 版を `1.2.0` に上げる（PR #2038・#2034・まとめ枝 52）。README・PRIVACY.md をまとめ枝 52 で、掲載文と公開の記録の前半をこの文書の PR（#2050）で今の main に合わせる | この文書の PR（#2050） |
| V2 | 設計席 | 公開元の main（V1 の PR の merge の後の commit）で ZIP と `-Store` の MSIX を作る | 済（公開元 `b8f0a919`・2026-11-25 15:49） |
| V3 | hide | 自己署名で入れて試す（packaged の確かめ・1.2.0 で増えた機能・1.1.0 の設定とタブを読めること）→ 外す → WACK | 済（2026-11-25・WACK `PASS` 21:39:01） |
| V4 | hide | Partner Center で「更新」の申請を作り、パッケージを 1.2.0.0 に差し替え、掲載文の 3 欄（説明・製品の機能・このバージョンの新機能）を貼って提出。スクリーンショットは差し替えない（1.1.0 の 5 枚のまま・D120） | 提出（Submission 3・2026-11-25 22:00 ごろ JST）・認定され、2026-11-27 に Store で公開 |
| V5 | 設計席 | 認定の後に GitHub の tag `v1.2.0` と Release を出し（D120）、公開の記録（`docs/quality/release-1.2.0-2026-11-25.md`）の「梱包」「GitHub の公開」「Microsoft Store の提出」「公開の結果」を埋める | 済（2026-11-27・GitHub の `v1.2.0` と再取得の照合 pass まで・#2066） |

1.1.0 から変わる所と変わらない所:

- 価格と提供・プロパティ・年齢区分・プライバシーの設問の答えは 1.1.0 と同じ（1.2.0 は通信・利用者同士のやり取り・購入や広告・
  Web の内容の表示を足していない）。
- `runFullTrust` の理由と認定の注意書きの英語の文は 1.1.0 のまま置いてある。1.2.0 では、設定の画面の「言語サーバー」の節の
  「使う」でも命令の行を設定に書けるようになった（#1945）。2 つの文の「enters a command in the settings」「unless a command is
  entered in the settings file」をこのまま使うか、「使う」で選べることを足すかは 設計席の決め（2026-11-25）: このまま使う。「使う」も設定に命令の行を書く操作で、「設定に命令が無ければ何も起動しない」という文の意味は変わらない。
- 1.2.0 の Store 版は `settings.v6` を書く。Store から 1.1.0 を入れた PC では、`settings.v5` を読んで、設定を変えたときに
  `settings.v6` を作る（`settings.v5` は残す・公開の記録の「この版が書く設定の版と鍵の集合」）。

確かめていないこと（1.2.0）: Store から 1.1.0 を入れた PC に、自己署名の 1.2.0 を外さずに上から入れられるか（手順書の見込み・
署名が違う）。1.1.0 の「確かめていないこと」のうち、更新の申請でパッケージを上げると古い物が外れること（hide「新しいのを
一つ上げると古いのは消えるっぽいよ」・1.1.0 の公開の記録）は 1.1.0 で 1 回見ただけ。

## 1.3.0 の更新の申請（#2129）

1.2.0 の順 V1〜V5 の形（上の表）を 1.3.0 の本番の物で繰り返す。手は `D:/NeNeNib/evidence/v1.3.0-release/hide-checklist.md`、
手順と道具は同じ folder の `README.md`、貼った文は `D:/NeNeNib/evidence/v1.3.0-release/store-listing/`（main `b40ebdd8` の
`listing.md` `submission.md` `screenshots.md` から道具で作った・117 ファイル・字数は同じ folder の `counts.md`）。

| 順 | 誰 | すること | 状態 |
| --- | --- | --- | --- |
| W1 | 席 | 版を `1.3.0` に上げる（PR #2113・#2112）。掲載文（PR #2118）とスクリーンショット（PR #2123）と公開の記録の前半（PR #2125）を今の main に合わせる | 済 |
| W2 | 設計席 | 公開元の main（PR #2125 の merge の commit）で ZIP と `-Store` の MSIX を作る | 済（公開元 `6ca9b4be`・2026-12-02 22:38） |
| W3 | hide | 自己署名で入れて試す（packaged の確かめ・1.3.0 で増えた機能・1.2.0 の設定とタブを読めること・1.2.0 と 1.3.0 の行き来）→ 外す → WACK | 済（2026-12-03・WACK `PASS` 22:50:51） |
| W4 | hide | Partner Center で「更新」の申請を作り、パッケージを 1.3.0.0 に差し替え、掲載文（説明・製品の機能の 19 番目・このバージョンの新機能）を 3 言語に貼り、スクリーンショットを 6 枚 × 3 言語に差し替えて提出 | 提出（Submission 5・2026-12-03 23:12 ごろ JST）・認定（hide の知らせ 2026-12-05・この PC の Store 版は `1.3.0.0`） |
| W5 | 設計席 | 認定の後に GitHub の tag `v1.3.0` と Release（日英中の 3 段・D129）を出し、公開の記録の「GitHub の公開」「公開の結果」を埋める | 済（2026-12-05 22:57 JST・`verify-publication.py` は pass・#2139） |

1.2.0 から変わる所と変わらない所（2026-12-03 の申請の画面）:

- 価格と提供・プロパティ・申請オプションは「Unchanged」。年齢区分は「Complete」と出たが、hide はアンケートに触っていない
  （1.3.0 は通信・利用者同士のやり取り・購入や広告・Web の内容の表示を足していない）。
- `runFullTrust` の理由の欄は、パッケージを上げた後に「Restricted capabilities」の問いとして**空で**出た（前の申請の文は写されない）。
  `common/runfulltrust-reason.txt`（この文書の英語の文と同じ）を貼った。次の版の手順書では毎回貼る物として書く。
- 1.3.0 のクイックフィックスとフォルダのブックマークは、`runFullTrust` の理由の文の範囲（設定に命令を書いたときだけ言語サーバーを
  子プロセスで起こす・利用者が選んだフォルダのファイルを読み書きする）に入るので、文は変えていない（設計席・2026-12-03）。
- 1.3.0 の Store 版は `settings.v7` と `folders.v1` を書く。Store から 1.2.0 を入れた PC では、`settings.v6` を読んで、設定を変えたときに
  `settings.v7` を作る（`settings.v6` は残す・hide の手順書 6-A と 6-D で確かめた）。
- Store から 1.2.0 を入れた PC に、自己署名の 1.3.0 を外さずに上から入れられた（`Add-AppxPackage`・1.2.0 の「確かめていないこと」の答え）。

確かめていないこと（1.3.0）: 「新しい申請」を作るボタンの名前（紙に残っていない・1.1.0 と 1.2.0 も同じ）。
→ 解けた（1.4.0 の準備・2026-12-16）: Partner Center の製品の Application overview の「Update your product」の行にある
**「Start update」**（設計席が画面で見た）。

## 1.4.0 の更新の申請（#2297）

1.3.0 の順 W1〜W5 の形（上の表）を 1.4.0 の本番の物で繰り返す。手順と道具の下ごしらえは `D:/NeNeNib/evidence/v1.4.0-release/`
（`README.md`）、貼る文はその下の `store-listing/`（`listing.md` `submission.md` `screenshots.md` から道具
`D:/NeNeNib/scripts/20261216/release-140/extract-store-listing.py` で作る・字数は同じ folder の `counts.md`）。
公開元は main `1b699c86`（#2303）。

| 順 | 誰 | すること | 状態 |
| --- | --- | --- | --- |
| X1 | 席 | 版を `1.4.0` に上げる（#2296）。README・手引き・PRIVACY.md・掲載文・この文書・screenshots.md を今の main に合わせる（#2297） | 済（#2296・#2297） |
| X2 | 設計席 | 公開元の main で ZIP と `-Store` の MSIX を作る | 済（2026-12-16・公開元 `1b699c86`・物の照合は `D:/NeNeNib/evidence/v1.4.0-release/final-verification.md`） |
| X3 | hide | 自己署名で入れて試す（packaged の確かめ・1.4.0 で増えた機能・1.3.0 の設定とタブを読めること・1.3.0 と 1.4.0 の行き来）→ 外す → WACK | 回していない（hide の決め 2026-12-16「Wack無しで今回はいい」・短い起動だけ pass） |
| X4 | hide | Partner Center の製品の Application overview の「Update your product」の行の **Start update** で「更新」の申請を作り、パッケージを 1.4.0.0 に差し替え、`runFullTrust` の理由（毎回空で出る・1.4.0 で文を書き換えた）と認定の注意書きを貼り、掲載文（説明・製品の機能の 1・5・7・11 番目・このバージョンの新機能）を 3 言語に貼って提出。スクリーンショットは差し替えない（1.3.0 の 6 枚のまま・screenshots.md） | 提出（Submission 6・2026-12-16 10:53 JST ごろ・hide の了承のうえ設計席が Partner Center で提出）・認定の時刻は紙に無い。2026-12-18 08:56 JST に公開の目録が 1.4.0.0 |
| X5 | 設計席 | 認定の後に GitHub の tag `v1.4.0` と Release（日英中の 3 段・D129）を出し、公開の記録の「GitHub の公開」「公開の結果」を埋める | 済（2026-12-18 08:57 JST・`verify-publication.py` は pass・#2371） |

1.3.0 から変わる所と変わらない所（申請の前の見込み・画面ではまだ確かめていない）:

- 価格と提供・プロパティ・年齢区分・プライバシーの設問の答えは 1.3.0 と同じ見込み（1.4.0 は通信・利用者同士のやり取り・購入や広告・
  Web の内容の表示を足していない。起動画面の演出は音を出さない絵だけ）。
- `runFullTrust` の理由は 1.4.0 で文を書き換えた（上の「申請オプション」・木のファイル操作を足した）。認定の注意書きに起動画面の演出の 1 文を足した。
- 1.4.0 の Store 版は `settings.v8` と `window.v1` を書く（自分で登録するスニペットは `snippets` のフォルダから読むだけ）。Store から 1.3.0 を
  入れた PC では、`settings.v7` を読んで、設定を変えたときに `settings.v8` を作る（`settings.v7` は残す・README の設定の節）。
- 1.4.0 はクリップボードの共有（Vim の `clipboard=unnamed`）と補完の自動の import を既定でオンにした。掲載文の「ご注意」に 1 行ずつ書いた。

確かめていないこと（1.4.0）: 自分で登録するスニペットのフォルダが Store 版でどこに置かれるか（`%LOCALAPPDATA%` が package の中へ
写される見込み・実機で見ていない）。更新の申請で `runFullTrust` の問いが 1.3.0 と同じく空で出るか。

## 1.5.0 の更新の申請（#2599）

1.4.0 の順 X1〜X5 の形（上の表）を 1.5.0 の本番の物で繰り返す。手順と道具の下ごしらえは `D:/NeNeNib/evidence/v1.5.0-release/`
（`README.md`）、貼る文はその下の `store-listing/`（`listing.md` `submission.md` `screenshots.md` から道具で作る・字数は同じ
folder の `counts.md`）。公開元は版の PR（#2593）が main に入った後に決める。

| 順 | 誰 | すること | 状態 |
| --- | --- | --- | --- |
| Y1 | 席 | 版を `1.5.0` に上げる（#2593）。README・手引き・PRIVACY.md（#2594）と掲載文・この文書（#2599）を今の main に合わせる | 済（2027-01-01・版は main `41c6dce9`・文書は PR #2597 と #2600） |
| Y2 | 設計席 | 公開元の main で ZIP と `-Store` の MSIX を作る | 済（2027-01-01・公開元 `d8488479`・物と照合は公開の記録の「梱包」・短い起動の確かめは 2027-01-02 に pass） |
| Y3 | hide | 自己署名で入れて試す（Store 版の形でしか見られない起動・音・`.nibrc` の置き場と、1.4.0 と 1.5.0 の設定の行き来。新しい機能の通しはまとめ枝の試用で済んでいるので入れない）→ 外す → WACK（回すのは hide の決め 2027-01-02・手順書 `D:/NeNeNib/evidence/v1.5.0-release/hide-checklist.md`） | まだ |
| Y4 | 設計席（hide の了承の後・2027-01-02 の決め） | Partner Center の **Start update** で「更新」の申請を作り、パッケージを 1.5.0.0 に差し替え、`runFullTrust` の理由（毎回空で出る）と認定の注意書きを貼り、掲載文（説明・製品の機能の 9 番目・このバージョンの新機能）を 3 言語に貼って提出 | まだ（申請の日・Submission の番号: ＿＿） |
| Y5 | 設計席 | 認定の後に GitHub の tag `v1.5.0` と Release（日英中の 3 段・D129）を出し、公開の記録の「GitHub の公開」「公開の結果」を埋める | まだ |

1.4.0 から変わる所と変わらない所（申請の前の見込み・画面ではまだ確かめていない）:

- 価格と提供・プロパティ・年齢区分・プライバシーの設問の答えは 1.4.0 と同じ見込み（未確認）。
- `runFullTrust` の理由は変えない。認定の注意書きに 9 つのキーの問いとタイプライターの音の英文を足した。
- 1.5.0 の Store 版は `settings.v9` を書く。Store から 1.4.0 を入れた PC では、`settings.v8` を読んで、設定を変えたときに
  `settings.v9` を作る（`settings.v8` は残す）。
- スクリーンショットを撮り直すかは設計席が別に決める（D208 で暗いモードの既定の配色が変わった）: ＿＿。

確かめていないこと（1.5.0）: Store 版での `.nibrc` の置き場と音。更新の申請で `runFullTrust` の問いが 1.4.0 と同じく空で出るか。

## 出力の置き場（#1581 の道具の形）

- リポジトリの外の `D:\NeNeNib\releases\v<x.y.z>\`（1.0.0 は `v1.0.0`・1.1.0 は `v1.1.0`・1.2.0 は `v1.2.0`・1.3.0 は `v1.3.0`・1.4.0 は `v1.4.0`・1.5.0 は `v1.5.0`）に置く（道具は `D:/NeNeNib/releases`・`D:/NeNeNib/outputs` の下の新しいディレクトリにだけ書く）。
  - `zip\NeNeNib-1.0.0-windows-x64.zip`・`SHA256SUMS`・`package.json`（`eng/package-release.ps1` の出力）
  - `msix\NeNeNib-1.0.0.0-windows-x64-store.msix`・`SHA256SUMS`・`msix.json`・`layout\` `work\` `unpacked\`（`eng/package-msix.ps1 -Store` の出力。名前の版は manifest の Identity の Version と同じ 4 つ組で、`v` は付かない）
  - `wack\`（WACK の報告）
  - `store-listing\{en-US,ja-JP,zh-Hans}\`（listing.md から作る貼り付け用のテキスト。作るなら道具で生成し、手で直さない）
  - `screenshots\{en-US,ja-JP,zh-Hans}\`
- `.msix` と `.pfx` はリポジトリに入れない。リポジトリには記録（`docs/quality/` の日付つきの文書）だけを置く。

**中国語の札**: manifest の `Resources` は `zh-Hans`（文字の種類で言う BCP-47 の札・表示言語の表の中国語（簡体字）と同じ）で、Partner Center は package が宣言した言語から掲載の言語を出す（Microsoft の文書の読み）。
画面の札が `zh-Hans`・`zh-CN`・`zh-Hans-CN` のどれで出るか、別々の掲載になるかは**確かめていない**（V-1589 の L6）。中国語（簡体字）の掲載は Partner Center が出した 1 つにだけ書き、`zh-CN` を別に足さない。

## 決まったこと

- MSIX の manifest の `MinVersion` は `10.0.22621.0`（#1581・[ADR 0186](../adr/0186-msix-is-a-second-package-of-the-same-release-exe.md) の決定・
  SPECIFICATION の動作環境の Windows 11 22H2 以降。Loupe / Folio の `10.0.19041.0` は Windows 10 を支えるためで、Nib は使わない）。

## 確かめていないこと

- Partner Center の「カテゴリ」と「サブカテゴリ」の今の選択肢（Microsoft の文書に一覧が無い。画面で確かめる）。
- 市場を「すべて」にしたとき、掲載の無い言語の市場で英語の掲載が出るか。
- 日本語・中国語の検索語で「全体で 21 単語まで」がどう数えられるか（Loupe でも未確認）。
- packaged の実機の表（順 5）はすべて未実測。
