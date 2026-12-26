# タイプライターの音（#2249）— 採用案と ADR の下書き

> 実装の記録: 段 S1（#2480・2026-12-25）で判断・port・`features=` の名前・替え玉の試験を入れた。設計席の決め（同時の 4 音は「打鍵と消し 3＋改行 1」・設定の行は「編集」の節で段 S2 で出す・種類を選んだ時に 1 回鳴らす）は §1.5・§3.1 のとおり。段 S1 で案と変えた所は [ADR 0211](../adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) の「段 S1 の実装」。§8 の問いは施主の答え待ち。

> **変えた決め（2026-12-26・#2515・D190）**: 音は AudioStock の素材をやめ、Python の波形合成で自作した `dry2` の 3 種類 18 本にした。音と作るスクリプトは MIT で公開リポジトリに置き、いつも exe に埋める。§0 の 3・§2（private の置き場・`NENENIB_SOUND_DIR`・音の拡張子を拒む検査・梱包の断り）・§3.3（音の入っていないビルド）・§4.3 の S3 と S4・§5.1 の 5 と 6・§5.2 の「道具」の行・§5.3 の「自分でビルドした物には入っていない」・§8 は、この決めで古くなった。今の形は [ADR 0211](../adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) の決定 7 と「段 S3 の実装」。§4.2 の形・長さ・頂点の条件は今も使う。

> **変えた決め（2026-12-26・#2515・D191）**: 押しっぱなしの間も、打鍵と消しの音を 50 ms 以上の間を空けて鳴らす（改行は最初の 1 回だけ）。下の「押しっぱなし」の「繰り返しなら合図を作らない」は古い。今の形は [ADR 0211](../adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) の「押しっぱなしの間引き」。

> **素材の決めは変わった（D190・2026-12-26）**: AudioStock は使わず、サナ（Codex）が Python の波形合成で作る。§2 の「private の置き場」、§2.3 の素材の記録の欄、§8 の 1 と 3 は、AudioStock を前提に書いた物で、段 S3 の前に書き直す。§4.2 の音の条件はそのまま使う。

- 状態: 下書き（2026-12-25・設計の下書きの席）。ビルド・試験・実機の測りはしていない。
- 基準: main `26bd25b7`。行番号はこの commit のもの。
- 決まっている事（変えない）: D164・D170 の (6)（`SPECIFICATION.md:182` `:188`）と案 `D:/NeNeNib/outputs/20261211/design/2026-12-11-vim-first-on-showcmd-sound.md` の 3-1〜3-10。
- 印: **[確]** = 現物か公式の文書で確かめた。**[未]** = 確かめていない（どの段で確かめるかを書く）。印の無い「〜とする」はこの案の決め。

## 0. 勧める形（要約）

1. 音は **XAudio2 2.9**。`src/adapters/win32` の adapter 1 つが持つ。準備（DLL の読み込み・engine と voice の生成）は `Win32Worker` の仕事、鳴らす呼び出しは UI スレッド。XAudio2 が中で持つ音のスレッドは「OS の部品のスレッド」として ADR で名指しし、callback は登録しない。
2. 鳴らすかは application が決め、**鳴らすのは frame を出した後**。`key-to-frame` の区間に音の呼び出しを入れない。
3. 音のファイルは private の置き場だけに置く。public には SHA-256 とライセンスの記録の表だけを置く。ビルドに置き場を渡さなければ音なしで通る。
4. 種類の選択は **`features=` の名前だけで足りる**。`settings.v9` に鍵を足さない（D185 のまま）。
5. 段は S0（測り）→ S1（判断と設定・替え玉）→ S2（XAudio2・合成した試験の波形）→ S3（取り込みの道具）→ S4（素材と公開）。S0〜S3 は素材なしで進む。

---

## 1. 音を出す道

### 1.1 比べ

| 道 | 重ねる | 自分で書く量 | 機器の差し替え | 判定 |
|---|---|---|---|---|
| **XAudio2 2.9** | source voice を並べるだけ | 小 | 既定の機器（`szDeviceId` = NULL）なら OS が移す **[確]** [S1][S2] | **採る** |
| `PlaySound`（`SND_ASYNC \| SND_MEMORY`） | できない。`SND_NOSTOP` なしは同じ process の前の音を止め、付けると新しい音が鳴らない **[確]** [S3] | 最小 | OS 任せ **[未]** | 落とす。D170 の「重ねる」を満たせない |
| WASAPI（共有） | 自分で混ぜる | 大。公式の例は、バッファを埋め続けるループと待ち **[確]** [S4] | `ActivateAudioInterfaceAsync` などの手当てが要る **[確]** [S5] | 落とす。自前の音のスレッドが要り、ADR 0004 の約束を正面から破る |
| `waveOut` / AudioGraph | 調べていない **[未]** | — | — | XAudio2 で足りるので候補に残さない |

