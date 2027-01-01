# Privacy Policy — NeNe Nib

Last updated: 2027-01-01 · Publisher: Hideyuki Mori

**NeNe Nib does not collect or transmit any personal information. The application itself makes no network
connections. Everything it saves stays on your device.**

日本語は[このページの後半](#プライバシーポリシー日本語)にあります。

## What the application does with data

| Data | What happens | Where it goes |
| --- | --- | --- |
| Your documents | The application reads the files you open and writes the files you save. Project-wide search (Ctrl+P with `!`) reads the files under the folder it searches, and the Ctrl+P preview pane reads the file of the chosen entry, only to show them on the screen. When saving, it first writes a temporary file next to the target (`<file>.nib-tmp-<process id>-<number>`) and then replaces the target. Only when you ask for it in the file explorer tree, it creates and renames files and folders and moves them to the Windows Recycle Bin. | The files and folders you choose. Nothing is sent anywhere. |
| Unsaved edits | Every 30 seconds, the text of tabs with unsaved changes is copied to a local folder so it can be offered back once if the application ends abnormally. The copy is deleted when the window closes with no unsaved changes left, or when you choose not to save them; otherwise it is kept for the next start. A document larger than 64 MiB is not copied. | `%LOCALAPPDATA%\NeNeNib\autosave\` on your device. |
| Settings | Theme, font, wrapping and other display choices (including the layout of the Ctrl+P preview pane), the explorer root folder, Vim `map` lines, options such as `autoindent` and, if you add them, language-server commands. | `%LOCALAPPDATA%\NeNeNib\settings.v9` on your device (version 1.4.0 used `settings.v8`, version 1.3.0 used `settings.v7`, version 1.2.0 used `settings.v6`, version 1.1.0 used `settings.v5` and version 1.0.0 used `settings.v4`; older files are read only when `settings.v9` is absent and are left as they are). |
| Tabs, history and bookmarks | The paths of the tabs open when the window closed (with caret and scroll positions), up to 100 recently closed files, up to 1024 bookmarked files and up to 1024 bookmarked folders. | `session.v2`, `history.v1`, `bookmarks.v1` and `folders.v1` in `%LOCALAPPDATA%\NeNeNib\`. |
| Window position | The position, size, DPI and maximized state of the last window closed, and whether to remember them. No file names. | `window.v1` in `%LOCALAPPDATA%\NeNeNib\`. |
| Your own snippets | Snippet files you put in the snippets folder yourself are read to offer them as completions. The application only creates the empty folder (with "Open Snippets Folder" in the operation list, F1) and does not write into the files. | `%LOCALAPPDATA%\NeNeNib\snippets\` on your device. |
| Your `.nibrc` | From version 1.5.0, if you put a hand-written customization file in your user folder, the application reads it at startup, when you save it inside the application, and when you open the settings panel or change a setting. When you change a setting that a line of the file sets, the application rewrites the value on that line; it does not add lines. It creates the file only when you save it yourself (for example after "Open Customization" in the operation list, F1). | `%USERPROFILE%\.nibrc`, or `%USERPROFILE%\.config\nib\nibrc` when the first does not exist, on your device. Nothing is sent anywhere. |
| Clipboard | The clipboard is read or written only when you copy, cut or paste (including Vim's `"+` and `"*` registers). In Vim mode, with `clipboard=unnamed` (on by default from version 1.4.0), yanking and deleting without a register (`y`, `d`, `x`, `c`) also write it and `p` reads it; `:set clipboard=` stops this. | Your clipboard, on your device. |
| Windows settings | The application reads the Windows light/dark setting, the Windows display language (to choose the language of its own screen text when the setting says to follow Windows) and the list of installed WSL distributions (to offer them as folders). At startup it asks Windows whether it is running as the Microsoft Store package (to leave out the Explorer registration, below). It does not change them. | Not stored. |
| Explorer registration | Only when you choose "Add to Windows Right-Click Menu" from the operation list (F1), the application adds itself to the File Explorer right-click menu under `HKEY_CURRENT_USER`. "Remove from Windows Right-Click Menu" removes it. Nothing is written at startup. This is the ZIP version only: in the Microsoft Store version, the entry does not appear in File Explorer (checked on a real machine with version 1.0.0; most likely because Windows keeps such a write inside the application's package), so from version 1.1.0 the Store version does not show these two operations in the list. | The Windows registry of your user account. |

The application has no accounts, no telemetry, no analytics, no advertising, no crash reporting, no automatic
update check of its own, and no third-party services.

## The files in `%LOCALAPPDATA%\NeNeNib`

These files contain only what is listed above: settings, file paths with positions, (for autosave) the text
of your unsaved tabs, and the snippet files you put there yourself. They stay on your device until you delete them; deleting the folder resets the application.
Your `.nibrc` is not in this folder: it stays in your user folder and keeps applying until you delete it.

If you install the application from the Microsoft Store, Windows may keep this folder inside the application's own
package storage instead, and removes it when you uninstall the application. If the folder already exists from the
portable version, Windows may let the application use it directly.

## Network

The application makes no network connections. It does not use any networking library: the libraries it may link
are fixed by an allow-list in the build (`eng/architecture.json`), and none of them provides networking. It does
not show web pages itself, and the Markdown preview shows only images it can read as files; `http` and `https`
images are not downloaded and are shown as their alt text (`[Image: alt]`) instead, and images on a
`\\server\share` path are refused.

Three things can still reach a network because you chose them, not because the application does:

- **Files on a network.** If you open or save a file on a network share (for example `\\server\share`) or print to a
  network printer, Windows accesses that location for you. The same applies to Markdown preview images on a drive
  letter mapped to a network share (for example `Z:\`): the preview reads them as it reads files on your device.
  Project-wide search and the Ctrl+P preview pane read files the same way when the folder or file you search or
  preview is on a network share. In a cloud folder (for example OneDrive), they do not read a file whose content
  is not on your device yet, so they do not make Windows download it.
- **Language servers (off by default).** If you turn on `lsp` and add a `lsp.<language>.command=` line in the
  settings, the application starts that program on your device and exchanges the text of your named documents with
  it through standard input and output. Untitled documents are not sent. What that program does is up to that
  program; the application does not start any server you have not configured. When the settings panel is opened,
  its language-server section looks for known servers on your device only, in the folders of `PATH` and a fixed
  set of places (the global npm folders, `.cargo\bin`, `go\bin`, `.dotnet\tools`, `LLVM\bin`, the LLVM inside
  Visual Studio and the PowerShell extension folders under `.vscode\extensions`, which are the folders named
  `ms-vscode.powershell-<version>`; no other extension folder is looked into); it reads file and folder names
  and npm `package.json` files there, skips network drives and `\\` paths, and makes no network connection.
- **Links in the Markdown preview.** When you click a link in the preview, the application first shows its real
  destination in a small card and does nothing until you confirm. If you confirm, an `http` / `https` link is handed
  to your default browser and a `mailto:` link to your default mail application; that application, not NeNe Nib,
  then connects to the destination. A link to a text file opens in a new tab inside the application. Other kinds of
  links are not opened.

If you install the application from the Microsoft Store, the Store itself — not this application — handles download,
installation and updates. That is covered by the
[Microsoft Privacy Statement](https://privacy.microsoft.com/privacystatement).

## Changes and contact

Changes to this policy are made in this file, and its history is public in the repository.
Questions: open an issue at <https://github.com/hideyukiMORI/nene-nib/issues>.

---

# プライバシーポリシー（日本語）

最終更新: 2027-01-01 · 発行者: Hideyuki Mori

**NeNe Nib は個人情報を収集・送信しません。アプリ自身はネットワークに接続しません。保存するものはすべてお使いの端末の中に
残ります。**

## アプリが扱うデータ

| データ | 何をするか | どこへ行くか |
| --- | --- | --- |
| 文書 | 開いたファイルを読み、保存したファイルを書きます。プロジェクトの全文検索（Ctrl+P の `!`）は探すフォルダの下のファイルを、Ctrl+P の面のプレビュー欄は選んだ候補のファイルを、画面に出すためだけに読みます。保存するときは、先に保存先の隣へ一時ファイル（`<ファイル>.nib-tmp-<プロセスの番号>-<番号>`）を書いてから置き換えます。エクスプローラーの木で操作したときだけ、ファイルとフォルダを作り、名前を変え、Windows のごみ箱へ送ります。 | 選んだファイルとフォルダ。どこにも送りません。 |
| 未保存の編集 | 30 秒ごとに、未保存の変更があるタブの本文を端末の中のフォルダへ写します。アプリが異常に終わったとき、次の起動で 1 回だけ戻すかを聞くためです。未保存の変更を残さずに窓を閉じたとき、または「保存しない」を選んだときに消します。それ以外の終わり方では次の起動のために残します。64 MiB を超える文書は写しません。 | 端末の `%LOCALAPPDATA%\NeNeNib\autosave\`。 |
| 設定 | テーマ・フォント・折り返しなどの表示の選択（Ctrl+P の一覧のプレビュー欄の置き方を含む）、エクスプローラーの起点のフォルダ、Vim の `map` の行と `autoindent` などの設定、書いた場合は言語サーバーの命令。 | 端末の `%LOCALAPPDATA%\NeNeNib\settings.v9`（1.4.0 は `settings.v8`、1.3.0 は `settings.v7`、1.2.0 は `settings.v6`、1.1.0 は `settings.v5`、1.0.0 は `settings.v4` を使っていました。古いファイルは `settings.v9` が無いときだけ読み、書き換えずに残します）。 |
| タブ・履歴・ブックマーク | 窓を閉じたときに開いていたタブのパス（キャレットとスクロールの位置つき）、閉じたファイル最大 100 件、ファイルのブックマーク最大 1024 件、フォルダのブックマーク最大 1024 件。 | `%LOCALAPPDATA%\NeNeNib\` の `session.v2`・`history.v1`・`bookmarks.v1`・`folders.v1`。 |
| 窓の位置 | 最後に閉じた窓の位置・大きさ・DPI・最大化と、それを覚えるかの選択。ファイル名は含まない。 | `%LOCALAPPDATA%\NeNeNib\` の `window.v1`。 |
| 自分のスニペット | 使う人がスニペットのフォルダに置いたファイルを、補完の候補に出すために読みます。アプリは空のフォルダを作るだけで（操作の一覧（F1）の「スニペットのフォルダを開く」）、ファイルには書きません。 | 端末の `%LOCALAPPDATA%\NeNeNib\snippets\`。 |
| 自分の `.nibrc` | 1.5.0 から、手で書いたカスタマイズのファイルをユーザーのフォルダに置くと、起動のとき、アプリの中でそのファイルを保存したとき、設定を開いたときと変えたときに読みます。ファイルの行で決めている設定を変えると、その行の値を書き直します（行は足しません）。ファイルを作るのは、使う人が保存したときだけです（操作の一覧（F1）の「カスタマイズを開く」から始めたときなど）。 | 端末の `%USERPROFILE%\.nibrc`。無ければ `%USERPROFILE%\.config\nib\nibrc`。どこにも送りません。 |
| クリップボード | コピー・切り取り・貼り付け（Vim の `"+` `"*` レジスタを含む）の操作をしたときだけ読み書きします。Vim のモードでは `clipboard=unnamed`（1.4.0 から既定でオン）のとき、レジスタを指定しないヤンクと削除（`y`・`d`・`x`・`c`）も書き、`p` が読みます。`:set clipboard=` で止められます。 | お使いの端末のクリップボード。 |
| Windows の設定 | Windows のライト／ダークの設定と、Windows の表示言語（設定が「Windows に合わせる」のとき画面の文の言語を決めるため）と、入っている WSL の一覧（フォルダとして選べるようにするため）を読みます。起動のときに、Microsoft Store 版のパッケージとして動いているかを Windows に問います（下のエクスプローラーへの登録の操作を出さないため）。変更はしません。 | 保存しません。 |
| エクスプローラーへの登録 | 操作の一覧（F1）から「Windows の右クリックに登録する」を選んだときだけ、`HKEY_CURRENT_USER` の下にエクスプローラーの右クリックの項目を書きます。「登録を外す」で消します。起動では書きません。これは ZIP 版だけの動きです。Microsoft Store 版では、エクスプローラーに項目が出ません（1.0.0 で実機で確かめました。Windows がこの書き込みをアプリ専用の場所に写すためと見ています）。そのため 1.1.0 から、Store 版では操作の一覧にこの 2 つの操作を出しません。 | お使いのユーザーのレジストリ。 |

アカウント、利用状況の送信、解析、広告、クラッシュ報告、アプリ独自の更新確認、第三者のサービスはありません。

## `%LOCALAPPDATA%\NeNeNib` のファイル

入るのは上の表のものだけです（設定、位置つきのファイルのパス、自動退避では未保存のタブの本文、自分で置いたスニペットのファイル）。削除するまで端末に残ります。
フォルダを消すとアプリは初期の状態に戻ります。
`.nibrc` はこのフォルダではなくユーザーのフォルダにあるので、消すまで残り、起動のたびに効きます。

Microsoft Store 版では、Windows がこのフォルダをアプリ専用の保存場所に置くことがあり、その場合はアンインストールすると消えます。
ZIP 版のフォルダがすでにあれば、Windows がそのフォルダをそのまま使わせることがあります。

## ネットワーク

アプリはネットワークに接続しません。通信用のライブラリを使っていません。結んでよいライブラリはビルドの許可表
（`eng/architecture.json`）で決まっていて、通信の機能を持つものはありません。アプリ自身は Web のページを表示せず、
Markdown プレビューが表示する画像はファイルとして読めるものだけです。`http`・`https` の画像は取りに行かず、`[画像: alt]` と表示します。
`\\server\share` の形のパスの画像は読みません。

次の 3 つは、使う人が選んだときにネットワークへ届くことがあります。アプリが自分で通信するのではありません。

- **ネットワーク上のファイル。** 共有フォルダ（例: `\\server\share`）のファイルを開く・保存する、ネットワークのプリンタへ印刷する、
  を選ぶと、Windows がその場所へアクセスします。共有フォルダを割り当てたドライブ（例: `Z:\`）の上の画像を Markdown プレビューに
  表示するときも同じで、プレビューは端末の中のファイルと同じように読みます。探すフォルダや見るファイルが共有フォルダの上にあるときの
  プロジェクトの全文検索と Ctrl+P の一覧のプレビュー欄も同じです。クラウドのフォルダ（例: OneDrive）では、中身がまだ端末に無いファイルは
  読まないので、Windows に取り寄せさせません。
- **言語サーバー（既定はオフ）。** 設定で `lsp` をオンにして `lsp.<言語>.command=` の行を書くと、アプリはその命令のプログラムを端末の中で起動し、
  名前のある文書の本文を標準入出力でやり取りします。無題の文書は送りません。そのプログラムが何をするかはそのプログラムしだいです。
  設定に書いていないサーバーをアプリが起動することはありません。設定を開いたとき、「言語サーバー」の節は、知っているサーバーを
  端末の中だけで探します。探すのは `PATH` のフォルダと決まった置き場（npm のグローバルの置き場・`.cargo\bin`・`go\bin`・
  `.dotnet\tools`・`LLVM\bin`・Visual Studio の中の LLVM・`.vscode\extensions` の下の PowerShell の拡張のフォルダ
  （名前が `ms-vscode.powershell-<版>` のフォルダ・ほかの拡張のフォルダの中は見ません））で、
  そこのファイルとフォルダの名前と npm の `package.json` を読むだけです。
  ネットワークのドライブと `\\` の場所は探さず、通信はしません。
- **Markdown プレビューのリンク。** プレビューのリンクをクリックすると、アプリはまず本当の宛先を小さな札で見せ、確かめるまで何もしません。
  確かめると、`http`・`https` のリンクは既定のブラウザに、`mailto:` のリンクは既定のメールのアプリに渡します。宛先へ接続するのは
  そのアプリで、NeNe Nib ではありません。テキストのファイルへのリンクはアプリの中の新しいタブで開きます。それ以外の種類のリンクは開きません。

Microsoft Store から入れた場合、ダウンロード・インストール・更新を行うのは Store であり、このアプリではありません。
その部分は [Microsoft のプライバシーに関する声明](https://privacy.microsoft.com/privacystatement)の対象です。

## 変更と連絡先

このポリシーの変更はこのファイルに対して行い、履歴はリポジトリで公開されます。
質問は <https://github.com/hideyukiMORI/nene-nib/issues> へ Issue としてお寄せください。
