# 最初の frame の前に走る仕事の洗い出し（#2368・D167 の段 D0・2026-12-18）

`.nibrc`（#2200・採用案 `docs/design/2026-12-17-nibrc.md` の §5）を入れる前に、起動から節目 `frame_presented` までに走る仕事を現物のコードで順に並べ、「最初の frame に要る / 動かせる / 無くせる」を決める材料にする文書。コードは変えていない。

- 照らした現物: まとめ枝 60 の先端 `187ac3b1`（`chore/2358-integration-60`）。行の番号はこの版の物。`src/` からの相対で書く（`LC` = `src/ui/win32/EditorWindowLifecycle.cpp`、`D2R` = `src/ui/win32/Direct2DRenderer.cpp`、`BTL` = `src/ui/win32/BodyTextLayouts.cpp`、`Main` = `src/app/Main.cpp`）。
- **この文書は時間を測っていない。** 下に出す ms はどれも既にある記録から引いた物で、出どころを付けた。記録に無い物は「測っていない」と書く。見込みの数字は作らない。
- 判定の語: **要る** = 最初の frame の画素か、窓を作る順に要る。**動かせる** = 最初の frame の後（か最初に使う時）へ移しても frame の中身が変わらない。**無くせる** = 同じ結果を別の仕事が既に出している。

## 1. 測った区間（既にある記録だけ）

節目の区間の中央値（ms）。`origin` はプロセスの生成から計測の受け手を結ぶまで（loader・CRT・静的 import の DLL・`CoInitializeEx`・引数・`eng/measure-speed.py:472`）。区間ごとの中央値なので、足しても起動全体の中央値にはならない。

| 区間（直前の節目から） | まとめ枝 59 の速さのゲート（2026-12-16 23:09） | 基準の採用（2026-10-18） |
| --- | --- | --- |
| origin | 12.0 | 10.2 |
| document_opened | 0.7 | 0.5 |
| window_created | 3.9 | 3.5 |
| backdrop_applied | 1.0 | 1.0 |
| window_shown | 18.0 | 17.2 |
| device_created（WARP・ADR 0132） | 1.7 | 1.2 |
| swap_chain_created | 2.1 | 1.7 |
| composition_bound | 0.8 | 0.7 |
| context_created | 1.0 | 0.9 |
| text_formats_created | 2.2 | 1.9 |
| frame_presented | 5.1 | 3.3 |

- 出どころ: 左は `D:/NeNeNib/outputs/20261216/gate/gate-int59-valid.log` の 15 行（exe `420684c4…`・有効な回）。右は `docs/quality/speed-adoption-2026-10-18.md` の 33 行。
- 16 MiB を開くベンチの `document_opened` は 15.1 ms（同じログの 16 行）。ほかの区間は起動とほぼ同じ。
- 速さのゲートの profile は道具 `eng/window_driver.py` の `start` が `settings.v8` を置く。なので「設定が無い時の 8 版の空振り」はこの数字に入っていない。
- 同じ exe でも起動は日により 39.4〜47.7 ms 動く（`D:/NeNeNib/evidence/speed-2301/README.md` の段 3）。組をまたいで絶対値を比べない。

読み取れる事:
1. いちばん大きいのは `window_shown`（`ShowWindow` の中・OS と DWM）。ここを縮めた試作は #895 の形だけで、D172 で入れないと決まった（§5）。
2. 次は `origin`。中身はほとんどが製品の外（loader）。どこまでが静的 import の DLL の分かは測っていない。
3. 合成ルートと controller の構築（`document_opened`）は全部合わせて 0.7 ms。ここの候補はどれも、この区間より大きくは効かない。

## 2. 洗い出し（実行の順）

### 2.1 `wWinMain` から計測の受け手まで（区間 `origin` の製品側）

| # | 仕事 | 場所 | 回数 | 触れる物 | 判定 | 根拠 |
| --- | --- | --- | --- | --- | --- | --- |
| A1 | 静的 import の DLL の読み込み | `CMakeLists.txt:634`・`:711`・`:349-358`（遅延は `:716-718`） | 1 | OS（loader）: kernel32・user32・ole32・shell32・advapi32・dwmapi・imm32・shcore | 一部を動かせる | d3d11・d2d1・dcomp・dxgi・DWrite・comdlg32・prntvpt・comctl32 は既に遅延（ADR 0130 ほか）。最初の frame の前に呼ぶのは user32・advapi32（配色の `RegGetValueW`）・shcore（`GetDpiForMonitor`）・dwmapi（窓の縁）・shell32（`CommandLineToArgvW`）・ole32（`CoInitializeEx`）。imm32 は IME の窓メッセージの時だけ（create の中で呼ばない） |
| A2 | `CoInitializeEx(STA)` | `Main:447` | 1 | COM | 動かせる | 理由はファイルの箱だけ（`Main:446` のコメント・ADR 0010 の決定 10）。D2D・DirectWrite・DirectComposition は COM の初期化を要らない。worker の WIC は自分の仕事の中で初期化する |
| A3 | 引数を取り出す `command_arguments` | `Main:116-133` | 1 | shell32 | 要る | 起動引数で開く文書が最初の frame に出る |
| A4 | `Win32TimingAdapter`・`bind_measure` | `Main:438-439`・`:253-261` | 1 | `--measure` の時だけ時計 | 要る（計測の器） | 製品の道では何もしない |