XAudio2 の悪い点:

- engine ごとに自分の処理スレッドを持つ **[確]** [S6]。
- 遅れは最短にならない。Windows 10 以降も、既定では全アプリが 10 ms のバッファを使う **[確]** [S7]。XAudio2 を通した「打鍵 → 耳」の合計は **[未]**（S0 で測る）。
- voice は `Release` を持たない **[確]** [S8]。`ComPtr` で持てないので、`DestroyVoice` を呼ぶ所有の型を 1 つ書く。

### 1.2 スレッド 1 本の約束との関係

- ADR 0004 が禁じるのは、Nib が 2 本目のスレッドと共有の可変状態を持つ事。XAudio2 の処理スレッドは OS の DLL の中で作られ、Nib のコードはその上で走らない。
- その境を守る決めは 3 つ。
  1. `IXAudio2EngineCallback` と `IXAudio2VoiceCallback` を**登録しない**。callback は音のスレッドで走る **[確]** [S9] ので、登録した時点で Nib のコードが 2 本目のスレッドに乗る。
  2. 音のスレッドに渡すのは、engine が生きている間は変えない PCM のバイト列だけ。
  3. engine は 1 個だけ。processor は `XAUDIO2_DEFAULT_PROCESSOR`（複数を指すとその数だけスレッドができる **[確]** [S10]）。
- **強制の穴**: `eng/symbols.py` は静的ライブラリの未定義シンボルを見る道具で、CI が必須にするのは core と application だけ（`.github/workflows/check.yml` の「Linker symbols」）。XAudio2 の中のスレッドは見えない。守れるのは「core / application が XAudio2 に触れない」までで、callback を登録しない事はレビュー事項。ADR に「不能」と書く。字句の検査（`RegisterForCallbacks` と `IXAudio2VoiceCallback` を `src/` で拒む）を足すかは任意で、勧めるのは足す（CNF の表に 1 行）。

### 1.3 オフのとき 0 にする形

- **import も遅延読み込みも要らない [確]**: 手元の SDK 10.0.26100.0 の `um/xaudio2.h:1269-1312` では、デスクトップ向けで `NTDDI_VERSION >= NTDDI_WIN10_RS5` のとき `XAudio2Create` が inline で、最初の呼び出しで `LoadLibraryEx("xaudio2_9.dll", LOAD_LIBRARY_SEARCH_SYSTEM32)` をする。リポジトリは `NTDDI_VERSION` を設定していない（`eng/targets.cmake` と `CMakeLists.txt` に該当なし）ので、SDK の既定の新しい値でこの形になる見込み **[未・S0 で `llvm-readobj --coff-imports` に xaudio2 が出ない事を見る]**。
  - `/DELAYLOAD`・`xaudio2.lib`・`architecture.json` の `platformLibraries` は変えない。梱包の import の照合（`eng/package-release.py` の `validate_pe`）も動かない見込み。
  - ADR 0130 が却下した「`LoadLibrary` を自分で書く」には当たらない（SDK の決めた入口を呼ぶだけ）。ADR に 1 行書く。
- オフの間は、adapter の構築は空・worker に仕事を載せない・音の resource を探さない。
- **打鍵の道の分岐**: 文字の入口は今も `caret_sparks` の真偽を 1 つ読んでいる（`EditorControllerEditing.cpp:810`・Vim は `EditorControllerVim.cpp:667`）。これを「打鍵を見張るか」（粒か音のどちらかがオン）の 1 つの真偽 `typing_watched_` に**置き換える**ので、分岐は増えない。値は設定を状態に写す所（`EditorController.cpp:458` と `:556` の `with_settings`）で作る。
  - `feature_enabled` は名前の列を文字列で比べる（`src/core/FeatureCosts.cpp` の `listed`）。打鍵ごとには呼ばない。
- **正直に**: Enter（`NewLine`）・Backspace / Delete（`DeleteText`）・変換中（`ComposeText`）には今その真偽の読みが無い。それぞれ 1 つ増える。frame の後の「鳴らす物があるか」も 1 つ増える（`key-to-frame` の区間の外）。#2249 の「分岐を足さない」は文字の打鍵について満たし、この 4 か所は PR に書いて A/B で「悪化なし」を示す。

### 1.4 準備と初めの 1 打

- 準備を頼むのは次の 2 つの時だけ。
  - 起動でオンなら、最初の frame の合図 `FirstFramePresented`（`EditorControllerStartScreen.cpp:174`）の後。
  - 使う人がオンにした時、または種類を変えた時。
