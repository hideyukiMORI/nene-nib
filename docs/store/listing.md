# Microsoft Store の掲載文 — NeNe Nib 1.5.0

> Issue #1582・施主決定 D88。Partner Center への入力は hide が行う。ここは入力する文面の正本である。
> 欄の上限は [Microsoft の文書](https://learn.microsoft.com/en-us/windows/apps/publish/publish-your-app/msix/add-and-edit-store-listing-info)
> （2026-11-13 に読んだ）と、NeNe Loupe の入力で分かったこと（Loupe の `docs/release/store-listing.md`）に合わせた。
> 申請の手順と申告の答えは [submission.md](submission.md)、スクリーンショットは [screenshots.md](screenshots.md)。

製品名 `NeNe Nib`・Store ID `9NCLGDTFQ529`・発行者の表示名 `Hideyuki Mori`・版 1.5.0（Store の版は `1.5.0.0`。1.0.0 は 2026-11-15 に初回の申請をして公開済み、1.1.0 は「更新」の申請（#1815）をして 2026-11-23 に、1.2.0 は 2 回目の「更新」の申請（#2050）をして 2026-11-27 に、1.3.0 は 3 回目の「更新」の申請（#2129）をして 2026-12-05 に、1.4.0 は 4 回目の「更新」の申請（#2297）をして 2026-12-18 に公開済みで、1.5.0 は 5 回目の「更新」の申請。GitHub の ZIP も同じ素の版 `1.5.0`）。
掲載の言語は日本語・英語・中国語（簡体字）の 3 つ（D88）。

## 書き方の約束

- 各文は README の「What works today」と突き合わせた。**README に無い機能は書かない。** 予定の機能は書かない。
  1.1.0 で入ったプロジェクトの全文検索・プレビュー欄・本文の右クリックのメニュー・
  イージーモーション・タブの札・自動の字下げは説明と製品の機能に足し、「ご注意」の `:s` の族は 1.1.0 の形（`c` フラグ・
  `:d` `:y`・`:g` `:v` の `d` と `s` は有り、ほかの `:g` と `:sort` は無し）に直した（#1815）。
  区切りをまとめ枝 46 に移したとき（#1891）、設定の面・補完・言語サーバーの情報と定義へ・Markdown の表と alert と
  囲みのコードの色とリンクの札・タブの右クリックのメニューを説明と製品の機能に足し、「まだ無い」と書いていた
  「ご注意」の 2 行（言語サーバーは診断だけ・設定の画面とタブのメニュー）を消した。
  区切りをまとめ枝 47 に移したとき（#1924）、説明の Markdown プレビューの段にホイールの 1 文を足し、「新機能」に
  スクロールの行と言語サーバーの保存の後の診断（日本語と中国語は起動の失敗の知らせも）を足した。英語の「新機能」は
  1,500 文字に収めるために、ほかの行の言い回しを詰め、本文とタブの右クリックのメニューを 1 行にまとめた。
  1.2.0（#2050）では、説明の「そのほかの機能」の 2 分割の行と言語サーバーの行を直し（境界線のドラッグ・参照と記号の一覧・
  引数の情報・整形・名前の変更）、インデントガイド・キャレットの動き・打ったときの粒の 1 行を足した。製品の機能は 20 項目の
  ままで、欄 7（2 分割）と欄 19（言語サーバー）の文を直した。「新機能」は 1.2.0 の文に置き換えた（1.1.0 の文は git の履歴と
  `D:/NeNeNib/evidence/v1.1.0-release/store-listing/`）。クイックフィックス・不可視文字・括弧の色分けは次の版なので書かない。
  1.3.0（#2117）では、説明の「そのほかの機能」の 4 行（Ctrl+P の出どころ・言語サーバー・既定オフの飾り・Vim の字下げ）を直し、
  欄 19（言語サーバー）の末尾にクイックフィックスを足した。製品の機能は 20 項目のまま。不可視文字と括弧の色分けは既定オフの飾りなので、
  1.2.0 のインデントガイドと同じく製品の機能の欄には足さない。「新機能」は 1.3.0 の文に置き換えた（1.2.0 の文は git の履歴と
  `D:/NeNeNib/evidence/v1.2.0-release/store-listing/`）。フォルダのブックマークの行は #2109（R1・#2102）が main に入った後に貼る。
  速さの文と脚注 [^speed] は 1.3.0 でも変えない（照合は脚注の末尾・#2117）。
  1.4.0（#2297）では、説明の「そのほかの機能」のタブ・エクスプローラー・補完の 3 行を直し、F1 の行の「鍵」を「キー」にし、
  窓（F11 と操作中の枠）・ほかのアプリが書き換えたファイル・編集（行のコメント・字下げ・Tab・ドラッグ）・Emmet・字下げの保存・
  起動画面の演出の 6 行を足した。「ご注意」の `:g` の行を 1.4.0 の形（`:m` `:t` `:j` と `:g` の中の `m` `t` `j` `>` `<`）に直し、
  クリップボードの共有と補完の自動の import が既定でオンになった事を 1 行ずつ足した。製品の機能は 20 項目のままで、欄 5（タブと窓の位置）・
  欄 7（エクスプローラーのファイル操作）・欄 11（「鍵」→「キー」）の文を直した。「新機能」は 1.4.0 の文に置き換えた（1.3.0 の文は git の履歴と
  `D:/NeNeNib/evidence/v1.3.0-release/store-listing/`）。速さの文は、まとめ枝 58 の有効なゲートの中央値を 5 ms 刻みで実測より速く見せない側へ
  丸めた値に直した（起動 約 50 ms・16 MiB を開く 約 55 ms・脚注 [^speed]）。スクリーンショットは 1.3.0 の 6 枚のまま（screenshots.md）。
  1.5.0（#2599）では、説明の「そのほかの機能」の色分け（25 → 26 言語）・Emmet・外の変更の行を直し、タブの並べ替え・補完の絞り込み・
  Tab の幅・タイプライターの音を足し、Zen モードと .nibrc の 2 行を足した。「ご注意」は :sort を有りに直し、9 つのキーの問いと、
  Tab と閉じタグの 2 行を足した。製品の機能は 20 項目のままで、欄 9（色分けの数）だけを直した。「新機能」は 1.5.0 の文に置き換え、
  暗いモードの既定の配色の 1 行（施主決定 D208）を入れた（1.4.0 の文は git の履歴と `D:/NeNeNib/evidence/v1.4.0-release/store-listing/`）。
  速さの文は変えない。テーマの数 125 は 1.4.0 の値のまま。
  速さの文と脚注 [^speed] は 1.1.0 のままで、1.2.0 でも変えない（設計席の決め 2026-11-25: まとめ枝 52 の速さのゲートは起動 42.025 ms・単打 0.582 ms・16 MiB を開く 52.375 ms で、1.1.0 のまとめ枝の値（起動 45〜46 ms）より大きくない・公開の記録 `release-1.2.0-2026-11-25.md`）。
- F1「Windows の右クリックに登録する」は掲載文に書かない。Store 版（MSIX）ではエクスプローラーに出ないことを 1.0.0 で
  実機で確かめ（submission.md の「packaged の実機の確かめ」）、1.1.0 から Store 版の F1 の一覧に出さない（#1809）。
- 説明の欄には HTML・コード例・URL を入れない（Microsoft の文書）。サポートとプライバシーの URL は専用の欄に入れる。
- 製品の機能の各項目には箇条書きの記号を付けない（Store が付ける）。
- 最上級（「最速」「fastest」）を使わない。速さは測った値と、測った機械を添えて書く（脚注 [^speed]）。
- **貼る前の確かめ**: 「表示は日本語・英語・中国語（簡体字）」の文は 1.0.0 で確かめた。1.1.0 でも表示言語は同じ 3 つ
  （韓国語・スペイン語・ドイツ語は後の版・施主決定 D100）。
  1.1.0 で足した文（全文検索・プレビュー欄・右クリックのメニュー・イージーモーション・設定の面・補完・言語サーバー・
  Markdown の表とリンク・プレビューのホイール）は、1.1.0 の exe で動くことを施主の試用で確かめて貼った。
  1.2.0 で足した文（言語サーバーの参照・記号・引数の情報・整形・名前の変更と言語ごとのサーバー・補完の一覧の確定・
  2 分割の大きさ・インデントガイド・キャレットの動きと粒・設定の選ぶ欄の一覧）は、申請する 1.2.0 の exe で動くことを
  施主の試用（`D:/NeNeNib/evidence/v1.2.0-release/hide-checklist.md`）で確かめてから貼る。
  1.3.0 で足した文（クイックフィックス・不可視文字・括弧の色分け・Vim の字下げの幅・字の大きさと字体のプレビュー・マークの一覧・
  フォルダのブックマーク・範囲だけの Ex の行）は、申請する 1.3.0 の exe で動くことを施主の試用
  （`D:/NeNeNib/evidence/v1.3.0-release/hide-checklist.md`）で確かめてから貼る。
  1.4.0 で足した文（エクスプローラーのファイル操作と読み直し・ほかのアプリが書き換えたファイル・窓の位置と F11・ゴーストテキスト・
  打ち始めの補完とスニペット・自分のスニペット・自動の import・ドラッグ・Tab の字下げ・行のコメント・字下げの変換と保存・
  クリップボードの共有の既定オン・Vim の Ex の命令・起動画面の演出・Emmet・PowerShell の言語サーバー）は、申請する 1.4.0 の exe で
  動くことを施主の試用で確かめてから貼る（まとめ枝 55〜58 の試用は 2026-12-16 の日報）。
  1.5.0 で足した文（9 つのキーの問い・Emmet のキーと包む操作・閉じタグ・外の変更の読み直し・.nibrc・Zen モード・タブの並べ替え・
  すべて保存・Tab の幅・補完の絞り込みと種類と説明・新しい名前から書き始める・タイプライターの音・Vim のマウスと命令・
  Visual Basic・設定の説明・暗いモードの既定の配色）は、申請する 1.5.0 の exe で動くことを施主の試用で確かめてから貼る。
- 「通常」の言い方は施主決定 D89（画面の名前は英語 `Basic`・中国語 `标准`）。中国語の文は画面と同じ `标准编辑` と書き、`普通` を使わない（Vim の「普通模式」と紛れる）。英語の説明の文は画面の名前を引かない所なので ordinary editing のまま。
- 端末の表示からではなく、このファイルをエディタで開いてコピーする（端末からは折り返しの位置に改行が入る）。

## 欄の上限（Microsoft の文書・2026-11-13）

| 欄 | 上限 | この原稿 |
| --- | --- | --- |
| 説明 | 10,000 文字・必須・平文 | 各言語 10,000 文字未満。貼り付け用のファイルと道具の数えた値は、掲載文が main に入った後に設計席が道具で作る `D:/NeNeNib/evidence/v1.5.0-release/store-listing/counts.md`（1.4.0 の値は `v1.4.0-release/store-listing/counts.md`、1.3.0 の値は `v1.3.0-release/store-listing/counts.md`、1.2.0 の値は `v1.2.0-release/store-listing/counts.md`、1.1.0 の値は `v1.1.0-release/store-listing/counts.md`・#1815） |
| 短い説明 | 1,000 文字（表示は最初の 270 文字。270 未満を推奨） | 各言語 270 文字未満 |
| 製品の機能 | 1 項目 200 文字・20 項目まで | 各言語 20 項目（1.1.0 で 6 項目足して上限に届いた・1.2.0 は数を変えず欄 7 と 19 の文を、1.4.0 は欄 1・5・7・11 の文を直した） |
| 検索語 | 7 個・各 40 文字・全体で 21 単語（Loupe の入力画面の表示） | 各言語 7 個 |
| このバージョンの新機能 | 1,500 文字。初回の申請（1.0.0）では空欄にした（Microsoft の文書） | 1.5.0 の文（各言語 1,500 文字未満。英語は行の間の改行を 2 文字に数えても 1,500 以下・数は `counts.md`） |
| スクリーンショットの説明 | 200 文字 | screenshots.md |

---

## 日本語（ja-JP）

### 製品名

```text
NeNe Nib
```

### 短い説明

```text
すぐ起動して軽く打てる、Windows のテキストエディタ。メモ帳のような普通の操作と Vim の操作をキー 1 つで切り替えられ、Markdown のプレビューも横に並べて見られます。
```

### 説明

```text
NeNe Nib は、Windows 11 のための軽いテキストエディタです。1 つの実行ファイルだけで動き、追加のランタイムは要りません。

■ 軽さ
開発者の PC での実測で、起動から最初の画面まで約 50 ms、1 回の打鍵が画面に出るまで 1 ms 未満です。16 MiB のファイルも約 55 ms で開きます。最大 1 GiB の UTF-8 のファイルは裏で読み込むので、読み込みの間もほかのタブを使えます。

■ 普通の操作と Vim の操作を切り替え
メモ帳と同じ感覚の普通の操作（検索・置換・行へ移動・印刷・日時の挿入）と、Vim の操作を Ctrl+Shift+Space かステータスバーのクリックで切り替えます。Vim の操作は本物の Vim 9.1 の動きと照らし合わせて作っています。移動・オペレータ・テキストオブジェクト・検索・マーク・ジャンプの列・ドットの繰り返し・マクロ・レジスタ・矩形の選択・map に対応します。

■ Markdown プレビュー
Ctrl+Shift+M で、編集中の Markdown を隣の欄に整えて表示します。もう一度押すと全面の表示、さらに押すと閉じます。端末の中の画像（PNG・JPEG・GIF の最初のコマ・BMP）を本文の流れの中に表示し、タスクリストのチェックボックスはクリックで切り替えられます。表と GitHub の alert（NOTE・TIP など）・打ち消し線も表示し、枠より広い表は横に送れます。囲みのコードには本文と同じ構文の色が付きます。ホイールは 1 刻みごとに動き、長いコードや画像の中でも止まりません。リンクをクリックすると本当の宛先を小さな札で見せ、確かめてから既定のブラウザやメールで開きます。#見出し のリンクはその見出しへ跳びます。

■ プロジェクトの全文検索とプレビュー
Ctrl+Shift+F で、エクスプローラーの起点のフォルダ（無ければ開いている文書のフォルダ）の下のファイルを全文検索します。打つたびに探し直し、見つかった行が届いた順に並びます。Enter でそのファイルのその行を開きます。Ctrl+P の一覧では、選んだ候補の中身を右か下のプレビュー欄に表示します（Ctrl+Shift+P で右・下・なしを切り替え）。

■ そのほかの機能
・タイトルバーのタブ。次の起動で前回のタブが戻り、窓も前の位置と大きさで開きます。タブはドラッグで並べ替えられます
・F11 で全画面表示。分割したときは操作中の枠が分かります
・Zen モード。本文だけを画面の中央に出します
・Ctrl+P で、開いているタブ・ファイルとフォルダのブックマーク・最近閉じたファイル・同じフォルダのファイル・Vim のマークをまとめて探せます
・左側のファイルエクスプローラー（Ctrl+Shift+E）。ファイルとフォルダを作り、名前を変え、ごみ箱へ送れます
・左右・上下の 2 分割。境界線をドラッグして大きさを変えられます
・125 種類の組み込みのテーマ。Windows のライト／ダークに従います
・26 言語の構文の色分け
・UTF-8・Shift_JIS・UTF-16 と、CRLF・LF を読んだ形のまま保存
・日本語入力（IME）に対応
・30 秒ごとの自動退避。異常終了の後に 1 回だけ戻すかを聞きます
・ほかのアプリが書き換えたファイルは、窓に戻ったときに読み直します。保存していない変更があるときは、保存する前に聞きます（黙って上書きしません）
・F1 の一覧から、ファイル・タブ・表示・文字コード・検索・印刷などの操作を探して実行（Vim のキーは一覧の外）
・HTML・XML・PHP・Vue・Svelte の文書で、Emmet の省略記法を Tab か Ctrl+E で展開（Vim の INSERT は Ctrl+Y ,）。選んだ文字をタグで包む操作と、閉じタグの自動挿入もあります
・本文の右クリックのメニュー（切り取り・コピー・貼り付け・削除・すべて選択・検索・置換）。Vim のモードでも使えます
・行のコメントの切り替え（通常は Ctrl+/・Vim は gc）。字下げをまとめて空白 / Tab に変える操作。通常モードの Tab / Shift+Tab は VS Code と同じ字下げ。選んだ文字をドラッグして動かせます（Ctrl で複写）
・タブの右クリックのメニュー（エクスプローラーで場所を開く・パスをコピー・ほかのタブを閉じる・右のタブを閉じるなど）
・設定（Ctrl+,）。窓の右に開き、配色・字体・文字の大きさなどを探して切り替えると、その場で本文に効きます
・手で書くカスタマイズのファイル（.nibrc）。:set や :map の行を起動のたびに効かせ、間違った行を教えます
・補完（通常の操作は Ctrl+Space・Vim の INSERT は Ctrl-n）。開いている文書の語から候補を出します。Tab で入る字を行末に薄く見せます（ゴーストテキスト）。言語サーバーを使うときは、名前を打ち始めると一覧が開き、スニペットは Tab で回る穴埋めとして入ります。自分で登録したスニペットは、VS Code と同じ形のファイルを置いて語 + Tab で展開できます。確定と一緒に import が入ることもあります。途中の字だけでも候補が見つかり、種類と説明が出ます
・タブにマウスを載せると、そのファイルのフルパスを小さな札で表示
・Vim のイージーモーション: バックスラッシュを 2 回打ってから w・b・e・j・k・l や f・F・s と文字を打つと、見えている跳び先に小さな札が出て、札の文字を打つとそこへ跳びます
・Vim の自動の字下げと字下げの幅（:set autoindent・shiftwidth・expandtab）
・字下げの幅・Tab の幅・空白 / Tab・Vim の softtabstop を設定に保存
・言語サーバーの診断・補完・情報の表示・定義へ移動・参照と記号の一覧・引数の情報・整形・名前の変更・クイックフィックス（既定はオフ。設定で選んだサーバーだけを起動します）
・インデントガイド・不可視文字・括弧の色分け・キャレットの動き・打ったときの粒・タイプライターの音（どれも既定はオフ）
・起動画面を 5 分ほどさわらずにいると出る演出（既定はオン・設定で止められます）

■ プライバシー
アカウントは不要です。利用状況を送らず、アプリ自身はネットワークに接続しません。Markdown プレビューのリンクは、札で確かめた後に既定のブラウザかメールに渡すだけです。設定と履歴は端末の中に保存します。

■ ご注意
・動作環境: Windows 11（22H2 以降・x64）。Windows 10 には対応していません。
・表示は日本語・英語・中国語（簡体字）です。
・Vim の置換（:s・:&・&・g&）と、1 件ずつ確かめながら置換する c フラグ、:d・:y・:m・:t・:j、:g と :v（d・s・m・t・j・>・<）に対応しています。:sort もあります。:g のほかの命令はまだありません。
・Vim のモードに初めて切り替えると、Vim と Windows で働きが違う 9 つのキーをどちらに合わせるか聞きます（設定で変えられます）。
・Vim のコピーと貼り付けは、はじめから Windows のクリップボードを使います（レジスタを指定しない x・dd・c・yy が書き換えます。:set clipboard= か設定で切れます）。
・言語サーバーを使うとき、補完を確定すると import の行も一緒に入ることがあります（:set noautoimport か設定で切れます）。
・全文検索は UTF-8 のファイルだけを探します（Shift_JIS などのファイルの中は探しません）。
・HTML などの文書では、Tab が Emmet の展開になる場面があり、閉じタグが自動で入ります（どちらも設定で切れます）。
・MIT License のオープンソースです。
```

### 製品の機能

```text
起動から最初の画面まで約 50 ms、1 回の打鍵の表示は 1 ms 未満（開発者の PC での実測）
普通の操作と Vim の操作を Ctrl+Shift+Space で切り替え
本物の Vim 9.1 と照らし合わせて作った Vim の操作（移動・オペレータ・テキストオブジェクト・マクロ・レジスタ・矩形の選択）
Markdown プレビュー（隣の欄・全面）。端末の中の画像とチェックボックスに対応
タイトルバーのタブと、前回のタブ・窓の位置の復元
Ctrl+P でタブ・ブックマーク・最近のファイル・同じフォルダのファイルを探す
ファイルの作成・名前の変更・ごみ箱へができるファイルエクスプローラーと、大きさを変えられる 2 分割の表示
125 種類のテーマ。Windows のライト／ダークに従う
26 言語の構文の色分け
UTF-8・Shift_JIS・UTF-16 と改行の形を読んだまま保存。最大 1 GiB の UTF-8 を裏で読み込み
検索・置換・行へ移動・日時の挿入はメモ帳と同じキー。印刷は F1 の一覧から
日本語入力（IME）に対応
30 秒ごとの自動退避
アカウント不要・利用状況の送信なし・アプリ自身は通信しない
Ctrl+Shift+F でフォルダの下のファイルを全文検索。選んだ候補の中身をプレビュー欄に表示
本文の右クリックのメニュー（切り取り・コピー・貼り付けなど）。Vim のモードでも使える
Vim のイージーモーション。見えている跳び先に小さな札を出して、札の文字で跳ぶ
設定（Ctrl+,）。切り替えはその場で本文に効き、閉じると保存
補完（Ctrl+Space・Vim の INSERT の Ctrl-n）と、言語サーバーの定義へ移動・参照・整形・名前の変更・クイックフィックス
Markdown の表・alert・囲みのコードの色。リンクは宛先を札で確かめてから開く
```

### 検索語

```text
テキストエディタ
Vim
Markdown
メモ帳
エディタ
プログラミング
軽量
```

### このバージョンの新機能

1.0.0 の初回の申請では空欄にした。1.5.0 の文（1,500 文字以内）:

```text
・Vim のモードに初めて切り替えると、Vim と Windows で働きが違う 9 つのキー（Ctrl+X・V・A・Y・F・O・W、Tab、日本語入力）をどちらに合わせるか聞きます。前から Vim を使っている方にも 1 回聞きます。設定で後から変えられます。
・Emmet: HTML・XML・PHP・Vue・Svelte で、省略記法を Tab か Ctrl+E（Vim の INSERT は Ctrl+Y ,）で展開します（既定はオン・:set noemmettab で Tab だけ切れます）。選んだ文字をタグで包む「Emmet で包む」も F1 の一覧にあります。JSX・TSX は設定で入れられます。
・閉じタグの自動挿入: HTML・XML・PHP で開きタグの > を打つと、閉じタグが入ります（既定はオン）。
・ほかのアプリが書き換えたファイルに、窓へ戻ったときに気付きます。保存していない変更が無ければ聞かずに読み直し、在れば題名に △ を付けます（既定はオン）。
・Windows が暗いモードで、配色を選んでいないときの色が、茄子色（ubuntu-aubergine）から Alloy Core になりました。前の色は :colorscheme ubuntu-aubergine か設定の配色で選べます。
・手で書くカスタマイズのファイル .nibrc: :set や :map の行を書いておくと、起動のたびに効きます。F1 の「カスタマイズを開く」で開くと、間違った行を教えます。
・Zen モード: 本文だけを画面の中央に出します（F1 の一覧から・Esc 2 回で戻ります）。
・タブをドラッグして並べ替えられます。「すべて保存」も足しました。
・Tab の幅を変えられます（設定の「Tab の幅」）。
・補完: 途中の字だけでも候補が見つかり、種類と説明が出ます。
・まだ無い名前のファイルから書き始められます（NeNeNib.exe new.txt など）。
・タイプライターの音（既定はオフ）。
・Vim: マウスのドラッグで選択、Ctrl+Z で取り消し、入力途中のキーの表示、:sort・:wa・:reg・:r、検索のずらし（/探す/e）などに対応しました。
・Visual Basic の色分け。設定の面に項目の説明が出ます。
・直し: シンボリックリンクのファイルを保存できるようになりました。分割した枠の位置が動く不具合なども直しました。
```

---

## 英語（en-US）

### Product name

```text
NeNe Nib
```

### Short description

```text
A lightweight text editor for Windows that opens instantly and keeps up with your typing. Switch between ordinary Notepad-style editing and Vim editing with one key, and preview Markdown side by side.
```

### Description

```text
NeNe Nib is a lightweight text editor for Windows 11. It is a single executable with no extra runtime to install.

Light and quick
Measured on the developer's PC, the first screen appears about 50 ms after launch, and a keystroke reaches the screen in under 1 ms. A 16 MiB file opens in about 55 ms. UTF-8 files of up to 1 GiB are read in the background, so your other tabs stay usable while they load.

Ordinary editing or Vim editing
Switch between ordinary editing, which works like Notepad (find, replace, go to line, print, insert date and time), and Vim editing with Ctrl+Shift+Space or a click on the status bar. The Vim editing is built from scratch and checked against the real Vim 9.1. It covers motions, operators, text objects, search, marks, the jump list, dot repeat, macros, registers, blockwise selection and map.

Markdown preview
Press Ctrl+Shift+M to see the Markdown you are editing, rendered in the next pane. Press it again for a full view, and once more to close it. Local images (PNG, JPEG, the first frame of a GIF, BMP) appear in the text, and task-list checkboxes can be clicked. Tables, GitHub alerts (NOTE, TIP and more) and strikethrough are drawn too, and a table wider than the pane scrolls sideways. Fenced code gets the editor's syntax colors. The wheel moves the preview on every notch, even inside long code and images. A click on a link shows its real destination in a small card, and it opens in the default browser or mail app only after you confirm. A #heading link jumps to that heading.

Project-wide search with a preview
Press Ctrl+Shift+F to search the files under the explorer's root folder, or under the folder of the document you are editing. Every change to the search text starts a new search, the matching lines arrive as they are found, and Enter opens the file at that line. In the Ctrl+P list, a preview pane shows the chosen entry's text to the right or below (Ctrl+Shift+P switches between right, below and off).

Also included
• Tabs in the title bar, restored the next time you start, in a window opened where it was closed; drag tabs to reorder them
• Full screen with F11; the pane you are working in is marked when the window is split
• Zen mode shows only the text, centered on the screen
• Ctrl+P finds open tabs, file and folder bookmarks, recently closed files, files in the same folder and Vim marks in one list
• A file explorer on the left (Ctrl+Shift+E) that creates, renames and recycles files and folders
• Two split panes, side by side or one above the other; drag the border to resize them
• 125 built-in themes that follow the Windows light or dark setting
• Syntax colors for 26 languages
• UTF-8, Shift_JIS and UTF-16, with CRLF or LF kept as read
• Japanese input (IME)
• Autosave every 30 seconds, offered back once after an abnormal exit
• A file changed by another app is reloaded when you come back to the window; if you have unsaved changes, Nib asks before saving and never overwrites silently
• F1 lists the commands for files, tabs, view, encodings, find, print and more, so you can find and run them (Vim keys are not in the list)
• Emmet abbreviations expanded with Tab or Ctrl+E (Ctrl+Y , in Vim INSERT) in HTML, XML, PHP, Vue and Svelte documents, wrapping text in tags, and closing tags added as you type
• A right-click menu in the text (cut, copy, paste, delete, select all, find, replace), also in Vim editing
• Toggling line comments (Ctrl+/ in ordinary mode, gc in Vim), changing indents to spaces or Tabs all at once, Tab and Shift+Tab indenting like VS Code, and moving selected text by dragging it (Ctrl copies)
• A right-click menu on tabs (Reveal in File Explorer, Copy Path, Close Other Tabs, Close Tabs to the Right and more)
• A settings drawer (Ctrl+,) at the right: find and switch themes, fonts, text size and more, applied at once
• A customization file you write by hand (.nibrc): :set and :map lines applied at every start, with mistakes pointed out
• Completion (Ctrl+Space in ordinary editing, Ctrl-n in Vim INSERT) from the words of the open documents; ghost text shows faintly at the line end what Tab would put in; with a language server, the list opens as you start typing a name and snippets become fields you move through with Tab; your own snippets (VS Code–style files) expand with a word and Tab, and accepting a completion can add an import too; names are found from scattered letters, with their kind and description
• Rest the pointer on a tab to see the file's full path in a small tip
• Vim easymotion: type backslash twice and then w, b, e, j, k or l, or f, F or s and a character, and every visible target gets a small label; type the label to jump there
• Vim autoindent and indent width (:set autoindent, shiftwidth, expandtab)
• Indent width, Tab width, spaces / Tabs and Vim's softtabstop are saved in Settings
• Language-server diagnostics, completion, information, go-to-definition, references, symbols, parameter info, formatting, rename and quick fixes (off by default; starts only the servers you choose in the settings)
• Indent guides, invisible characters, bracket colors, caret motion, typing sparks, typewriter sounds (all off by default)
• A short animation on the start screen after about 5 minutes untouched (on by default; can be turned off in Settings)

Privacy
No account is needed. The app sends no usage data and makes no network connections of its own. A link in the Markdown preview is only handed to the default browser or mail app after you confirm it in a small card. Settings and history stay on your device.

Good to know
• Requires Windows 11 (version 22H2 or later, x64). Windows 10 is not supported.
• The interface is available in Japanese, English and Simplified Chinese.
• Vim's substitute (:s, :&, & and g&) is available with its c (confirm) flag, as are :d, :y, :m, :t, :j and :sort, and :g and :v with d, s, m, t, j, > and <; the other :g commands are not yet.
• The first time you switch to Vim editing, Nib asks whether nine keys that differ between Vim and Windows should follow Vim or Windows (you can change it in Settings).
• Vim copy and paste uses the Windows clipboard from the start (x, dd, c and yy without a register overwrite it; turn it off with :set clipboard= or in Settings).
• With a language server, accepting a completion can also add an import line (turn it off with :set noautoimport or in Settings).
• Project-wide search reads UTF-8 files only (it does not search inside Shift_JIS and other files).
• In HTML and similar documents, Tab can expand an Emmet abbreviation and closing tags are added for you (both can be turned off in Settings).
• Open source under the MIT License.
```

### Product features

```text
About 50 ms from launch to the first screen, under 1 ms per keystroke (measured on the developer's PC)
Switch between ordinary editing and Vim editing with Ctrl+Shift+Space
Vim editing checked against the real Vim 9.1: motions, operators, text objects, macros, registers, blockwise selection
Markdown preview in the next pane or full view, with local images and clickable checkboxes
Tabs in the title bar, restored on the next start with the window position
Ctrl+P finds tabs, bookmarks, recent files and files in the current folder
File explorer with create, rename and Recycle Bin, and two split panes you can resize
125 themes that follow the Windows light or dark setting
Syntax colors for 26 languages
UTF-8, Shift_JIS and UTF-16 with line endings kept as read; UTF-8 files up to 1 GiB load in the background
Find, replace, go to line and insert date and time with Notepad's keys; print from the F1 list
Japanese input (IME)
Autosave every 30 seconds
No account, no usage data, no network connections of its own
Project-wide search with Ctrl+Shift+F, and a preview pane for the chosen entry
A right-click menu in the text (cut, copy, paste and more), also in Vim editing
Vim easymotion: small labels on the visible targets, type one to jump there
A settings drawer (Ctrl+,): changes apply at once and are saved on closing
Completion (Ctrl+Space, Vim INSERT Ctrl-n), and language-server go-to-definition, references, formatting, rename and quick fixes
Markdown tables, alerts and colored code blocks; a link shows its real destination before it opens
```

### Search terms

```text
text editor
Vim
Markdown
notepad
code editor
lightweight
Markdown preview
```

### What's new in this version

Left blank for the first submission (1.0.0, Microsoft's guidance). The text for 1.5.0 (up to 1,500 characters):

```text
• The first time you switch to Vim mode, Nib asks whether nine keys (Ctrl+X, V, A, Y, F, O, W, Tab and the IME) should follow Vim or Windows. Existing Vim users are asked once too. Change it later in Settings.
• Emmet: Tab or Ctrl+E (Ctrl+Y , in Vim INSERT) expands abbreviations in HTML, XML, PHP, Vue and Svelte (on by default; :set noemmettab frees Tab). Wrap with Emmet is in the F1 list.
• Closing tags are added as you type in HTML, XML and PHP (on by default).
• Files changed by another app are noticed when you return to the window, and reloaded without asking if you have no unsaved changes (on by default).
• With Windows in dark mode and no color scheme chosen, the default is now Alloy Core, not ubuntu-aubergine (get it back with :colorscheme ubuntu-aubergine or in Settings).
• .nibrc: a hand-written file of :set and :map lines, applied at every start, with mistakes pointed out.
• Zen mode shows only the text, centered (F1; Esc twice to leave).
• Drag tabs to reorder them. Save All.
• Change the Tab width in Settings.
• Completion finds names from scattered letters and shows kinds and descriptions.
• Start from a new file name (NeNeNib.exe new.txt).
• Typewriter sounds (off by default).
• Vim: mouse selection, Ctrl+Z to undo, pending keys in the status bar, :sort, :wa, :reg, :r, search offsets (/pat/e) and more.
• Visual Basic colors. Descriptions in Settings.
• Fixes: files behind symbolic links can be saved; split panes keep their place in more edits.
```

---

## 中国語（簡体字・manifest の札は zh-Hans）— 機械の訳・レビュー歓迎

> この節は設計席が日本語と英語から訳した文で、中国語を母語とする人のレビューを受けていない。
> 誤りや不自然な所は GitHub の Issue で知らせてほしい（Machine translation; reviews are welcome via GitHub issues）。

### 产品名称

```text
NeNe Nib
```

### 简短说明

```text
启动迅速、输入流畅的 Windows 文本编辑器。只需一个按键，即可在类似记事本的标准编辑和 Vim 编辑之间切换，还能并排预览 Markdown。
```

### 说明

```text
NeNe Nib 是一款适用于 Windows 11 的轻量文本编辑器。只有一个可执行文件，无需安装额外的运行库。

轻巧迅速
在开发者的电脑上实测，从启动到显示第一个画面约 50 毫秒，一次按键显示到屏幕上不到 1 毫秒。打开 16 MiB 的文件约需 55 毫秒。最大 1 GiB 的 UTF-8 文件在后台读取，读取期间其他标签页仍可正常使用。

标准编辑与 Vim 编辑
按 Ctrl+Shift+Space 或点击状态栏，即可在标准编辑（与记事本相同的操作：查找、替换、转到行、打印、插入日期和时间）和 Vim 编辑之间切换。Vim 编辑从零开始实现，并与真正的 Vim 9.1 进行对照验证。支持移动、操作符、文本对象、搜索、标记、跳转列表、点号重复、宏、寄存器、块选择和 map。

Markdown 预览
按 Ctrl+Shift+M，即可在旁边的窗格中查看正在编辑的 Markdown 的排版效果。再按一次切换为全屏显示，再按一次关闭。本地图片（PNG、JPEG、GIF 的第一帧、BMP）显示在正文中，任务列表的复选框可以点击切换。还会显示表格、GitHub 的 alert（NOTE、TIP 等）和删除线，较宽的表格可以横向滚动。围栏代码块使用与正文相同的语法着色。滚轮每滚动一格预览都会移动，在长代码和图片中也不会停住。点击链接时，先在小卡片中显示真正的目标，确认后才用默认的浏览器或邮件应用打开。#标题 链接会跳转到该标题。

项目全文搜索与预览
按 Ctrl+Shift+F，即可搜索资源管理器的根文件夹（没有时为正在编辑的文档所在的文件夹）下的文件。每次修改搜索文字都会重新搜索，找到的行按到达的顺序列出，按 Enter 即可打开该文件的该行。在 Ctrl+P 的列表中，预览窗格会在右侧或下方显示所选项的内容（按 Ctrl+Shift+P 在右侧、下方和关闭之间切换）。

其他功能
• 标题栏中的标签页，下次启动时自动恢复，窗口也在上次的位置和大小打开，可拖动标签页调整顺序
• 按 F11 全屏显示；拆分窗口时可看出当前操作的窗格
• Zen 模式，只在屏幕中央显示正文
• 用 Ctrl+P 可同时查找打开的标签页、文件和文件夹书签、最近关闭的文件、同一文件夹中的文件和 Vim 的标记
• 左侧的文件资源管理器（Ctrl+Shift+E），可新建、重命名文件和文件夹并移到回收站
• 左右或上下两个分割窗格，拖动分隔线即可调整大小
• 125 种内置主题，跟随 Windows 的浅色或深色设置
• 26 种语言的语法高亮
• 支持 UTF-8、Shift_JIS 和 UTF-16，按读取时的形式保留 CRLF 或 LF
• 支持日语输入法（IME）
• 每 30 秒自动备份，异常退出后下次启动时询问一次是否恢复
• 被其他应用改写的文件会在返回窗口时重新载入；有未保存的更改时，会在保存前询问，不会悄悄覆盖
• 按 F1 列出文件、标签页、显示、编码、查找、打印等操作，可以查找并执行（Vim 按键不在列表中）
• 在 HTML、XML、PHP、Vue、Svelte 文档中，用 Tab 或 Ctrl+E（Vim 的 INSERT 中为 Ctrl+Y ,）展开 Emmet 缩写，还可用标签包裹所选文字，并自动插入结束标签
• 正文的右键菜单（剪切、复制、粘贴、删除、全选、查找、替换），Vim 编辑中也可使用
• 切换行注释（标准编辑 Ctrl+/，Vim 用 gc）、批量将缩进改为空格 / Tab、像 VS Code 一样用 Tab / Shift+Tab 缩进，以及拖动所选文字来移动（按住 Ctrl 复制）
• 标签页的右键菜单（在文件资源管理器中显示、复制路径、关闭其他标签页、关闭右侧的标签页等）
• 设置面板（Ctrl+,）在窗口右侧打开，搜索并切换配色、字体、字号等，正文会立即生效
• 手写的自定义文件（.nibrc）：每次启动时应用 :set 和 :map 的行，并指出有误的行
• 补全（标准编辑中按 Ctrl+Space，Vim 的 INSERT 中按 Ctrl-n），从打开的文档的单词中显示候选，并在行尾淡色显示按 Tab 将插入的文字（幽灵文本）；使用语言服务器时，开始输入名称就会打开列表，代码片段会作为可用 Tab 依次填写的位置插入；可用 VS Code 格式的文件登记自己的代码片段，输入词后按 Tab 展开，确认补全时有时还会一并添加 import；输入不连续的字符也能找到候选，并显示种类和说明
• 鼠标停在标签页上时，以小提示显示文件的完整路径
• Vim 的 easymotion：连按两次反斜杠后输入 w、b、e、j、k、l，或输入 f、F、s 加一个字符，可见的跳转目标上会出现小标签，输入标签即可跳到该处
• Vim 的自动缩进和缩进宽度（:set autoindent、shiftwidth、expandtab）
• 缩进宽度、制表符宽度、空格 / Tab 和 Vim 的 softtabstop 会保存到设置中
• 语言服务器的诊断、补全、信息显示、转到定义、引用和符号列表、参数信息、格式化、重命名和快速修复（默认关闭，只启动您在设置中选择的服务器）
• 缩进参考线、不可见字符、括号着色、光标动画、输入火花、打字机声音（默认均关闭）
• 在启动画面约 5 分钟无操作时显示的动画（默认开启，可在设置中关闭）

隐私
无需账号。不发送使用情况数据，应用本身不连接网络。Markdown 预览中的链接，只在您于小卡片中确认后交给默认的浏览器或邮件应用。设置和历史记录保存在您的设备上。

注意事项
• 系统要求：Windows 11（22H2 或更高版本，x64）。不支持 Windows 10。
• 界面支持日语、英语和简体中文。
• 支持 Vim 的替换命令（:s、:&、&、g&）及逐个确认的 c 标志，以及 :d、:y、:m、:t、:j、:sort 和带 d、s、m、t、j、>、< 的 :g、:v；尚不支持其他 :g 命令。
• 第一次切换到 Vim 编辑时，会询问 9 个在 Vim 和 Windows 中作用不同的按键按照哪一方（可在设置中更改）。
• Vim 的复制粘贴默认使用 Windows 剪贴板（未指定寄存器的 x、dd、c、yy 会改写它；可用 :set clipboard= 或在设置中关闭）。
• 使用语言服务器时，确认补全时可能会一并添加 import 行（可用 :set noautoimport 或在设置中关闭）。
• 项目全文搜索只搜索 UTF-8 文件（不搜索 Shift_JIS 等文件的内容）。
• 在 HTML 等文档中，Tab 有时会展开 Emmet 缩写，并会自动插入结束标签（均可在设置中关闭）。
• 基于 MIT 许可证的开源软件。
```

### 产品功能

```text
从启动到第一个画面约 50 毫秒，每次按键的显示不到 1 毫秒（在开发者的电脑上实测）
按 Ctrl+Shift+Space 在标准编辑和 Vim 编辑之间切换
与真正的 Vim 9.1 对照验证的 Vim 编辑：移动、操作符、文本对象、宏、寄存器、块选择
Markdown 预览（旁边的窗格或全屏），支持本地图片和可点击的复选框
标题栏中的标签页，下次启动时恢复标签页和窗口位置
按 Ctrl+P 查找标签页、书签、最近的文件和当前文件夹中的文件
可新建、重命名和移到回收站的文件资源管理器，以及可调整大小的两个分割窗格
125 种主题，跟随 Windows 的浅色或深色设置
26 种语言的语法高亮
支持 UTF-8、Shift_JIS 和 UTF-16，保留原有换行符；最大 1 GiB 的 UTF-8 文件在后台读取
使用与记事本相同的按键查找、替换、转到行和插入日期时间；从 F1 列表打印
支持日语输入法（IME）
每 30 秒自动备份
无需账号，不发送使用情况数据，应用本身不连接网络
按 Ctrl+Shift+F 搜索文件夹下的文件，并在预览窗格中显示所选项的内容
正文的右键菜单（剪切、复制、粘贴等），Vim 编辑中也可使用
Vim 的 easymotion：在可见的跳转目标上显示小标签，输入标签即可跳转
设置面板（Ctrl+,），切换立即生效，关闭时保存
补全（Ctrl+Space、Vim 的 INSERT 中的 Ctrl-n），以及语言服务器的转到定义、引用、格式化、重命名和快速修复
Markdown 的表格、alert 和代码块着色；链接先在小卡片中确认目标再打开
```

### 搜索词

```text
文本编辑器
Vim
Markdown
记事本
代码编辑器
轻量
Markdown 预览
```

### 此版本中的新增功能

首次提交（1.0.0）时留空（Microsoft 的说明）。1.5.0 的文字（1,500 字以内）：

```text
• 第一次切换到 Vim 模式时，会询问 9 个在 Vim 和 Windows 中作用不同的按键（Ctrl+X、V、A、Y、F、O、W、Tab 和输入法）按照哪一方。已在使用 Vim 模式的用户也会被询问一次。以后可在设置中更改。
• Emmet：在 HTML、XML、PHP、Vue、Svelte 中用 Tab 或 Ctrl+E（Vim 的 INSERT 中为 Ctrl+Y ,）展开缩写（默认开启，可用 :set noemmettab 只关闭 Tab）。F1 列表中还有「用 Emmet 包裹」。JSX、TSX 可在设置中打开。
• 自动插入结束标签：在 HTML、XML、PHP 中输入开始标签的 > 时会自动插入结束标签（默认开启）。
• 返回窗口时会发现被其他应用改写的文件。没有未保存的更改时不询问直接重新载入，有则在标题前显示 △（默认开启）。
• Windows 为深色模式且未选择配色时，默认颜色从茄子色（ubuntu-aubergine）改为 Alloy Core。可用 :colorscheme ubuntu-aubergine 或设置中的配色换回之前的颜色。
• 手写的自定义文件 .nibrc：写入 :set 和 :map 的行，每次启动时生效。用 F1 中的「打开自定义」打开时，会指出有误的行。
• Zen 模式：只在屏幕中央显示正文（从 F1 列表进入，按两次 Esc 返回）。
• 可拖动标签页调整顺序。新增「全部保存」。
• 可更改制表符宽度（设置中的「制表符宽度」）。
• 补全：输入不连续的字符也能找到候选，并显示种类和说明。
• 可从尚不存在的文件名开始编写（NeNeNib.exe new.txt 等）。
• 打字机声音（默认关闭）。
• Vim：用鼠标拖动选择、用 Ctrl+Z 撤销、显示未完成的按键，并支持 :sort、:wa、:reg、:r 和搜索偏移（/pat/e）等。
• Visual Basic 的语法高亮。设置面板中显示项目的说明。
• 修复：现在可以保存符号链接指向的文件。还修复了分割窗格的位置移动等问题。
```

---

## 3 言語に共通の欄

| 欄 | 入れる内容 | 根拠 |
| --- | --- | --- |
| 著作権と商標の情報 | `© 2026 Hideyuki Mori` | `LICENSE`（MIT） |
| サポートの連絡先 | `https://github.com/hideyukiMORI/nene-nib/issues` | PRIVACY.md の連絡先と同じ |
| Web サイト | `https://github.com/hideyukiMORI/nene-nib` | |
| プライバシーポリシーの URL | `https://github.com/hideyukiMORI/nene-nib/blob/main/PRIVACY.md` | `PRIVACY.md`（このリポジトリの直下） |
| 追加のライセンス条項 | 空欄（MIT は説明の末尾で触れる。md4c の表記は exe の配布物の `THIRD_PARTY_NOTICES.txt`） | ADR 0151 決定 11 |

## 数字の出典

[^speed]: 1.5.0 の文は 1.4.0 の数字のまま（#2599）。1.5.0 の出どころ: まとめ枝 68（PR #2601・製品のコードは公開元 `d8488479` と同じ）の有効な速さのゲート（2027-01-01 22:11 JST・8 本 0 regression・測定の間のビルドの process 0/21・`D:/NeNeNib/outputs/20270101/gate-int68-valid.log`）の中央値は、起動（最初の frame）46.987 ms・16 MiB を開く 53.943 ms・単打 0.526 ms。5 ms 刻みで実測より速く見せない側へ丸めると 約 50 ms と 約 55 ms で、掲載の数字は変えない（公開の記録 `docs/quality/release-1.5.0-2027-01-01.md`）。
    1.4.0 の文の起動 約 50 ms・1 打鍵 1 ms 未満・16 MiB を開く 約 55 ms は、まとめ枝 58 の有効な速さのゲート
    （2026-12-15・製品の木 `19d5e815`・Release の exe・5 試行・測る間のビルドの process は 23 回の標本で 0・8 本とも退行 0・
    記録 `D:/NeNeNib/outputs/20261215/gate/gate-int58-19d5e815-valid.log`・[日報 2026-12-15](../reports/2026-12-15.md)）の中央値
    （`startup-first-frame` 45.547 ms・`key-to-frame-single` 0.508 ms・`open-large-file-16mib` 53.520 ms）を、5 ms 刻みで
    実測より速く見せない側（切り上げ）へ丸めた値（#2297）。測った機械と道具は下の 1.3.0 までの値と同じ。ほかの機械では違う値になる。
    1.3.0 までの文（起動 約 40 ms・16 MiB を開く 約 50 ms）は、
    [docs/quality/speed-adoption-2026-10-18.md](../quality/speed-adoption-2026-10-18.md) の 5 試行の中央値
    （`startup-first-frame` 41.886 ms・`key-to-frame-single` 0.641 ms・`open-large-file-16mib` 49.789 ms）。
    測った機械は施主の PC（Intel Core i9-10850K・NVIDIA GeForce RTX 3090・表示の倍率 125%）、
    Release の exe（main `b3e6f01`）、道具は `eng/measure-speed.py`。速さのゲートはこの値を基準に退行を落とす（QLT-014）。
    ほかの機械では違う値になる。1.3.0 の照合（#2117・2026-12-02）: 有効なゲートの値は起動 41.9〜44.6 ms・単打 0.63 ms・palette-5000 1.12 ms・16 MiB を開く 48〜52 ms で、文の「約 40 ms」「1 ms 未満」「約 50 ms」と食い違わない（目標の起動 50 ms・単打 1 ms・16 MiB を開く 60 ms の内）。任意のベンチ（`list-single-key` `bracketcolors-single-key`）の値は掲載に使わない。申請する版の exe で値が大きく変わったら、この文を測り直した値に直す（1.1.0 のまとめ枝のゲートは、44 の起動と 16 MiB を開くの 2 本が上限を越えて同じ時間帯の main との A/B で機械の状態と示したほかは 8 本とも 0 regression・46 は起動 44.991 ms・16 MiB を開く 51.071 ms・47 は起動 45.726 ms・16 MiB を開く 52.242 ms・公開の記録 `release-1.1.0-2026-11-17.md`）。