### 2.2 合成ルートの adapter の構築（区間 `document_opened` の前半）

`Main:376-413` の約 35 個の adapter のうち、構築で OS に触れるのは下だけ。ほかは参照を持つか、棚の `shared_ptr` を 1 つ作るだけ（`Win32WslDistributions` も鍵の名前を持つだけで、レジストリは `distributions()` を呼ぶ時に読む）。

| # | 仕事 | 場所 | 回数 | 触れる物 | 判定 | 根拠 |
| --- | --- | --- | --- | --- | --- | --- |
| B1 | 置き場の名前 `local_settings_paths` | `adapters/win32/LocalSettingsPath.cpp:14-50` | 10（設定・配色・一覧 2・履歴・2 つのブックマーク・窓の記録・自動退避・スニペット） | 環境変数（`GetEnvironmentVariableW` 2 回ずつ）・`FilePath::parse` 8 回ずつ | 無くせる | 同じ `%LOCALAPPDATA%` の答えを 10 回作り、毎回 8 版ぶんの名前を組む。ファイルには触れない。費用は測っていない（区間全体で 0.7 ms） |
| B2 | 一時ファイルの残骸の回収 `reclaim_temporaries_beside` | `Main:242-250` → `adapters/win32/TemporaryFiles.cpp:200-209`（`reclaim_matching` `:115-134`） | 1 | ファイル（`FindFirstFileExW` の名前の絞り・当たった物に `DeleteFileW`）・別プロセス（当たった物ごとに `OpenProcess`・`:111` → `ProcessInstances.cpp:44`） | 動かせる | 名前は pid と連番で重ならないので、保存の前に済んでいる必要は無い（ADR 0135）。残骸が無ければ 1 回の空の列挙。採用案 §5.3 の 1 |
| B3 | device の箱 `DeviceWarmup` | `ui/win32/DeviceWarmup.cpp:37-41` | 1 | event 2 つ | 要る | ADR 0131 / 0132 の受け渡し |
| B4 | worker を起こして device を作り始める `make_device_first` | `Main:288-297`・`:389` → `adapters/win32/Win32Worker.cpp:41-58` | 1 | スレッド | 要る | `post` の中でスレッドが起きる（`Win32Worker.cpp:56`）。以後は UI スレッドと並ぶ |
| B5 | （worker）WARP の device → event A | `DeviceWarmup.cpp:50-52` | 1 | D3D11（遅延の d3d11.dll） | 要る | 最初の frame は WARP で描く（ADR 0132） |
| B6 | （worker）本物の device → 失敗なら 2 つ目の WARP → `CreateDXGIFactory2` → event B | `DeviceWarmup.cpp:60-71` | 1 | D3D11・DXGI | 最初の frame には要らない（今も裏） | worker は 1 本の FIFO なので、**この後ろに頼んだ裏の仕事（木の読み・起動画面の一覧・64 MiB を超える文書の読み）はこれが終わるまで始まらない**（D157 の (2)）。最初の frame の画素には効かない |
| B7 | 配布の形 `current_distribution` | `adapters/win32/Win32Distribution.cpp:17-22` | 1 | OS（`GetCurrentPackageFullName`） | 要る | 安い 1 回の問い |
| B8 | 起動引数の絶対パス `initial_documents` | `Main:150-170` → `AbsolutePath.cpp:12-27` | 引数ごと | OS（`GetFullPathNameW`・ファイルには触れない） | 要る | |

### 2.3 `EditorController` の構築（区間 `document_opened` の後半・`application/EditorController.cpp:437-491`）