- 仕事の中身: resource から PCM を読む → `CoIncrementMTAUsage` → `XAudio2Create` → `CreateMasteringVoice` → source voice 4 本。
  - `CoInitializeEx` / `CoUninitialize` の組は使わない。画像の復号は COM の物を全部放してから `CoUninitialize` する形（`ImageDecode.cpp:203-221`）だが、音は engine が仕事の後も生きる。`CoIncrementMTAUsage` は MTA のスレッドが 0 本でも MTA を保ち、別のスレッドで戻してよい **[確]** [S11]。同じ worker のほかの仕事は STA で初期化する（`RevealCall.cpp:61` など）ので、worker のスレッドに MTA を残さない事が要る。`CoIncrementMTAUsage` の後にその STA の初期化が今までどおり通るかは **[未・S0]**。
- **準備が済むまでの打鍵は鳴らさず捨てる**。ためて後で鳴らさない。worker が長い仕事（全文検索など）をしている間も同じ。
- だから「初めて鳴る 1 打」が engine の生成を待つ事は無い。悪い点は、オンにした直後の数打が無音になり得る事。生成に掛かる時間は **[未・S0]**。

### 1.5 鳴らす時と重なり

- 流れ: 打鍵 → application が合図の種類を 1 つ覚える → 意図の出口 → `WM_PAINT` → `EditorWindow::present`（`EditorWindowLifecycle.cpp:823`）が描けた → ui が `controller_.play_typing_sounds()` を呼ぶ → port。
  - ui が決めるのは時だけで、何を鳴らすかは知らない（`hold_zen_escape` と同じ、意図でない小さな口）。
  - 悪い点: 音は描画の分だけ遅れる。frame の待ちに当たると、その分も遅れる。
- 1 枚の frame に畳まれた打鍵は、種類ごとに 1 回だけ鳴らす（同じ音が重なって大きくなるのを防ぐ）。描けなかった frame の合図は次の frame まで残す。
- **voice は 4 本を「打鍵と消しに 3・改行に 1」に分ける**。
  - 理由: 4 本を 1 つの組で回すと、ベル（約 1 秒）が Enter の後の 4 打目で切られる。改行に専用の 1 本を置けばベルは次の Enter まで鳴り切る。同時に最大 4 つ・古いのから止める、という決めは守れる。
  - 悪い点: 打鍵だけの重なりは 3 つまで。1 音 150 ms なら毎秒 20 打まで切れない（計算値）。
- 止め方は `Stop` → `FlushSourceBuffers` → `SubmitSourceBuffer` → `Start`。voice は作り直さない（`DestroyVoice` は音のスレッドを待ち、数 ms 掛かり得る **[確]** [S12]）。途中で切ると「プツッ」と鳴り得る（`FlushSourceBuffers` の注意 **[確]** [S13]）ので、耳で見るのは S4。
- 同じ音の続き過ぎは、打鍵の音を 4 つ用意し `core::mixed32`（`src/core/IntegerHash.hpp`）に打鍵の通し番号を通して選ぶ。直前と同じなら次の番号にずらす。乱数は使わない（ARC-007）。
- `SubmitSourceBuffer` と `Start` を UI スレッドから呼ぶ費用は **[未・S0]**。目安は 1 打 0.1 ms 以下（この案の決め）。

### 1.6 休む（電池とスリープ）

- engine を動かしたままにすると、無音でも音の流れが開いたままになる。そのせいで PC が自動でスリープしない、という報告は多い（`powercfg /requests` の「audio stream is currently in use」）。XAudio2 の無音の engine で起きるかは **[未・S0]**。
- 案: 30 秒ごとの `AutosaveTick`（`EditorControllerAutosave.cpp:121`）で、前の合図から 1 度も鳴らしていなければ `StopEngine`。次に鳴らす時に `StartEngine`。SDK の header は StopEngine を「処理スレッドを止めて壊す」、StartEngine を「作って始める」と書く **[確]**（`xaudio2.h:519-528`）。つまり休んでいる間は音のスレッドが無い。
- `StopEngine` は worker の仕事、`StartEngine` は UI スレッド。S0 で `StartEngine` が 2 ms を超えたら、これも worker へ移し、休んだ後の最初の 1 打は鳴らさない。
- `XAUDIO2_STOP_ENGINE_WHEN_IDLE` は使わない。止まる条件が「Start 中の source voice が無い」（`xaudio2.h:140`）で、鳴り終わった voice を `Stop` する手が別に要る。

### 1.7 失敗

