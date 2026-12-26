# ADR 0211 — タイプライターの音は型のある port の後ろの XAudio2 1 個が鳴らし、鳴らすかは application が決めて frame を出した後に頼む

- 状態: 提案（2026-12-26・段 S3 の実装の席。段 S1 = 判断・port・設定の名前・替え玉（#2480）。段 S2 = XAudio2 の adapter と設定の行（#2505）。段 S3 = 自作の音を exe に埋めた（#2515）。製品は音あり・既定オフ）
- 日付: 2026-12-25
- Issue: #2249（段 S1 は #2480・段 S2 は #2505・段 S3 は #2515）
- 前提: ADR 0004 / 0062（スレッドとワーカー）/ 0130（遅延読み込み）/ 0153（断りの音の `BellPort`）/ 0170（`features=` の名前）/ 0186（梱包）/ 0190 の 2026-11-23 の追補（打った字の入口）/ 0192 の追補（打ったときの粒）/ 0208（押し続けの Esc）
- 施主決定: D164・D170 の (6)・D91・D185・D190（音は 3 種類とも `dry2`・音と作るスクリプトを MIT で公開リポジトリに置く）
- 規則: ARC-001 / ARC-003 / ARC-007 / ARC-010 / ARC-012、CPP-002 / CPP-011 / CPP-013
- 採用案: [docs/design/2026-12-25-typewriter-sound.md](../design/2026-12-25-typewriter-sound.md)

> **変えた決め（2026-12-26・#2515・D190）**: 音は AudioStock の素材ではなく、Python の波形合成で自作した物になった。そのため「private の置き場から埋める」「渡さなければ音なし」「公開の梱包は音なしを断る」「音の拡張子を追跡しない」をやめ、WAV をリポジトリに置いて、いつも exe に埋める。決定 7 と「段 S3 の実装」が今の形。「段 S1 の実装」「段 S2 の実装」の音なしの製品の話は、その段の記録として残す。

## 文脈

打鍵の音と Enter のベルを足す（D164・既定オフ）。音は重ねて鳴らす（D170 の 3-6）。`PlaySound` は重ねられず、WASAPI は自前の音のスレッドが要る。ADR 0004 はスレッドを UI とワーカー 1 本に限る。音のファイルは、はじめは AudioStock の素材の予定で、public のリポジトリに置けなかった（いまは自作・上の「変えた決め」）。

## 決定

1. **port `TypingSoundPort` を application に置く。** 口は `prepare(種類)`・`play(音)`・`release`。答えは閉じた enum `TypingSoundState`（`ready` `preparing` `no_device` `failed` `no_material`）。`EditorPorts` に借用を 1 つ足す。段 S2 で `rest`（30 秒の合図）と `collect`（裏の仕事の結果を 1 つ引く）を足した。音が入っているかはビルドで決まる値なので port に問わず、合成ルートが `core::TypingSoundMaterial` として controller の構築に渡す（2026-12-26・#2505）。
2. **実装は `src/adapters/win32` の XAudio2 2.9 の engine 1 個**。callback を登録しない（CNF-017）。XAudio2 の処理スレッドは OS の部品のスレッドで、Nib のコードを乗せない。ADR 0004 の「スレッドは 2 本」は Nib のコードが走るスレッドの数と読む。ADR 0004 の 2026-12-25 の追補に書いた。
3. **準備・休み・再開と、使っている途中の破棄（オフにした・種類を変えた・鳴らせなくなった）は `Win32Worker` の仕事、鳴らす呼び出しだけ UI スレッド。**オンのまま窓を閉じるときだけは、engine の箱を UI スレッドが放す（下の「終わりの順」）。準備を頼むのは、起動でオンなら最初の frame の合図の後、起動の後はオンにした時と種類を変えた時だけ。準備の前の音は捨て、ためない。30 秒の合図（`AutosaveTick`）で、前の合図の後に鳴らす頼みが無ければ休む。休んだ後の最初の 1 打は鳴らさずに起こす。鳴らせない状態（`no_device` `failed`）は、前の合図の後に鳴らしたい打鍵があった場合だけ、30 秒の合図で 1 回作り直す。
4. **鳴らすのは「使う人が打った鍵で、本文か変換中の字が変わった」ときだけ。** 決めるのは core の純関数と application の入口で、窓が frame を画面に出した後に `play_typing_sounds` を呼ぶ（`key-to-frame` の区間に入れない）。1 枚の frame に畳まれた打鍵は種類ごとに 1 回。描けなかった frame の合図は次の frame まで残す。
5. **同時の 4 音は「打鍵と消し 3＋改行 1」。**古い順に止める。打鍵の音は 4 つで、通し番号の整数の混ぜ（`mixed32`）で選び、直前と同じならずらす。乱数は使わない。
6. **種類は `features=` の名前。`settings.v9` の鍵を足さない。** `typewriter`（既定オフ）と、2 番目からの種類の `typewriter_<種類>`。種類の名前が無ければ 1 番目、2 つ以上あれば表の順で先。1 つ選ぶとほかの種類の名前を消す。
7. **音の WAV 18 本（種類 3 × 打鍵 4・消し 1・改行 1）をリポジトリに置き、いつも exe の RCDATA に埋める**（段 S3・2026-12-26 に変えた）。バイト列は SHA-256 の表と照合する（CNF-018）。ライセンスは本体と同じ MIT。
8. **オフの間は DLL・仕事・port の呼び出しが 0。**