| # | 仕事 | 場所 | 回数 | 触れる物 | 判定 | 根拠 |
| --- | --- | --- | --- | --- | --- | --- |
| C1 | OS の明暗 `appearance_or_dark` | `:440` → `adapters/win32/Win32AppearanceAdapter.cpp:19` | 1 | レジストリ（`RegGetValueW` `AppsUseLightTheme`） | 要る | 最初の frame の配色 |
| C2 | 配色の読み `themes.read` | `:442` → `adapters/win32/Win32ThemeAdapter.cpp:146-158` | 1 ＋ 置いた `*.v1.theme` ごとに 1 読み | ファイル（`FindFirstFileW` の列挙・各ファイルの読み） | 要る（選んだ配色が自作なら） | 設定の `theme` を解くのに一覧が要る。フォルダが無ければ 1 回の空振り |
| C3 | 窓の位置の記録 `reread_window_memory` | `:446` → `EditorControllerWindow.cpp:26-34` → `Win32WindowPlacementAdapter.cpp:39` | 1 | ファイル（`window.v1`） | 要る | 窓を作る前に要る（ADR 0199） |
| C4 | 設定 `settings.read` | `:447` → `adapters/win32/Win32SettingsAdapter.cpp:63-94`（順は `:23` の `reading_order`） | v8 が在れば 1 読み、どれも無ければ 8 読み（v8 → v1 がみな not_found） | ファイル | 要る（無い時の 7 回は無くせる候補） | 見た目の値（字体・大きさ・配色・木）を含む。8 回の空振りは初めての起動と設定を一度も変えていない人だけ。費用は測っていない（ゲートの profile は v8 を持つので数字に出ない） |
| C5 | 表示言語 `ui_language.observe` | `:458-459` | 1 | OS（`GetUserDefaultUILanguage`） | 要る | 最初の frame の文 |
| C6 | 木 `sync_explorer` | `:461` → `EditorControllerExplorer.cpp:654-701`（読みの頼みは `:722-741`） | 1 | オフ: 無し。オン: worker へ `folders.list` を頼む | 幅は要る・中身は今も裏 | 頼んだ読みは B6 の後ろに並ぶ |
| C7 | ミニマップ `sync_minimap` | `:462` → `EditorControllerMinimap.cpp:63-70` | 1 | 無し | 要る（印 1 つ） | |
| C8 | 鍵の表 `refresh_key_map` | `:463` → `EditorControllerVim.cpp:914-917` → `core/KeyMap.cpp:395-417` | 1 | 無し（CPU・設定の `map.` の行の数に比例） | 動かせる | 描画は読まない。要るのは最初の鍵から。`.nibrc` の後にもう 1 回作る（§6） |
| C9 | 起動引数の文書を開く `apply(OpenDocument)` | `:467-471` → `EditorControllerDocuments.cpp:859-891` → `adapters/win32/Win32DocumentReader.cpp:93-121` | 引数ごと | ファイル（64 MiB 以下は UI スレッドで同期に読む・`Win32DocumentReader.hpp:24`） | 要る | 本文が最初の frame に出る。**同期の道は大きさを見るために `CreateFileW` で開き（`:107`）、閉じて（`:120`）、読む道で開き直す（`:121`）**。開くのは 2 回（§4 の候補 4 の (a)） |
| C10 | 前回のタブ `restore_session` | `:474-477` → `EditorControllerDocuments.cpp:361-416` → `Win32SessionAdapter.cpp:34-63` | 1 ＋ アクティブなタブの 1 読み | ファイル（`session.v2`、無ければ `session.v1`・アクティブな文書） | 要る | ほかのタブは `UnloadedDocument` のまま読まない（ADR 0059）。アクティブな文書が読めなければ隣を順に試す |
| C11 | 巨大な行の問い `ask_display` | `:480-481` → `EditorControllerDocuments.cpp:1633-1649` | 1 | 無し（CPU・本文の行の索引） | 要る | 問いの間は本文を描かない frame にする |
| C12 | 言語サーバー `reconcile_language_server` | `:484` → `EditorControllerLanguageServer.cpp:580-615` | 1 | オフ: 無し。オン: 子プロセスを起こし得る | オンの時は動かせる | 最初の frame は言語サーバーの答えを使わない。採用案 §5.3 の 9 |
| C13 | 配色の知らせ `with_command_message` | `:487-490` | 1 | 無し | 要る | |

### 2.4 窓を作って見せる（区間 `window_created`・`backdrop_applied`・`window_shown`・`LC:176-231`）