| 場面 | 振る舞い |
|---|---|
| 音の機器が無い | `CreateMasteringVoice` が `ERROR_NOT_FOUND` を返す **[確]** [S1]。無音のまま続ける |
| 途中で抜かれた | NULL で開いた機器は OS が別の機器へ移し、`OnCriticalError` も出ない **[確]** [S2]。移る先が 1 つも無い時は **[未・S0]** |
| 共有で開けない（別のアプリの排他など） | 生成の失敗として扱う。返る値は **[未]** |
| 鳴らす呼び出しが失敗 | その engine を捨てる仕事を worker に載せ、無音に落とす |

- 作り直しは、30 秒の合図のときに「前の合図の後に鳴らしたい打鍵があった」場合だけ 1 回試す。
- 知らせの 1 行を出すのは、使う人が今オンにした時と「試しに鳴らす」の時だけ。「音を鳴らす機器を開けませんでした」。打鍵の途中では出さない。編集はどの場合も止めない。
- port の結果は閉じた enum（ARC-010）: `ready` `preparing` `no_device` `failed` `no_material`。

### 1.8 終わり方

- PCM と engine の箱は `Win32Worker` より**先に宣言して後に壊す**（`DeviceWarmup` と同じ・`src/app/Main.cpp` の `run_measured`）。worker の終わりを待ってから source voice → mastering voice → engine → `CoDecrementMTAUsage` の順で放す。
- 箱の受け渡しは adapter の中の mutex 1 つ。UI は `try_lock` で取れなければその音を捨てる。
- 窓は先に隠れる（`closing_steps`）ので、破棄の数 ms は見えない。

---

## 2. 音のファイルの取り込み

### 2.1 形

```
private の置き場（リポジトリの外）        public のリポジトリ
  <置き場>/typewriter/*.wav      ──照合──  eng/sound-assets.json（名前・SHA-256・バイト数・ライセンスの記録）
        │ cmake -DNENENIB_SOUND_DIR=<置き場>
        ▼
  build/generated/TypingSounds.rc（RCDATA・生成物・commit しない）→ NeNeNib.exe
```

- CMake に `NENENIB_SOUND_DIR`（既定は空）を 1 つ足す。
  - **空**: 音の resource を入れない。警告も失敗も無し。
  - **有り**: 表の全ファイルを SHA-256 で照合し、足りない・違う・余る のどれでも configure を落とす。途中まで入った exe を作らない。
- 埋める先は exe の RCDATA。別ファイルで配らない。理由: ZIP は決めた項目だけ（`eng/package-release.py` の `verify_zip`）で、MSIX も同じ exe を使う（ADR 0186）ので、梱包の形を変えずに済む。悪い点は exe が大きくなる事（§4.2 の目安で 3 種類 1 MB 前後・計算値）と、**配った exe から音を取り出せる**事。
- 表が空の間（S3 まで）に `NENENIB_SOUND_DIR` を渡したら configure を落とす。

| 誰が | どうなるか |
|---|---|
| clone した人・CI | 変数なし → 音なしで通る。CI に秘密の鍵を置かない。試験は合成した波形だけを使う |
| 手元の開発 | 要る時だけ変数を渡す |
| hide の試用の exe | `eng/build-release.ps1` に引数 `-SoundDirectory` を足し、記録 `out/release/<sha>.json` に音の有無と表の SHA-256 を書く |
| 公開元 | `package-release.py` は**音が入っていない exe を断る**（`--preview` は除く）。exe の RCDATA を取り出して表と照合し、`package.json` に書く |
| 公開元の再現 | commit の表 ＋ 同じ置き場 → 同じ音が入る事を SHA-256 で示せる。置き場を持たない人は音の部分を再現できない。README に書く |

環境変数では渡さない。引数にすれば、記録に残らない渡し方が起きない。

### 2.2 public に入れない仕掛け

- `.gitignore` に `*.wav` `*.mp3` `*.flac` `*.ogg` `*.aif` `*.aiff` を足す。
- `eng/conformance.py` に検査を 1 つ足す（番号は実装のとき取る）: 上の拡張子が追跡されていたら落とす・`eng/sound-assets.json` の形と欄の欠け・表の名前と `src/core` の音の種類の表の一致。反例の試験も足す。
- `eng/config-bindings.json` に新しい json の行を足す（ほかの `eng/*.json` と同じ）。

### 2.3 記録の欄（`eng/sound-assets.json`）

`name`（例 `portable-key-1`）・`sha256`・`bytes`・`source`（`audiostock`）・`item`（作品の番号）・`title`・`creator`・`license`（定額の種別の名前をそのまま）・`acquired`（取った日）・`original_sha256`（手を入れる前）・`edits`（切り出し・音量・合成）。

- 契約の写しと取った時の規約の写しは private の置き場へ。public の表に契約者の番号を書かない。
- `THIRD_PARTY_NOTICES.txt` と README に「音は MIT License の対象の外。取り出して使えない」と書く。リポジトリは MIT（`LICENSE`）なので、書かないと exe の音まで MIT に見える。