### 鳴る・鳴らないの表（決定 4）

| 打鍵・操作 | 音 |
|---|---|
| 通常モードの字・Tab・字下げを変えた Shift+Tab | 打鍵 |
| 通常モードの Enter | 改行 |
| 通常モードの Backspace・Delete・Ctrl つきの語の削除（本文が変わったとき） | 消し |
| 変換中の字が変わった（通常モードと Vim の INSERT） | 打鍵 |
| 変換の文節の移動・取り消し・確定 | 鳴らさない |
| Vim の INSERT の字・Tab | 打鍵 |
| Vim の INSERT の `Ctrl-v` の後の字 | 打鍵。engine は INSERT の `Ctrl-v` で字を待たない（窓では OS の貼り付け・ADR 0035 の決定 9）ので、後の字はただの字として鳴る（段 S2 で契約を足した・コードの変更なし） |
| Vim の INSERT の Enter・`Ctrl-j` | 改行 |
| Vim の INSERT の Backspace・Delete・`Ctrl-w`・`Ctrl-u`（本文が縮んだとき） | 消し |
| Vim の INSERT の `Ctrl-t` `Ctrl-d`・`Ctrl-r`・補完の鍵・動くだけの鍵・Esc | 鳴らさない |
| Vim の NORMAL / VISUAL の鍵（`x` `dd` `r` `o` も） | 鳴らさない |
| `.`・`@a`・`:normal!`・`map` の右辺 | 鳴らさない |
| `map` の左辺の待ちで止まっていた字 | 待ちを解いた打鍵と一緒に 1 回。待ちの時間切れで入った字は鳴らさない |
| 貼り付け・切り取り・undo / redo・日時・補完の確定・スニペットと省略記法の展開・自動で入った閉じタグ | 鳴らさない |
| 入力行（`:` `/`・Ctrl+P の面）の字と変換 | 鳴らさない |
| 押しっぱなしの繰り返し | 打鍵と消しは、前に合図を出した打鍵か消しから 50 ms 以上たっていれば鳴らす（D191・下の「押しっぱなしの間引き」）。改行は最初の 1 回だけ |
| 同じ文書の 2 枠 | 1 打鍵に 1 回 |

`Ctrl-w` `Ctrl-u` を鳴らすのは通常モードの Ctrl+Backspace と揃えるため、`Ctrl-t` `Ctrl-d` を鳴らさないのは D170 の 3-8（INSERT で字が入るときだけ）のため。この 2 つと、変換の取り消し・`map` の時間切れは採用案に無く、段 S1 で採用案の考えに寄せて決めた。

## 段 S1 の実装

- core の `TypingSounds`: 名前の読み書き（`typewriter_kind_of` `typewriter_sound_of` `typewriter_switched` `typewriter_kind_chosen`）・音の番号（`typing_sound_variant`）・Vim の鍵の合図（`vim_typing_cue`）。`features=` の列を解釈するのは今までどおり `FeatureCosts.cpp` だけで、表に行の無い名前のための口 `feature_name_listed` `feature_name_placed` を足した。
- **機能の表 `feature_costs` には載せない。** 載せると `:set`・設定の画面・`.nibrc`・補完に同時に出る。製品に音を鳴らす実装が無い間は、`:set typewriter` は今までどおり知らない名前。段 S2 で表に行を足し、設定の「編集」の節に 2 行と画面の文を足す。種類を選んだ時に 1 回鳴らすのもそこ。
- 種類の 3 つ（`portable` `office` `electric`）と名前は仮。どこにも見せていないので、音を入れる前なら変えられる。
- 製品の合成ルートは音なしの `MissingTypingSound` を結ぶ（段 S2 で `Win32TypingSound` と `TypingSoundSource::absent()` に替えた）。手で `features=typewriter` と書いても準備も再生も頼まない。
- 打った字の入口が読む真偽は `typing_watched_`（粒か音のどちらかがオン）の 1 つで、`caret_sparks` の読みを置き換えた。値を決めるのは設定を状態に写した所の `sync_typing_sound` だけ。
- 押しっぱなしの印は、`WM_KEYDOWN` ごとに ui が置いていた `hold_zen_escape` を `hold_key(KeyPress)` に広げて共用する（段 S3 の後にキーの時刻を足した・下の「押しっぱなしの間引き」）。