| # | 仕事 | 場所 | 回数 | 触れる物 | 判定 | 根拠 |
| --- | --- | --- | --- | --- | --- | --- |
| D1 | 窓の部品 `window_ports`（static 3 つ） | `Main:333-339` | 1 | `QueryPerformanceFrequency` だけ | 要る | |
| D2 | 窓の型の登録（カーソル・アイコン） | `LC:178`（`register_editor_class`） | 1 | user32・exe の資源 | 要る | |
| D3 | 画面の一覧と窓の当てはめ `window_fit` | `LC:187` → `ui/win32/WindowPlacementCalls.cpp:66` | 1 ＋ 画面ごと | OS（`EnumDisplayMonitors`・`GetMonitorInfoW`・`GetDpiForMonitor`） | 要る | 窓の位置（ADR 0199） |
| D4 | `CreateWindowExW` | `LC:188`（`create_editor_window`） | 1 | user32・DWM | 要る | 作る間のメッセージは `GWLP_USERDATA` がまだ無いので `DefWindowProcW` へ行く。落とした先の受け取りは `WS_EX_ACCEPTFILES` で、`RegisterDragDrop` は無い |
| D5 | DPI と操作の設定 3 つ（ホイール・ホバー・動き） | `LC:196-199` → `EditorWindowPointer.cpp:1015`・`:1032`・`EditorWindowCaretMotion.cpp:20` | 1 ＋ `SystemParametersInfoW` 3 回 | OS | DPI は要る・3 つは動かせる | 3 つは入力と動きの値で画素に効かない。費用は測っていない（区間 `window_created` 3.9 ms の一部） |
| D6 | 窓を置く `place_window` | `LC:200`・`:320` | 1 | user32（`SetWindowPos`） | 要る | 中で来る `WM_SIZE` は renderer がまだ無いので何もしない |
| D7 | 窓の縁 `apply_backdrop`（暗い縁・縁の色・角を丸めない） | `LC:204`・`:233-251` | `DwmSetWindowAttribute` 3 回 | DWM | 要る | 見せる前に掛けないと、縁の色と角が見えてから変わる（D86・#1488） |
| D8 | `ShowWindow` | `LC:209` | 1 | user32・DWM | 要る | 区間 `window_shown` 18.0 ms の中身。前へ出さない形（#895）は D172 で入れない |

### 2.5 描画の資源（区間 `device_created` 〜 `text_formats_created`・`LC:253-298` → `D2R:245`・`:270-303`）

| # | 仕事 | 場所 | 回数 | 触れる物 | 判定 | 根拠 |
| --- | --- | --- | --- | --- | --- | --- |
| E1 | 本物が届いているか `warmup_.ready` | `LC:288` → `DeviceWarmup.cpp:87` | 1 | event（待たない） | 要る | 届いていなければ子窓に WARP（ADR 0132）。実機ではほぼ毎回こちら |
| E2 | 子窓 `CoverWindow::create` | `LC:304` → `ui/win32/CoverWindow.cpp:27` | 1 | user32 | 要る | 本窓に WARP を結ばない（ADR 0132・CLAUDE.md §2） |
| E3 | WARP を受け取る `create_device` | `D2R:272`・`:306` → `DeviceWarmup.cpp:74`（`:28` で event A を待つ） | 1 | D3D11・DXGI | 要る | worker の B5 が済んでいなければ UI スレッドがここで待つ。節目 `device_created` |
| E4 | swap chain（合成用・2 枚・待てる印つき） | `D2R:278`・`:347` | 1 | DXGI | 要る | 仮の道では `CreateDXGIFactory2` もここで作る |
| E5 | DirectComposition の結び | `D2R:284`・`:386` | 1 | DComp | 要る | |
| E6 | D2D の factory・device・context・筆 1 本 | `D2R:290`・`:405` | 1 | D2D | 要る | |
| E7 | DirectWrite の factory | `D2R:507` | renderer ごとに 1 | DirectWrite | 要る | |
| E8 | 帯・ステータス・`:` の行の書式 6 つ | `D2R:515-533` | 6 | DirectWrite | 要る | 最初の frame の帯とステータスバー |
| E9 | 木の書式 2 つ・省略記号 | `D2R:552-566` | 2 ＋ 記号 | DirectWrite | 動かせる（木がオフの時） | 木は既定でオフ |
| E10 | Ctrl+P の一覧の当たりの書式 3 つ | `D2R:573-597` | 3 | DirectWrite | 動かせる | 面を開いた時だけ使う |
| E11 | 案内・Zen の書式 5 つ・省略記号 | `D2R:597-640` | 5 ＋ 記号 | DirectWrite | 一部が要る | 空の無題の文書の案内（起動画面）とステータスの案内は最初の frame に出得る。Zen の 1 行は Zen の時だけ |
| E12 | 本文の脇の書式（行番号・鍵・起動画面の題） | `D2R:644-680` | 3 | DirectWrite | 要る（行番号がオンの時・起動画面の時） | |
| E13 | プレビューの面の書式 4 つ | `src/ui/win32/Direct2DRendererPreview.cpp:16-37`（`D2R:667` から） | 4 | DirectWrite | 動かせる | 探して見る面のプレビューを開いた時だけ |
| E14 | タブの吹き出しの書式 | `Direct2DRendererTitleBar.cpp:48` | 1 | DirectWrite | 動かせる | 帯にマウスを載せた時だけ |
| E15 | 字体の名前を引く `family` | `D2R:430-443` | 書式の作りの中で約 8 回（`GetSystemFontCollection` ＋ `FindFamilyName`） | DirectWrite | 要る（回数は減らせる） | 同じ名前（`Segoe UI Variable Text` など）を何度も引く。系の字体の一覧は列挙しない |