### 2.4 却下した取り込み方

| 案 | 理由 |
|---|---|
| git submodule（private） | よその人の clone が失敗の表示を出す。private の場所の名前が public に出る |
| CI の secrets で取る | 公開元は手元で作るので要らない。漏れる口が増える |
| 暗号化して public に置く | 鍵の扱いが要り、「音のファイルを置かない」の意味に反する |
| 初回の起動で取ってくる | Nib が通信を始める事になる。別の大きな決め |

---

## 3. 種類の選び方

### 3.1 勧める形: `features=` の名前だけ

- 名前（仮）: `typewriter`（オン / オフ・既定オフ）と、2 番目以降の種類ごとの `typewriter_<種類>`。
- 読み方は純関数 `typewriter_kind_of(settings)` の 1 本。
  - 種類の名前が無ければ 1 番目の種類。
  - 2 つ以上書いてあれば（手で書いた時だけ起きる）表の順で先の物。
- 書き方は「1 つ選ぶと、ほかの種類の名前を消す」。面も `:set` も同じ 1 本を通す。
- 前例: 起動画面の遊びの案ごとの名前 `idleplay_ink` など（ADR 0203 の決定 7.1）。D91 の「版を上げずに足せるのは `features=` の名前」に収まる。表に無い名前は読み捨てずに書き戻す（ADR 0170 の 2026-11-18 の追補 1）ので、1.4.0 との行き来でも消えない。
- 設定の面は 2 行:
  - スイッチ「タイプライターの音」。
  - 選択「音の種類」。選択の行は `SettingsValue` に 1 値足し、値の置き場だけ `features` にする。
- 節は今ある「編集」（粒の行の下）を勧める。12-11 の案は節「音」だったが、2 行のために節を増やすと面が長くなる。ここは絵と違うので、実装の前に設計席が決める。
- 「試しに鳴らす」は、種類を選んだ時に 1 回鳴らす事で代える（ボタンの部品を足さない）。

悪い点: 1 つだけ選ぶ値を、オン / オフの名前の列で表す事になる。種類を足すたびに機能の表が 1 行増える。`:set` では `:set typewriter_<種類>` の形になる。

### 3.2 比べた案

| 案 | 理由 |
|---|---|
| `settings.v9` に `typewriter_sound=<種類>` を足す | 形は一番きれい。D185 の「2 つ」を変える事になり、`features=` で足りるので聞かない |
| `features=typewriter:portable` のように値を入れる | 名前の列の読み方が変わる |
| 種類を 1 つにする | D170 の「何種類かから」に反する |

**設定について hide に聞く事は無い。**

### 3.3 音の入っていないビルド

- 音の入っていないビルド（合成ルートが controller に渡す `TypingSoundMaterial` が `absent`）なら、設定の面に 2 行を出さない。`:set typewriter` は値を保存し、「このビルドには音が入っていません」と 1 行出す。
- S1〜S3 の間に main からビルドした物も同じ扱いになるので、作りかけが使う人に見えない。

---

## 4. 何を鳴らすか・段・素材

### 4.1 合図の決まり（core の純関数 1 本 ＋ application の入口）

種類は閉じた enum: `key`（打鍵）・`erase`（消し）・`line_break`（紙送り＋ベル）。

| 入口 | 鳴らすか |
|---|---|
| 通常モードの文字（`InsertText`・`EditorControllerEditing.cpp:810`） | 改訂番号が進んだら `key`。IME の確定（`typed_by_ime_`）は鳴らさない |
| 通常モードの Tab / Shift+Tab（`ShiftIndent`） | 本文が変わったら `key`。穴埋めの移動・スニペットと Emmet の展開は鳴らさない |
| 通常モードの Enter（`NewLine`・`:907`） | `line_break` |
| Backspace・Delete（`DeleteText`・`:886`・Ctrl つきの語の削除も） | 本文が変わったら `erase` |
| 変換中（`ComposeText`・`:1382`） | 組み立て中の字が前と違えば `key`。文節の移動だけは鳴らさない。NORMAL と入力行では鳴らさない |
| IME の確定（`CommitText`・`:1412`） | 鳴らさない |
| Vim の INSERT の文字 | `watched_vim_key` → `typed_vim_character`（`EditorControllerCompletion.cpp:1420` `:1487`）で「打った字が入った」と分かった時だけ `key` |
| Vim の INSERT の Enter・Backspace | `watched_vim_key` は今は文字だけを見る。同じ条件（出どころが `typed`・再生の外・引数の待ちなし・INSERT）で特別な鍵も見張るよう広げ、本文が変わったら `line_break` / `erase` |
| 貼り付け・切り取り・日時の挿入・`.`・`@a`・`:normal!`・`map` の右辺・undo・補完の確定・閉じタグ・言語サーバーの編集・Ctrl+P や `:` の入力行 | 鳴らさない |