オフのとき増える読み（打鍵の字の道は増えない）: Enter は改訂番号の比べと真偽 1 つ、Backspace / Delete・変換中・字下げの鍵は真偽 1 つ、`WM_KEYDOWN` は書き込み 1 つ（間引きを足した後は、通知の時刻の読みと書き込みが 1 つずつ増える）、frame の後は真偽 1 つ（`key-to-frame` の区間の外）。Vim で言語サーバーなどの見張りが立っている間は、鍵ごとに空の値の片付けと真偽 1 つ。打鍵の道の外では、起動と設定の変更ごとに `features` の列の走査 1 回（`sync_typing_sound`）と、最初の frame の合図で真偽 1 つ。

## 段 S2 の実装（#2505）

- **adapter `Win32TypingSound`**（`src/adapters/win32`）。engine・mastering voice・source voice 4 本・PCM の範囲を 1 つの箱 `TypingSoundDeck` に持つ。箱はいつも片方のスレッドだけが `unique_ptr` で持ち、準備・休み・再開・破棄の間は worker の仕事に渡す。UI スレッドは手元に箱が無ければその音を捨てる（待たない）。
  - 受け渡しは棚 `TypingSoundShelf`（`RevealShelf` と同じ形の `shared_ptr`・ロックは値の出し入れの間だけ）。頼みに通し番号を付け、種類を変えた後に届いた古い箱は受け取らずに worker で壊す。前の箱を壊す仕事を先に載せるので、engine は 1 度に 1 個。
  - 採用案 §1.8 の「箱を worker より先に宣言する」「mutex と `try_lock`」は使わない。`try_lock` は worker が engine を触る間ロックを持つ形で、値の受け渡しなら UI スレッドが engine の呼び出しと競わない。寿命は棚の `shared_ptr` が守るので、宣言の順に頼らない。
  - **終わりの順（オンのまま窓を閉じるとき）。** 窓が先に隠れて壊れ、controller の後に `Win32TypingSound`、最後に worker が壊れる（合成ルートの宣言の逆）。`Win32TypingSound` のデストラクタは棚を閉じて（以後は結果を受けず、合図も呼ばない）、棚に残った箱と手元の箱を UI スレッドで放す。仕事に渡している箱は、その仕事が走っていれば worker が終わりに放し、まだ走っていなければ `~Win32Worker` が、スレッドの終わりを待った後に仕事の列と一緒に UI スレッドで放す。箱の中はどの道でも source voice → mastering voice → engine → MTA の順で、合成ルートの `CoUninitialize` より前に終わる。worker に載せないのは、終わりの worker は残った仕事を走らせずに止まるため。
  - 合図を窓に結ぶのは最初の frame より後なので、起動の問いの箱で止まっている間に準備が済むことがある。棚は、結ぶ前に届いていた結果を `bind` で 1 回知らせる。
  - 休んでいるかは adapter が覚える。`Submit` の `0x88960001` はその音だけ捨てて `ready`、ほかの失敗は箱を worker で壊して `failed`。