`create_text_formats`（`D2R:487`）の中の `make_format` は 24 か所（grep で数えた・`Direct2DRendererMotionLabels.cpp:130` は動きの印の時だけで別）。そのうち E9・E10・E13・E14 の 10 か所と E11 の Zen の 1 か所は、普通の最初の frame に出ない面のための物。区間 `text_formats_created`（DirectWrite の factory を含めて 2.2 ms）が上限で、遅らせた分の費用は測っていない。

### 2.6 最初の frame（区間 `frame_presented`）

| # | 仕事 | 場所 | 回数 | 触れる物 | 判定 | 根拠 |
| --- | --- | --- | --- | --- | --- | --- |
| F1 | 帯の幅と本文の窓を controller へ | `LC:262-263`（`EditorWindowPointer.cpp:901`・`EditorWindow.cpp:168`） | 1 | 無し | 要る | |
| F2 | 本文の書式 `BodyTextLayouts::prepare`（2 つ目の DirectWrite の factory・本文の字体・字体の代わり `attach_fallback`・字の幅・主な字体の範囲 `PrimaryFontCoverage::of`） | `BTL:133-262`・`:282`・`PrimaryFontCoverage.cpp:128` | 書式の鍵が変わるたびに 1 | DirectWrite | 要る | 行の高さと字の幅が最初の frame に要る。S3 はここを worker で先に作ったが効かなかった（§5） |
| F3 | frame を作る `EditorController::frame` | `LC:743` → `application/EditorController.cpp:1524` | 1（見える行ごとに本文の text layout） | DirectWrite（行ごと） | 要る | 巨大な行の問いの間は本文の行を作らない。節目 `frame_built`（`LC:750`） |
| F4 | 描く（帯・本文・ステータスの枠・面）と `Present` | `LC:759` → `D2R:2824`・`:2668` | 1（タブごと・行ごと・ステータスの枠ごとに text layout） | D2D・DirectWrite・DXGI | 要る | 節目 `frame_drawn`（`D2R:2856`） |
| F5 | 節目 `frame_presented` | `LC:767` → `ui/win32/PresentedMilestones.cpp:7` | 1 | 無し | — | `Present` が返った所で刻む |
| F6 | 合図 `FirstFramePresented` | `LC:772` → `:784-793` → `application/EditorControllerStartScreen.cpp:174-178` | 1 | 無し | — | controller は印を立てるだけ。起動画面の一覧とスニペットの読みは意図の出口の `settle_start_screen`（同 `:312-333`）が worker へ頼む |

**最初の frame は `WM_PAINT` の中ではなく、`EditorWindow::create` の中（`LC:212` の `start_rendering` → `LC:266` の `draw_frame`）で描く。** メッセージのループ（`Main:367`）はまだ回っていない。

### 2.7 最初の frame の後（基準の外・「打てるまで」には効く）

D172 で「見えるまで」より「打てるまで」が大事と分かったので、ここも並べる。

| # | 仕事 | 場所 | 判定 | 根拠 |
| --- | --- | --- | --- | --- |
| G1 | 題名・失敗の箱・巨大な行の問い | `LC:218-226` | 要る | 箱はモーダルで、出ればその間に OS の列の窓メッセージを回す |
| G2 | タイマー 2 つ（自動退避・言語サーバー）・自動退避の問いの合図 | `LC:227-229`・`:520` | 要る（今の置き場で良い） | |
| G3 | 窓の合図を adapter に結ぶ | `Main:365-366` | 要る | |
| G4 | 本物の device を待ちながら回す `pump_messages` | `Main:214-237` | 要る | この間に来た鍵は WARP のまま処理される |
| G5 | **本物の device で renderer を作り直す** `adopt_device` | `LC:855-881` → `D2R:235` | 一部を無くせる | E4〜E15 を全部もう 1 回（DirectWrite の factory・24 の書式・字体の名前）。DirectWrite の書式は device に依らないのに、仮の renderer の物を捨てて作り直す |
| G6 | 同じ frame を描き直し、合成の確定を待って子窓を壊す | `LC:874`・`:883-898` | 要る | 節目 `device_adopted`（`LC:895`） |

## 3. 採用案 §5.3 の表との照らし合わせ

- 表の行の番号は 4 行ほどずれている（例: 配色の読みは今 `EditorController.cpp:442`、表は `:438`）。中身は同じ。
- 11（字体の一覧 `SystemFontFamilies`）: 構築では何もしない（構築子も持ち物も無い）。`DWriteCreateFactory` と一覧は `list()`（`SystemFontFamilies.cpp:58-80`）の中だけで、Ctrl+P の面の字体の一覧を作る時に呼ぶ。最初の frame の前には走らない。→ **候補にしない。**
- 12（窓の作成と最初の描画）: §2.4〜2.6 に列挙した。
- §5.1 の「この意図は `WM_PAINT` の処理の中で送られる」は今のコードと違う（§2.6 の太字）。「`.nibrc` を読み終えるまで鍵を取らない」という結論は変わらない（ループが回る前なので、もっと強く成り立つ）。採用案の文を直す（§7）。