- `.` `@a` `:normal!` と IME の確定は `typed_vim_key_with_language` を通らない（同 `:1362-1366` の注）。粒の契約 `CaretSparkTests.cpp` が同じ見分けを縛っているので、その形を借りる。
- **押しっぱなし**: `WM_KEYDOWN` の bit 30 は今も `hold_zen_escape` へ毎回渡している（`EditorWindowKeys.cpp:234`）。これを「Esc か」と「繰り返しか」を覚える 1 つの口に広げ、繰り返しなら合図を作らない。IME の変換中も鍵は `WM_KEYDOWN`（`VK_PROCESSKEY`）で届く（`EditorWindowIme.cpp:165` の注）。変換の通知がその直後に届く順かは **[未・S2 の実機]**。
- 既存の `BellPort`（断りの音・ADR 0153）は触らない。

### 4.2 素材を選ぶ条件

1 種類あたり **6 本**: 打鍵 4・消し 1・改行 1。3 種類なら 18 本。

| 項目 | 条件（この案の決め） |
|---|---|
| 形式 | WAV・PCM 16 bit・48 kHz・モノラル。全部同じにする（voice は形式とチャンネル数が同じ音にしか使い回せない **[確]** [S12]） |
| 頭の無音 | 2 ms 以下。遅れて聞こえる一番の元なので必ず切る |
| 長さ | 打鍵 150 ms 以下・消し 120 ms 以下・改行 1.5 秒以下 |
| 終わり | 無音まで下がっている事（切れ目の雑音を防ぐ） |
| 音量の頂点 | 打鍵と消し −14 dBFS・改行 −8 dBFS。3 つと 1 つが重なっても 1.0 を超えない（0.2×3＋0.4＝1.0） |
| 改行の音 | 紙送りとベルを**先に混ぜて 1 本**にする。1 本の voice で鳴らせる |
| 音の質 | 部屋の響きと背景の雑音が少ない・4 本の打鍵が同じ機械に聞こえる |

探し方の目安: 「1 打ずつの単発」が入った作品を選ぶ。連打の録音からの切り出しは、前の音の余韻が残りやすい。

### 4.3 段

| 段 | 中身 | 素材 |
|---|---|---|
| **S0 測り** | 捨てる小さな probe（`D:/NeNeNib/probes/`）。§6 の [未] を測り、ADR に数字を書く。無音の波形で足りる | 不要 |
| **S1 判断と設定** | core の合図と種類、port、替え玉、application の入口、`features=` の名前、設定の 2 行、画面の文 3 言語。実物の port は「素材なし」を返すだけ | 不要 |
| **S2 XAudio2** | adapter・voice の割り当て・準備と休みと失敗・合成ルート。試験は無音か合成した短い波形 | 不要 |
| **S3 取り込み** | `NENENIB_SOUND_DIR`・rc の生成・照合・conformance・`build-release.ps1` と `package-release.py` | 不要（仮の波形を試験の中で作って通す） |
| **S4 素材** | 選ぶ・切る・表を埋める・手引き・Store の文・hide の試用 | **要る** |

- S1 と S3 は触るファイルがほぼ重ならないので並べられる。S2 は S0 と S1 の後。
- S4 が 1.5.0 に間に合わなければ、音なしのまま 1.5.0 を出せる（面に行が出ない）。その時は `package-release.py` の「音なしを断る」を S4 まで入れない。

---

## 5. 受け入れ条件・試験・文書

### 5.1 受け入れ条件

1. オフのとき: port の呼び出し 0 回・worker の仕事 0 件・`xaudio2_9.dll` が読み込まれない・exe の import に xaudio2 が無い。
2. 速さのゲート（QLT-014・既定オフ）が悪化なし。オン / オフの A/B を PR に載せる。
3. §4.1 の表の行が全部、契約で縛られている。
4. 音の機器が無い PC でも編集が止まらず、打鍵の途中に知らせが出ない。
5. 変数なしの clone が警告なしでビルドでき、試験が通る。
6. 追跡しているファイルに音が無い。素材の記録が全部の欄を持つ。
7. hide が試用で「速打ち・Enter・日本語入力・押しっぱなし」を聞いて受けた。

### 5.2 鳴らさずに確かめる形