- **素材の口 `TypingSoundSource`**: 種類 → `TypingSoundWaves`（打鍵 4・消し 1・改行 1 の WAV のバイト列）を返す関数 1 つ。worker から呼ぶ。返すバイト列は process の終わりまで動かない場所に置く。形は PCM 16 bit・48 kHz・モノラルだけ（`typing_wave_pcm`）。製品の合成ルートは `TypingSoundSource::absent()` で、仕事と DLL の読み込みは 0。段 S3 は RCDATA を読む関数をここへ渡す。
- **音が入っているかの値**: 合成ルートは同じ `TypingSoundSource` の `material()` を controller に渡すので、adapter の素材と食い違わない。段 S1 の port の `available()` は消した。`.nibrc` の行の評価と設定の面が port に問うと、「オフの間は port の呼び出しが 0」（決定 8）が破れるため。
- **設定**: 機能の表に `typewriter` `typewriter_office` `typewriter_electric` を足した。種類どうしは排他で、`feature_set` が兄弟の名前を消す。設定の「編集」の節に、オン・オフの行と「音の種類」の選ぶ欄（`SettingsValue::typing_sound_kind`・設定のキーは無い）。段 S1 の `feature_name_listed` `feature_name_placed` は消した。
- **音の入っていないビルドで見せない物**: 設定の 2 行（`settings_row_offered`）・`:set` の補完と Ctrl+P の `:` の候補と `.nibrc` の「〜ですか」（`feature_offered`）。操作の一覧（F1）には音の操作が無いので足す物は無い。`:set typewriter` は値を保存し「このビルドには音が入っていません」と知らせる。
- **種類を選んだとき**は、音がオンなら準備ができてから打鍵の音を 1 回鳴らす。音がオフなら鳴らさない（オフの間は port を呼ばない・決定 8）。
- **知らせ**「音を鳴らす機器を開けませんでした」は、使う人が設定の面か `:set` でオンにしたか種類を選んだときの準備の答えだけに出す。起動・`.nibrc`・打鍵の途中・30 秒の作り直しでは出さない。
- **ui のつなぎ**は試せる 2 つの関数に出した: `sound_after_frame`（節目 → 音 → 後始末の順で、鳴らす呼び出しを中に持つ）と `hold_pressed_key`（押し続けの印を置く）。

オフのとき段 S2 で増えた読み: 打鍵の道は 0。裏の仕事の合図（`WorkCompleted`）と 30 秒の合図に真偽 1 つずつ。`:` の行・Ctrl+P の面・設定の面を開くときと Ex の行の確定に、controller の持つ `TypingSoundMaterial` の読み 1 つ（port は呼ばない）。

## 段 S3 の実装（#2515）

- **置き場**: `src/adapters/win32/sounds/<種類>-<音>.wav`。`src/adapters/win32/TypingSounds.rc` が RCDATA として並べ、製品の `NeNeNib.rc` と音の adapter の試験の rc が同じ 1 枚を取り込む。`.gitattributes` の `*.wav binary` で改行の変換を受けない。
- **読む口**: `embedded_typing_sounds(種類)` が `FindResourceW` → `LoadResource` → `LockResource` で 1 種類ぶんの 6 本を返す（写さない）。呼ぶのは `Win32TypingSound::prepare` が worker に載せた仕事の中だけなので、オフの間は resource に触れない。
- **製品は音あり**: 合成ルートの `sound_source` がこの口を持ち、`material()` は `included`。`TypingSoundSource::absent()` と「音の入っていないビルド」の道は試験が使うので残した。製品では通らない。
- **作るスクリプト** `eng/render-typing-sounds.py`: 固定の種の雑音と正弦波の部分音だけで作る。録音と外の素材は使っていない。`--check` が 2 回作り直して 18 本とのバイト単位の一致と採用案 §4.2 の条件を見る。2026-12-26 に numpy 2.5.2・Python 3.12.10 で 18 本とも一致した。numpy の版が違うとバイト単位の一致は保証できないので、CI とゲートでは流さない。
- **照合（CNF-018）**: 記録は `eng/conformance-rules.json` の `typingSoundDigests`。git の index の blob の SHA-256 と、`TypingSoundKind`・記録・フォルダ・rc・C++ の名前の表の過不足と並びと、製品の rc が音を取り込んでいる事を見る。
- **試験**: `nib_adapters_typing_sound` が、埋めた 18 本を `typing_wave_pcm` で読み、長さ・頂点・頭の無音・終わりを確かめる。鳴らさない（engine に流すのは全部 0 の波形だけ）。

### 押しっぱなしの間引き（2026-12-26・D191）

段 S1 では「最初の 1 回だけ」だった。hide が試用で「押しっぱなしだと音が鳴らない」と言ったので変えた。

- **決め**: 字を打つキー・Backspace・Delete の繰り返しは、前に打鍵か消しの合図を出したキーから 50 ms 以上たっていれば合図を出す（core の `held_typing_sound_due`・値は `held_typing_sound_gap` の 1 つ）。繰り返しが約 33 ms の PC では 2 回に 1 回、1 秒に約 15 回。100 ms の PC では毎回。本文か変換中の字が変わらなければ鳴らず、間も数え直さない。押し直したキーは間を見ずに毎回鳴る。改行の繰り返しは鳴らさず、間にも数えない。
- **時刻**: ui が `WM_KEYDOWN` の通知の時刻（`GetMessageTime`・クリックの回数の数えと同じ読み方）を `hold_key` に添える。時計の port は足さない。core と application は時計を読まない。
- **動きの時計（`MotionClockPort`）を使わない理由**: 処理した時の時刻なので、frame の待ちに揃うと 33 ms の間が 50 ms に見える事がある。通知の時刻は、刻みが約 16 ms でも 1 回の間が 31 か 47 ms、2 回の間が 62 ms 以上なので、2 回に 1 回のまま揺れない。処理が遅れて通知がたまっても、打った時の間で数える。
- **一周**: 時刻は 32 bit の ms で約 49.7 日で巡るので、符号なしの差で比べる。
- **却下**: 「何回に 1 回」や字の数で数える（繰り返しの遅い設定の PC で間が空きすぎる）。