## 4. 動かす候補（効き目の見込みの順）

順は「その仕事が入っている区間の測った長さ」と「区間の中で占める割合が読めるか」で付けた。どれも効く大きさは測っていない。測り方はどれも同じ形: 前と後の exe を `eng/measure-speed.py --pair`（A B B A・3 巡・5 回）で交互に測り、3 巡とも同じ向きで、かつ同じ exe どうしの差（起動 0.39 ms・16 MiB 0.43 ms・`D:/NeNeNib/evidence/speed-2301/README.md` 段 1）の 2 倍を超える物だけを「効いた」と書く。基準値と許容は動かさない（QLT-014）。

### 候補 1: 普通の最初の frame に出ない面の書式を、最初に使う時に作る

- 動かす先: E9（木がオフの時）・E10・E13・E14・E11 の Zen の 1 行を、面を最初に描く時に作る。仮の renderer と本物の両方で減る。
- 区間: `text_formats_created` 2.2 ms（factory と 24 の書式の全部）の一部。最初の frame の後の G5 でも同じだけ減る。
- 壊れ得る事: 書式を作れない失敗が、起動ではなく面を開いた時に出る（今は `RenderFailure` で起動を止める・`LC:256-258`）。面を開いた時の失敗をどの道に流すかを決める要る。`set_font`・`set_language`・`set_dpi`（`D2R:697`・`:2900`）が書式を全部作り直す道と、ステータスの枠を書式より先に消す決まり（ADR 0070・`D2R:693`）を崩さない。面ごとの初回の描画が少し遅くなる（測っていない）。
- 測り方: `--pair` の `startup-first-frame`・`startup-window-shown`・`open-large-file-16mib` と、`--record` の区間 `text_formats_created`。面を初めて開く費用は今のベンチに無い（Ctrl+P の面のベンチで代わりに見るかは段 D1 で決める）。
- 大きさ: 中（ui/win32 の 1 PR・窓の試験に「書式の無い面を開く」の行を足す）。

### 候補 2: 仮の renderer の DirectWrite の物を、本物の renderer に渡す

- 動かす先: G5 で、DirectWrite の factory と書式（device に依らない物）を作り直さずに引き継ぐ。最初の frame には効かない。効くのは `device_adopted` までと、その間の最初の鍵。
- 区間: 最初の frame の後。G5 の書式の分は、仮の側の `text_formats_created`（2.2 ms）と同じ仕事の 2 回目と読めるが、本物の側の区間は測っていない（`device_adopted` の区間はベンチの内訳に無い）。
- 壊れ得る事: DPI と表示言語が仮と本物の間で変わった時（窓を別の画面へ動かした時）に古い書式を持ち越す。渡す物と作り直す物の境を ADR 0132 の追補に書く要る。ステータスの枠の保持（ADR 0070）は renderer ごとに空から始まる今の形を保つ。
- 測り方: 今のベンチは「打てるまで」を測らない。#2301 の段 4 の数え（`D:/NeNeNib/evidence/speed-2301/foreground-count-vanish-895b.py` の形・手前に来るまでの ms）と、`--measure` の JSON の `device_adopted` を前後で比べる道具が要る（段 D1 で作る）。
- 大きさ: 中（ui/win32 の 1 PR ＋ ADR 0132 の追補）。

### 候補 3: 最初の frame の前に使わない静的 import と `CoInitializeEx` を後ろへ

- 動かす先: imm32 を遅延の読み込みへ（IME の窓メッセージの時だけ使う）。`CoInitializeEx` を最初のファイルの箱・印刷の箱の前へ（ole32 の読み込みもその時になるかは、ほかの ole32 の静的な参照を数えてから決める）。shell32 は `CommandLineToArgvW` が最初に要るので、遅延にしても費用が前へ動くだけ（引数を自分で分けるのは ARC-001 の 1 本の道を作り直すことになり、勧めない）。
- 区間: `origin` 12.0 ms の一部。どれだけが DLL の読み込みかは測っていない。席 S の「shell32 の静的 import で 1〜2.5 ms」は見立てで、測った記録は無い（`D:/NeNeNib/outputs/20261216/notes.md`）。
- 壊れ得る事: 遅延の読み込みに失敗した時の扱い（例外の SEH・2026-10-10 の IO6 の見送りの理由・ADR 0130 の時に決めた形に合わせる）。UI スレッドで COM を要る物（`IFileOpenDialog`・`TaskDialogIndirect`・`SHCreateItemFromParsingName`。OLE の落とし込みは使っていない）の前で必ず初期化する 1 か所を決める要る。ADR 0010 の決定 10 の追補。
- 測り方: `--pair` の `startup-first-frame`・`startup-window-shown` と区間 `origin`。先に、何も変えない exe の `origin` の揺れを同じ組で見る。
- 大きさ: 小〜中（CMake の 1 行と合成ルート・ADR の追補）。