| 層 | 試験 |
|---|---|
| core | 合図の純関数・種類の読み書き（なし / 1 つ / 2 つ / 知らない名前）・音の選び（続けて同じ番号にならない） |
| application | 替え玉 `ScriptedTypingSound` が種類と回数を記録。§4.1 の全行。オフなら準備も再生も 0 回。`present` の口を呼ぶまで再生 0 回。1 枚の frame に畳まれた 3 打は 1 回。既存の `verify_quiet_paths` に 0 回を足す |
| adapters | WAV の読み（短い・形式違い・大きさの嘘を断る）と voice の割り当て（3＋1・古い順）は純関数で試す |
| adapters（実物） | **全部 0 の波形**で準備 → 再生 → 休み → 再開 → 破棄。耳には聞こえない。機器が無い時は `no_device` を合格にする（CI の runner に機器があるかは **[未]**） |
| 道具 | 一時フォルダに作った波形で、照合の合格・1 バイト違い・欠け・余り。音なしの exe を梱包が断る |

残る穴: 「正しい音が、割れずに、遅れずに聞こえる」は機械で確かめられない。S4 で hide が聞く。

### 5.3 文書への影響

- 手引き 3 言語（`docs/manual/{ja,en,zh-hans}/`）: `07-themes.md` の「打ったときの粒」の近くか `08-settings.md` に、オンの仕方・種類・音量は Windows の音量ミキサー・鳴らない場面。`10-troubleshooting.md` に「音が出ない」（ミキサー・機器・自分でビルドした物には入っていない）。
- Store の掲載文（`docs/store/listing.md`）: 1.5.0 の新しい事に 1 行。「既定はオフ」を添える。
- README・`docs/quality/feature-costs.md`（行の無い機能として、足した読みの数と S0 の数字）。
- 仕様: D 番号は増やさない。#2249 の採用案として `docs/design/` に §3 と §4 を写す。

---

## 6. S0 で測る事（いま未確認の全部）

| 測る事 | 決めに使う所 | 目安 |
|---|---|---|
| exe の import に xaudio2 が出ない | §1.3 | 出たら `/DELAYLOAD` と `architecture.json` に足す |
| 準備の合計（DLL・engine・mastering・voice） | オンにした直後の無音の長さ | 300 ms 以内。超えたら面に「準備中」を出すか考える |
| `Submit`＋`Start` の 1 回（UI スレッド） | §1.5 | 0.1 ms 以下。超えたら worker の仕事へ移す案と比べる |
| `StartEngine` の 1 回 | §1.6 | 2 ms 以下。超えたら worker へ |
| 動いている engine がスリープを止めるか（`powercfg /requests`・管理者が要る） | §1.6 の休みの要否 | 止めないなら休みを省いてよい |
| 休んだ engine なら止めないか | 同上 | 止めるなら engine を放す形へ |
| 打鍵 → 音の遅れ | XAudio2 で足りるか | 録音で 50 ms 以下。超えたら素材の頭と描画の待ちを先に見る |
| `CoIncrementMTAUsage` の後に、同じ worker で STA の仕事が通るか | §1.4 | 通らなければ engine の生成を UI スレッドで行う案と比べる |
| 最後の機器を抜いた時・排他で塞がれた時の戻り値 | §1.7 | 編集が止まらない事だけは必須 |

目安の数字はどれもこの案の決めで、実測ではない。音を出す測りは hide に断ってから行う（無音の波形なら断らなくてよい）。

---

### 実測（段 S0・2026-12-25）

裸の console の probe（Release・一般の権利・既定の機器・無音の波形）での値で、製品の中の値ではない。時間は静かな機械の有効な 1 回。記録は `D:/NeNeNib/outputs/20261225b/sound-s0.md`、道具と生の出力は `D:/NeNeNib/probes/xaudio2-s0/`。

| 測った事 | 値 | 段 S2 への意味 |
|---|---|---|
| import | xaudio2 は出ない。DLL は `XAudio2Create` まで読み込まれない | 遅延読み込みの設定は要らない |
| 準備の合計（10 回） | 27.8〜30.3 ms | 「準備中」の表示は要らない。worker のまま |
| `Stop` → `Flush` → `Submit` → `Start`（800 回） | 中央 2.9 µs・最大 45.5 µs | UI スレッドで呼んでよい |
| `StartEngine`（止めてすぐ・19 回） | 中央 0.39 ms・最大 0.63 ms | — |
| **`StartEngine`（10 秒休んだ後・1 回だけ）** | **9.6 ms**（目安 2 ms を超えた） | **§1.6 のとおり worker へ移し、休んだ後の最初の 1 打は鳴らさない** |
| `StopEngine`（20 回） | 中央 0.38 ms・最大 0.95 ms | worker の仕事のまま |
| 動いている engine とスリープ | 鳴らしていなくても `SystemExecutionState` に印が立ち、`StopEngine` の 1 秒後に消える（12 回とも） | 休みは要る。engine を放すまでは要らない見込み |
| スレッドとメモリ | ＋4 本（休むと 1 本減る）・private 約 ＋0.9 MiB | ADR 0211 の「1 本」を直した |
| `CoIncrementMTAUsage` の後の STA の仕事 | 同じ worker で通る | 準備は worker でよい |

