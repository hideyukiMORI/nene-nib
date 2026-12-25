# ADR 0211 — タイプライターの音は型のある port の後ろの XAudio2 1 個が鳴らし、鳴らすかは application が決めて frame を出した後に頼む

- 状態: 提案（2026-12-25・設計の下書きと段 S1 の実装の席。段 S1 = 判断・port・設定の名前・替え玉まで。XAudio2 と音のファイルはまだ無い）
- 日付: 2026-12-25
- Issue: #2249（段 S1 は #2480）
- 前提: ADR 0004 / 0062（スレッドとワーカー）/ 0130（遅延読み込み）/ 0153（断りの音の `BellPort`）/ 0170（`features=` の名前）/ 0186（梱包）/ 0190 の 2026-11-23 の追補（打った字の入口）/ 0192 の追補（打ったときの粒）/ 0208（押し続けの Esc）
- 施主決定: D164・D170 の (6)・D91・D185
- 規則: ARC-001 / ARC-003 / ARC-007 / ARC-010 / ARC-012、CPP-002 / CPP-011 / CPP-013
- 採用案: [docs/design/2026-12-25-typewriter-sound.md](../design/2026-12-25-typewriter-sound.md)

## 文脈

打鍵の音と Enter のベルを足す（D164・既定オフ）。音は重ねて鳴らす（D170 の 3-6）。`PlaySound` は重ねられず、WASAPI は自前の音のスレッドが要る。ADR 0004 はスレッドを UI とワーカー 1 本に限る。音のファイルは public のリポジトリに置けない。

## 決定

1. **port `TypingSoundPort` を application に置く。** 口は `available`（音が入っているか）・`prepare(種類)`・`play(音)`・`release`。答えは閉じた enum `TypingSoundState`（`ready` `preparing` `no_device` `failed` `no_material`）。`EditorPorts` に借用を 1 つ足す。休みの口 `rest` と失敗の後の作り直しは、測り（段 S0）で要ると分かってから段 S2 で足す。
2. **実装は `src/adapters/win32` の XAudio2 2.9 の engine 1 個**（段 S2）。callback を登録しない。XAudio2 の処理スレッドは OS の部品のスレッドで、Nib のコードを乗せない。ADR 0004 の「スレッドは 2 本」は Nib のコードが走るスレッドの数と読む。ADR 0004 への追補は、XAudio2 を入れる段 S2 の PR で書く。
3. **準備・休み・破棄は `Win32Worker` の仕事、鳴らす呼び出しは UI スレッド**（段 S2）。準備を頼むのは、起動でオンなら最初の frame の合図の後、起動の後はオンにした時と種類を変えた時だけ。準備の前の音は捨て、ためない。
4. **鳴らすのは「使う人が打った鍵で、本文か変換中の字が変わった」ときだけ。** 決めるのは core の純関数と application の入口で、窓が frame を画面に出した後に `play_typing_sounds` を呼ぶ（`key-to-frame` の区間に入れない）。1 枚の frame に畳まれた打鍵は種類ごとに 1 回。描けなかった frame の合図は次の frame まで残す。
5. **同時の 4 音は「打鍵と消し 3＋改行 1」**（段 S2）。古い順に止める。打鍵の音は 4 つで、通し番号の整数の混ぜ（`mixed32`）で選び、直前と同じならずらす。乱数は使わない。
6. **種類は `features=` の名前。`settings.v9` の鍵を足さない。** `typewriter`（既定オフ）と、2 番目からの種類の `typewriter_<種類>`。種類の名前が無ければ 1 番目、2 つ以上あれば表の順で先。1 つ選ぶとほかの種類の名前を消す。
7. **音は private の置き場から SHA-256 の照合つきで RCDATA に埋める**（段 S3）。渡さなければ音なしで通る。公開の梱包は音なしを断る。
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
| Vim の INSERT の `Ctrl-v` の後の字 | 打鍵（決め・段 S1 の実装はまだ鳴らない側。段 S2 で作る） |
| Vim の INSERT の Enter・`Ctrl-j` | 改行 |
| Vim の INSERT の Backspace・Delete・`Ctrl-w`・`Ctrl-u`（本文が縮んだとき） | 消し |
| Vim の INSERT の `Ctrl-t` `Ctrl-d`・`Ctrl-r`・補完の鍵・動くだけの鍵・Esc | 鳴らさない |
| Vim の NORMAL / VISUAL の鍵（`x` `dd` `r` `o` も） | 鳴らさない |
| `.`・`@a`・`:normal!`・`map` の右辺 | 鳴らさない |
| `map` の左辺の待ちで止まっていた字 | 待ちを解いた打鍵と一緒に 1 回。待ちの時間切れで入った字は鳴らさない |
| 貼り付け・切り取り・undo / redo・日時・補完の確定・スニペットと省略記法の展開・自動で入った閉じタグ | 鳴らさない |
| 入力行（`:` `/`・Ctrl+P の面）の字と変換 | 鳴らさない |
| 押しっぱなしの繰り返し | 最初の 1 回だけ |
| 同じ文書の 2 枠 | 1 打鍵に 1 回 |

`Ctrl-w` `Ctrl-u` を鳴らすのは通常モードの Ctrl+Backspace と揃えるため、`Ctrl-t` `Ctrl-d` を鳴らさないのは D170 の 3-8（INSERT で字が入るときだけ）のため。この 2 つと、変換の取り消し・`map` の時間切れは採用案に無く、段 S1 で採用案の考えに寄せて決めた。