### 候補 4: 起動の読みの重なりを減らす（どれも区間 `document_opened` 0.7 ms の中）

- (a) 64 MiB 以下の文書を 2 回開く所（C9・`Win32DocumentReader.cpp:107`・`:120-121`）を、開いたハンドルのまま読む。起動引数と前回のタブのアクティブな文書で 1 回ずつ。16 MiB のベンチの `document_opened`（15.1 ms）に入っている。
- (b) 設定が無い時の 8 回の空振り（C4）を、置き場の一覧 1 回で済ませる。速さのゲートの profile には現れないので、測るなら設定の無い profile（`bare_profile`）の起動のベンチで。
- (c) 置き場の名前を 10 回作る所（B1）を 1 回にする。
- (d) 一時ファイルの回収（B2）を最初の frame の後の worker の仕事へ。採用案 §5.3 の 1。
- 壊れ得る事: (a) は印（ADR 0202 の決定 1）と中身を同じハンドルから読む形になり、今の「印が古い側へ外れる」安全な向きが変わる。読みの上限・`FILE_TYPE_DISK` 以外の扱いを同期の道と揃える要る。(b) は `reading_order` の 1 か所の決まり（ADR 0114）と、lock・bytes の照合の順を崩さない。(d) は worker の FIFO で B6 の後ろに並ぶ。
- 測り方: (a) は `--pair` の `open-large-file-16mib`。(b)〜(d) は区間全体が 0.7 ms なので、`--pair` で差が揺れの 2 倍を超える見込みは小さい（見込みの数字は作らない）。超えなければ「効いたと言えない」と書いて、作りの整理として入れるかを別に決める。
- 大きさ: (a) 小〜中・(b) (c) (d) 小。

### 最初の frame には効かないが並べておく物

- worker の順（B6・D157 の (2)）: 本物の device の生成の後ろに、木の読み・起動画面の一覧・スニペット・64 MiB を超える文書の読みが並ぶ。最初の frame の画素には効かず、「一覧が出るまで」に効く。S1（本物の device を最初の frame の後へ）は最初の frame に効かなかった（§5）が、一覧が出るまでの時間は測っていない。
- D5 の `SystemParametersInfoW` 3 回と G2 のタイマー: 動かせるが、区間 `window_created` 3.9 ms の中の小さな一部で、測る値打ちが読めない。候補にしない。
- C12（言語サーバーがオンの時の子の起動）: オンの人だけ。`lsp-` のベンチの基準（D60）で別に見る。

## 5. 採らない物（理由つき）

| 物 | 理由 | 出どころ |
| --- | --- | --- |
| S1: 本物の device の生成を最初の frame の後へ | `--pair` で最初の画面 +0.926 ms（3 巡の向きが割れる）・窓が見える +2.506（割れる）。効いたと言えない | `D:/NeNeNib/evidence/speed-2301/README.md` 段 3 |
| S3: 文字の部品（DirectWrite）を worker で先読み | 最初の画面 −0.355（割れる）・窓 +0.627（割れる）。効いたと言えない。F2 を前へ動かす形はこれで試した | 同上 |
| S2（#895）: 前へ出さずに見せる `SW_SHOWNOACTIVATE` | 見えるまでは 26.869 → 18.206 ms だが、打てるまでが 29 → 42 ms と遅い。D172 で入れない | 同 段 4・SPECIFICATION の D172 |
| 字体の一覧 `SystemFontFamilies` を動かす | 最初の frame の前に走っていない（§3） | 現物 |
| 起動引数の文書を `ShowWindow` の後へ（2026-10-10 の IO7） | 仕事の総量を減らさず、最初の画面・失敗の箱・節目の意味を変える | `docs/design/2026-10-10-speed-candidate-disposition.md` |
| 読みと device の並列（IO8） | worker 1 本の頼み・完了・取消・復元・最初の frame の別の設計が要る。device は既に worker で並んでいる（ADR 0131） | 同上 |
| 窓の縁（D7）を見せた後へ | 縁の色と角が見えてから変わる。Mica の点の件（D86・#1488）と同じ所を触る | CLAUDE.md §2・ADR 0013 |

## 6. `.nibrc` を最初の frame の後・最初の鍵の前に読む時に 2 回作る物