再生の頼みから音のスレッドが読むまでは中央 6.6 ms・最大 9.9 ms。**未確認**: 打鍵 → 耳（録音が要る）・機器が 1 つも無い時と抜いた時と排他で塞がれた時・`powercfg /requests` の表示と PC が実際に眠るか・製品の process の中の値。

### 実装の記録（段 S2・#2505・2026-12-25）

この案と違う形にした所と理由は [ADR 0211](../adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) の「段 S2 の実装」。違いは 3 つ: §1.6 の `StartEngine` は worker（上の実測）・§1.8 の箱は mutex で共有せず 1 つずつ受け渡す・種類を選んだときの 1 回は音がオンのときだけ鳴らす。

## 7. ADR

[ADR 0211](../adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) に移した。

---

## 8. hide に聞く事

1. **音のファイルの置き場をどこにするか。** 公開の時に必ず要るので、失くすと次の版を作れない。
   - A: 新しい private の GitHub リポジトリ ＋ 手元の `D:/NeNeNib/assets/`。履歴が残り、PC が壊れても戻せる。悪い点は、定額の素材を GitHub の private に置いてよいかを規約で見る必要がある事。
   - B: `D:/NeNeNib/assets/` だけ。簡単だが控えが無い。
   - おすすめは **A**（規約で引っ掛かれば B ＋ 外付けの控え）。
2. **何種類にするか。** 1 種類 6 本。おすすめは **3 種類**（軽い携帯型・重い事務用・電動）。最初は 1 種類で出して後で足す事もできる。設定の形は同じ。
3. **AudioStock の規約で 3 点**（配ってよい事は D170 で決まっているので、その続き）。(a) 切り出し・音量の調整・2 つの音の合成をしてよいか。(b) 定額をやめた後も、もう配った版と**次の版**に入れ続けてよいか。(c) 作者名の表示が要るか。(b) が「次の版は不可」なら、定額をやめる時に音を外す必要がある。

知らせるだけの事（異存があれば変える）: 同時の 4 つを「打鍵 3＋改行 1」に分ける・「試しに鳴らす」のボタンの代わりに、種類を選んだ時に 1 回鳴らす。

## 9. 確かめられなかった事

- AudioStock の規約の本文。`audiostock.jp/terms` は 403 で読めず、検索でも第 10 条の文は出なかった。§8 の 3 は規約を読んでいない問い。
- §6 の表の全部（この席はビルドと実行をしない）。
- ADR の番号。並行の PR（#2475 #2478 など）が先に取り得るので、実装の席が main を見て取る。

## 出典

- [S1] CreateMasteringVoice — https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/nf-xaudio2-ixaudio2-createmasteringvoice
- [S2] OnCriticalError — https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/nf-xaudio2-ixaudio2enginecallback-oncriticalerror
- [S3] PlaySound — https://learn.microsoft.com/en-us/previous-versions/dd743680(v=vs.85)
- [S4] Rendering a Stream — https://learn.microsoft.com/en-us/windows/win32/coreaudio/rendering-a-stream
- [S5] Automatic Stream Routing — https://learn.microsoft.com/en-us/windows/win32/coreaudio/automatic-stream-routing
- [S6] XAudio2 Key Concepts — https://learn.microsoft.com/en-us/windows/win32/xaudio2/xaudio2-key-concepts
- [S7] Low Latency Audio — https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio
- [S8] How to: Initialize XAudio2 — https://learn.microsoft.com/en-us/windows/win32/xaudio2/how-to--initialize-xaudio2
- [S9] XAudio2 Callbacks — https://learn.microsoft.com/en-us/windows/win32/xaudio2/xaudio2-callbacks
- [S10] XAudio2Create — https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/nf-xaudio2-xaudio2create
- [S11] CoIncrementMTAUsage — https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-coincrementmtausage
- [S12] DestroyVoice — https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/nf-xaudio2-ixaudio2voice-destroyvoice
- [S13] FlushSourceBuffers — https://learn.microsoft.com/en-us/windows/win32/api/xaudio2/nf-xaudio2-ixaudio2sourcevoice-flushsourcebuffers
- XAudio2 2.9 が Windows 10 に入っている事 — https://learn.microsoft.com/en-us/windows/win32/xaudio2/xaudio2-versions
- 手元の SDK: `C:/Program Files (x86)/Windows Kits/10/Include/10.0.26100.0/um/xaudio2.h`