## 段 S1 の実装

- core の `TypingSounds`: 名前の読み書き（`typewriter_kind_of` `typewriter_sound_of` `typewriter_switched` `typewriter_kind_chosen`）・音の番号（`typing_sound_variant`）・Vim の鍵の合図（`vim_typing_cue`）。`features=` の列を解釈するのは今までどおり `FeatureCosts.cpp` だけで、表に行の無い名前のための口 `feature_name_listed` `feature_name_placed` を足した。
- **機能の表 `feature_costs` には載せない。** 載せると `:set`・設定の画面・`.nibrc`・補完に同時に出る。製品に音を鳴らす実装が無い間は、`:set typewriter` は今までどおり知らない名前。段 S2 で表に行を足し、設定の「編集」の節に 2 行と画面の文を足す。種類を選んだ時に 1 回鳴らすのもそこ。
- 種類の 3 つ（`portable` `office` `electric`）と名前は仮。どこにも見せていないので、音を入れる前なら変えられる。
- 製品の合成ルートは `MissingTypingSound`（`available` が偽）を結ぶ。手で `features=typewriter` と書いても準備も再生も頼まない。
- 打った字の入口が読む真偽は `typing_watched_`（粒か音のどちらかがオン）の 1 つで、`caret_sparks` の読みを置き換えた。値を決めるのは設定を状態に写した所の `sync_typing_sound` だけ。
- 押しっぱなしの印は、`WM_KEYDOWN` ごとに ui が置いていた `hold_zen_escape` を `hold_key(KeyPress)` に広げて共用する。

オフのとき増える読み（打鍵の字の道は増えない）: Enter は改訂番号の比べと真偽 1 つ、Backspace / Delete・変換中・字下げの鍵は真偽 1 つ、`WM_KEYDOWN` は書き込み 1 つ、frame の後は真偽 1 つ（`key-to-frame` の区間の外）。Vim で言語サーバーなどの見張りが立っている間は、鍵ごとに空の値の片付けと真偽 1 つ。打鍵の道の外では、起動と設定の変更ごとに `features` の列の走査 1 回（`sync_typing_sound`）と、最初の frame の合図で真偽 1 つ。

## 強制

- 契約 `nib_tests --typing-sound`: 上の表の行（スニペットの展開は、同じ道の省略記法の展開で見る）・名前の読み書き・番号の選び・frame の前は 0 回・準備は最初の frame の後の 1 回・オフと音の入っていないビルドで再生 0 回。既定のオフで起動・開く・切り替え・打鍵・保存が port を呼ばないことは `HistoryTests` の `verify_quiet_nibrc` でも数える。
- 新しい合図・種類・Vim の鍵は `switch` を通る（`default` なし・CPP-002）。
- conformance（段 S3）: 音の拡張子が追跡されていない・記録の表。
- **不能**: XAudio2 の中のスレッドはシンボルの検査に見えない（callback を登録しない事はレビュー事項）。音の聞こえ方。

## 却下

- `PlaySound`・WASAPI・`waveOut` / AudioGraph（採用案 §1.1）、取り込みの 4 案（§2.4）、設定の 3 案（§3.2）。
- worker から鳴らす: 長い仕事の後ろで音が遅れて鳴る。
- 描く前に鳴らす: `key-to-frame` に音の費用が入る。
- 段 S1 で機能の表に行を足し「まだ見せない」印を付ける: 段 S2 で消すだけの仕組みと、出番の無い画面の文が増える。

## 結果

- 失うもの: process の中に OS の部品のスレッドが増える（オンのとき。段 S0 の probe で ＋4 本・休むと 1 本減る）。exe から音を取り出せる。置き場を持たない人は公開版と同じ exe を作れない。オンにした直後の数打は無音になり得る。音は描画の分だけ遅れる。
- 限界: F1 の一覧や右クリックのメニューから選んだ「削除」は Delete の鍵と同じ意図なので、オンなら消しの音が鳴る。
- 段 S2 への申し送り（独立レビュー・2026-12-25）: `Ctrl-v` の後の字を鳴らす（上の表）・ui のつなぎの試験（`play_typing_sounds` の呼び出しと、`key_press_of` の押し続けの読みが音の側だけ壊れたときに落ちる物）・`map` で字を入れている人（`inoremap ( ()<Left>` など）は鳴らない事を施主に見せる。
- 確かめていない事: 変換の通知が、その打鍵の `WM_KEYDOWN`（`VK_PROCESSKEY`）の後に届く順（押しっぱなしの見分け・段 S2 の実機）。打鍵から耳までの遅れ・機器が無い時と抜いた時（段 S0 で測れた物は採用案 §6 の「実測」）。
- 段 S2 への申し送り（段 S0 の実測・2026-12-25）: 10 秒休んだ後の `StartEngine` が 9.6 ms（1 回の測り・目安 2 ms）だったので、`StopEngine` と同じく worker で行い、休んだ後の最初の 1 打は鳴らさない。`Submit` の `0x88960001` は待ち行列（上限 64）が一杯の時にも返るので、その音だけ捨てて engine は捨てない。止まっている engine に鳴らしても `S_OK` が返るので、休んでいるかは adapter が覚える。