D167 と採用案 §5.1 の形（`FirstFramePresented` の中で同期に 1 回読み、値が違えば `adopt_settings`（`EditorController.cpp:549-559`）の 1 本を通す）にすると、次が 2 回になる。

| 物 | 1 回目 | 2 回目 | 2 回目が起きる条件 |
| --- | --- | --- | --- |
| 鍵の表 `key_map_` | 構築 `EditorController.cpp:463` | `adopt_settings` の `:557` | `adopt_settings` を通れば毎回（値に依らない） |
| 木の状態と読みの頼み | 構築 `:461`（オンなら worker へ `folders.list`） | `adopt_settings` の `:555` | `.nibrc` が木のオンオフかルートを変えた時。1 回目の読みは捨てられ、B6 の後ろにもう 1 本並ぶ |
| ミニマップの印 | `:462` | `:556` | 安い |
| renderer の書式（E7〜E15）と本文の書式（F2） | 最初の frame の前 | 字体・大きさ・言語が変われば `set_font` / `set_language` で全部作り直す（`D2R:697`） | `.nibrc` が字体・大きさ・表示言語を変えた時。描き直しの 1 回は D167 で受け入れ済み |
| 画面の決め直し `follow_after_settings` | — | `:558` | 行の高さに効く値が変わった時（`core::affects_line_height`） |
| 言語サーバー | 構築 `:484` で起こし得る | `.nibrc` が `lsp` を変えれば止めて起こし直す | `:set` で `lsp` を変えられる場合だけ（`.nibrc` で許す命令の表は採用案 §1.2） |
| 配色の一覧・設定の読み | 構築 `:442`・`:447` | 読み直さない（`.nibrc` は値を上から重ねるだけ） | — |

1 回にする形の案（どれも段 2 の `.nibrc` の実装と同じ PR か、その直前の PR で）:

1. **鍵の表は最初の鍵で作る。** 構築の `:463` をやめ、鍵の入口（`deliver_vim_key` などの手前・1 か所）で「表がまだ無ければ作る」。`adopt_settings` の `:557` は「表を捨てる」に変える。最初の鍵は必ず `.nibrc` の後に来る（§2.6）ので、作るのは 1 回。`map` の一覧の表示（`:map`）も同じ入口を通す。
2. **木の読みの頼みは最初の frame の合図の後へ。** 構築では木の状態（幅・ルート）だけを作り、`folders.list` は `settle_start_screen` と同じ意図の出口で頼む。`.nibrc` がルートを変えても読みは 1 回。最初の frame の木は今も中身が空なので見た目は変わらない（木がオンの人だけ・worker の順は B6 の後ろで今と同じ）。
3. **言語サーバーを合わせるのを最初の frame の合図の後へ。** C12 を `FirstFramePresented` の `.nibrc` の後に動かす。オフの人には何も変わらない。
4. **書式は今のまま。** 見た目の値が違う時だけ 1 回作り直すのは D167 の決めどおり。候補 1 が入れば作り直す量も減る。`.nibrc` を最初の frame の前に読んで 1 回にする形は D167 と違うので採らない。

## 7. 見つけた事（直す要る物）

1. **採用案 `docs/design/2026-12-17-nibrc.md` §5.1 の前提が今のコードと違う。** `FirstFramePresented` は `WM_PAINT` ではなく `EditorWindow::create` の中（`LC:212` → `:266` → `:772` → `:792`）で送られ、ループは回っていない。結論は保つが、文を直す。§5.3 の行の番号も今の版に合わせる。ADR 0206 の下書きに同じ文があれば同じく。
2. 同じ所の端: 最初の `draw_frame` が `frame_wait` で飛ばされた時（`application/RenderStep.cpp:16-26`・`LC:267`）は、`FirstFramePresented` がループの中の後の描画まで遅れる。その間に `drain_messages`（`Main:173-186`）が鍵を先に処理し得るので、鍵が `.nibrc` の前に流れる道がある（`WM_PAINT` は鍵より後に取られる）。段 2 で「最初の frame の前に来た鍵を `.nibrc` の後に回す」か「この道では `.nibrc` を先に読む」かを決め、窓の試験を 1 行足す。製品の今の振る舞いの不具合ではない（`.nibrc` がまだ無い）。

## 8. 確かめていない事

- §1 の区間のうち、§2 の各行が占める割合（測っていない）。
- `origin` の中の DLL の読み込みの割合。
- `device_adopted` までの区間と、最初の鍵が処理されるまでの時間（今のベンチに無い）。
- 候補 1 の面を初めて開く時の費用。
- `load_theme` の中・`Win32FileAdapter::read` の中・`asks_grid` の費用（読んだが測っていない）。
- worker の B6（本物の device）の今の機械での長さ。2026-09 の記録（`docs/quality/speed-reference.md:71`・NVIDIA で 159.6 ms）は ADR 0131 より前で、今の値は測っていない。