## 強制

- 契約 `nib_tests --typing-sound`: 上の表の行（スニペットの展開は、同じ道の省略記法の展開で見る）・名前の読み書き・番号の選び・frame の前は 0 回・準備は最初の frame の後の 1 回・オフと音の入っていないビルドで再生 0 回。既定のオフで起動・開く・切り替え・打鍵・保存が port を呼ばないことは `HistoryTests` の `verify_quiet_nibrc` でも数える。
- 新しい合図・種類・Vim の鍵は `switch` を通る（`default` なし・CPP-002）。
- 段 S3: CNF-018（音のバイト列と過不足）と、`nib_adapters_typing_sound` の埋めた 18 本の読み。
- 段 S2: 契約 `--typing-sound` に、音なしのビルドで見せない事・知らせ・種類を選んだときの 1 回・休みと作り直しの頼み。`nib_adapters_typing_sound` が WAV の読み・voice の割り当て・答えの写しと、全部 0 の波形での準備 → 再生 → 休み → 再開 → 種類の変更 → 破棄（機器の無い機械は `no_device` を合格）と、結ぶ前に届いた結果を 1 回知らせる事と、オンのまま終わるときの 2 つの道（箱が手元・まだ走っていない仕事の中）で engine が残らない事と、音なしなら worker も DLL も起きない事。`nib_window --typing-sound` が ui のつなぎの 2 つの関数。CTest `nib_window_sound`（`tests/preview/WindowSoundTests.cpp`）が、本窓 `EditorWindow` がその 2 つを呼ぶ事: 使う人の画面に出ない別の desktop に本窓を作り、窓の手続きへ通知を直に送って、押したキーは frame の後に 1 回・同じ時刻の繰り返しは 0 回・時刻の進んだ繰り返しはまた鳴る事を見る（画面の切り替え・本物のキー入力・クリップボードは使わない）。CNF-017 が callback の名前を `src/` で拒む。
- **不能**: XAudio2 の中のスレッドはシンボルの検査に見えない。音の聞こえ方。`nib_window_sound` は、本窓を描けない環境では `not measured (environment)` と言い、CTest では Skipped になる（窓の class の登録と窓の作成の失敗は落ちる）。

## 却下

- `PlaySound`・WASAPI・`waveOut` / AudioGraph（採用案 §1.1）、取り込みの 4 案（§2.4）、設定の 3 案（§3.2）。
- worker から鳴らす: 長い仕事の後ろで音が遅れて鳴る。
- 描く前に鳴らす: `key-to-frame` に音の費用が入る。
- 段 S1 で機能の表に行を足し「まだ見せない」印を付ける: 段 S2 で消すだけの仕組みと、出番の無い画面の文が増える。

## 結果

- 失うもの: process の中に OS の部品のスレッドが増える（オンのとき。段 S0 の probe で ＋4 本・休むと 1 本減る）。exe が音の分だけ大きくなる（WAV の合計 約 0.43 MB）。音を変えるときは、記録の SHA-256 も書き換える。オンにした直後の数打は無音になり得る。音は描画の分だけ遅れる。
- 限界: F1 の一覧や右クリックのメニューから選んだ「削除」は Delete の鍵と同じ意図なので、オンなら消しの音が鳴る。
- 段 S2 への申し送り（独立レビュー・2026-12-25）のうち `Ctrl-v` と ui のつなぎは段 S2 で済ませた。`map` で字を入れている人（`inoremap ( ()<Left>` など）は鳴らない事は、施主に見せる。
- 確かめていない事: 変換の通知が、その打鍵の `WM_KEYDOWN`（`VK_PROCESSKEY`）の後に届く順（押しっぱなしの見分け・段 S2 の実機）。打鍵から耳までの遅れ・機器が無い時と抜いた時（段 S0 で測れた物は採用案 §6 の「実測」）。
- 段 S0 の実測（2026-12-25）で決めた事: 10 秒休んだ後の `StartEngine` が 9.6 ms（1 回の測り・目安 2 ms）だったので worker で行う。`Submit` の `0x88960001` は待ち行列（上限 64）が一杯の時にも返る。止まっている engine に鳴らしても `S_OK` が返る。
