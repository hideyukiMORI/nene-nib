# 品質ゲート — NeNe Nib

> Status: normative（規範）/ 2026-09-15 初版
> 本書は「いま何が機械で守られているか」の**正本**である。
> 規範の本文は [ARCHITECTURE_CONSTITUTION.md](ARCHITECTURE_CONSTITUTION.md) と
> [CODING_RULES.md](CODING_RULES.md)、機械側の実体はこの文書に対応する。

完了条件は、差分の挙動と直接の依存・呼び出し元に必要な最小限の検証が成功し、その根拠・対象・結果・再利用条件が記録されていること。
既存の個別コマンドと対象指定を使う。全件ゲートは既定ではない（[ADR 0021](adr/0021-diff-scoped-verification-and-result-reuse.md)・hide の 2026-09-20 指示）。
過去の ADR・日報・引き継ぎの「常に全件」「最終 HEAD ごと」「CI で毎回」の頻度規定は本書が置き換える。過去の実測と各検査の合格基準は変えない。

---

## 1. ゲートの整合性規則（QLT-0xx）

### QLT-001 — 検証は差分と退行の根拠から選ぶ

変更した挙動と直接影響を受ける依存先・呼び出し元を確認し、その退行を検出できる最小限の検証を選ぶ。
「今回何が壊れる可能性を確認するか」を説明できない検証は実行しない。CMake target・CTest `-R`・unittest の対象指定・個別の eng コマンドを優先し、大規模な自動選定基盤を作らない。
文書・コメント・ルール変更にアプリの動作テストは不要。フック・開発ツール変更はその道具の必要な正例・反例を短く確認する。

全件は共通基盤など、限定した検証では影響を覆えない具体的な理由がある場合のみ。実行前に対象と理由を短く説明し、
`pwsh -NoProfile -File ./eng/check.ps1 -Full -Reason <理由>` を使う。指定なし・空の理由は実行前に拒否する。
「念のため」「習慣」「フックが回す」は理由にならず、定型の承認確認は増やさない。判定ロジック・道具の版は既存の正本を使い、CI に複製しない。

- 機械強制: **planned**（check.ps1 は明示指定を要求し、CI は検証記録の存在を検査する。対象と理由の妥当性はレビュー事項）

### QLT-002 — 警告は失敗する

コンパイラの警告・整形差分・静的解析の指摘はすべて失敗にする。重大度の引き下げは禁止。

- 機械強制: **active**（clang-cl `/WX`、clang-tidy WarningsAsErrors、clang-format --Werror。実ツールの反例と復帰は `eng/prove-gates.py`。強制経路の変更時に必要な証明を選ぶ）

### QLT-003 — baseline を作らない

lint・静的解析・アーキテクチャ・依存・テスト・**速さの基準値**のいずれについても baseline を持たない。既存の違反を「無かったこと」にする経路を作らない。
**唯一の例外機構は期限付きの狭い waiver である。**

- 機械強制: **active** → CNF-005（禁止された設定ファイル名と既知の無力化オプションを `tests/conformance` の反例で拒否。2026-10-16・Issue #571）。速さの基準値の扱い・任意のスクリプトによる迂回・waiver の妥当性はレビュー事項

### QLT-004 — 整形は検査であって修復ではない

整形は設定から決定的に決まる。CI がソースを書き換えて成功させることはしない。整形の正本は 1 つ（設定ファイルは置かないか 1 つだけ）。

- 機械強制: **active**（`eng/format-check.ps1` の clang-format --dry-run --Werror を eng/check.ps1 と CI の `build-and-test` job でも呼ぶ・#1057。反例と復帰は `eng/prove-gates.py`）
- 外部コード（`third_party/`）は書き換えないので整形の対象外（format-check.ps1 の列挙から外す・バイト列は CNF-013 が守る・[ADR 0151](adr/0151-md4c-vendored-as-third-party-target-with-digest-check.md) の決定 15）

### QLT-005 — ローカルと CI は同一

CI で必要なゲートは、すべてローカルで実行できる。検査を足したくなったら、まずローカルのゲートに足す。

- 機械強制: **planned**

### QLT-006 — アーキテクチャは実行可能

モジュール境界・import 規律・状態の経路は機械が検査する。散文だけのアーキテクチャ規則は、**「不能」と明記されない限り未完成**として扱う。

- 機械強制: **planned**

### QLT-007 — カスタムゲートには negative proof が要る

自作の検査は、「わざと違反させた入力で、意図した規則によって落ちること」と「正しい入力では通ること」の両方を示すまで信用しない。
証拠は [quality/gate-proofs.md](quality/gate-proofs.md) に記録する。ゲートを変えたら証拠も同じ変更で更新する。

🔴 **設定が在ることは、検査が効いていることの証明ではない。** 前例で 2 度、設定だけあって検査が効いていない状態が証明手順で発覚した。
Nib でも clang-tidy の `bugprone-unchecked-optional-access` が MSVC STL の `operator*` を見ないことを Phase 0 で実測した（T3-tidy-unchecked-optional-star-hole）。

**検査の結果は端末の符号化に依らない。** 検査器も証明のテストも日本語を扱うので、子プロセスとの入出力は呼ぶ側が UTF-8 に固定する
（python は `encoding="utf-8"` と `errors="replace"` と子の `PYTHONUTF8=1`、pwsh は `[Console]::OutputEncoding` と `$OutputEncoding`）。
固定していないと、cp932 の端末では日本語の subject が壊れて GIT-003 になり、出力が読めずテストが落ちる（Issue #94 / #106）。

- 機械強制: **planned**（検査器自身の正例・反例テストをゲートに結線する）

### QLT-008 — 振る舞いの変更はテストを伴う

振る舞いを変えたら、いちばん狭い安定した境界にテストを足す。不具合の修正は、可能なら**先に落ちる回帰テスト**を書いてから直す。
Vim の振る舞いは oracle から生成した fixture が期待値である（ADR 0005）。
fixture は窓の道（窓が送るのと同じ意図を `apply`）でも再生し、engine の道と同じ本文・キャレット・レジスタ・窓の先頭・モードになることを守る: **active**（`tests/unit/VimFixtureWindowPathTests.cpp`・既定実行は 40 件に 1 件と `window-path-` の全部・件数は fixture の数との関係で断言・全件は `--vim-window-path-all` を `nib_unit_scopes` が回す・ADR 0054 の追補・#1326）。

- 機械強制: **planned**（レビュー事項。カバレッジ下限＝QLT-009 が部分的に代替する）

### QLT-009 — カバレッジは下げられない

中核の分岐カバレッジ下限を 90% とする。閾値は上げてよいが下げてはならない。下げるには ADR が要る。
**置いていない層は「置いていない」と書く。**

- 機械強制: **active**（`eng/coverage.py` / `eng/coverage-policy.json`。選択して実行した際は core / application の全 `.cpp` を計装し、LLVM の分岐 90% 下限、対象欠落・空の集計・反例を検査する。測定の必要性と再利用は QLT-001 / QLT-012 に従う。2026-09-15・Issue #3。CPP-002 により到達不能な網羅性の辺も集計に残る）。測定ビルドの翻訳単位は `nib_tests` とそれが結ぶ module のもので、各翻訳単位の旗（定義・include・言語の版・警告）は `build/compile_commands.json` の正典の命令から引き、道具は旗を持たない（#1921）。命令の組み立ては `tests/conformance/test_coverage.py` がビルドなしで確かめる（`eng/test-conformance.py`・CI の check job）。
- 守れていない部分: 道具が旗を自分で組み立てていたため、遅くとも 2026-11-14（#1677 の `NENENIB_APP_VERSION`）から 2026-11-24 の #1921 まで測定ビルドがコンパイルで落ち、**この間は判定していない**（コードの読みでは、古い道具は md4c を結ばず（#765 から）、`tests/unit` の `VimReplayMain.cpp` の `main` も混ぜた（#954・2026-10-28 から）ので、リンクもそれ以前から通らなかった見込み・未実測）。#1921 の後の最初の判定（main `84c490ba`）は **88.55 %（33,912 分岐中 30,029・下限 90 % に 492 分岐足りない）で落ちた**（反例は 0.51 % で拒否）。閾値は動かさず、#2013 で core と application に振る舞いを縛る試験を足し、PR #2030 の計測（2026-11-24・main `a6b20294` を取り込んだ形）で **90.43 %（35,004 分岐中 31,654）で合格**した。内訳は core 91.44 %（25,554 中 23,367）・application 87.69 %（9,450 中 8,287）で、application 単独では 90 % に届いていない（基準は 2 つを合わせた値で、合格は core の上積みに頼っている・余白は約 150 分岐）。判定は 2026-11-24 の再開から

### QLT-010 — ゲートの弱体化はアーキテクチャ変更

重大度・除外・閾値・モジュール境界・必須 CI ジョブ・速さの許容退行を変えるには明示的な根拠が要る。MUST 規則を弱める変更には ADR か waiver が要る。
**無関係な作業を通すために検査を切ることは禁止。**

- 機械強制: **不能**（判断そのものが対象。PR の手続きで担保する）

### QLT-011 — 依存は再現可能

道具の版は `eng/tool-versions.json` にだけ書き、`eng/toolchain.ps1` が実際の版と照合して違えば落とす。取り込む依存は tag と SHA-256 で固定する。

- 機械強制: **active**（`eng/toolchain.ps1` が cmake・ninja・LLVM の 7 道具・python・PowerShell の下限を `eng/tool-versions.json` と照合して `QLT-011:` で落とす。反例は `eng/prove-gates.py` の `prove_tool_versions`（llvm の版を 1 つずらした複製で clang-cl の照合が落ちる）。2026-10-16・Issue #571）。守れていない部分: msvcToolset は `-vcvars_ver` に渡すだけで実際の版と照合する反例は無い・vim は `tool-versions.json` にあるが照合しない（oracle は版を生成物に書くだけ）・Windows SDK は固定しない・取り込み依存（md4c）は 3 ファイルの SHA-256 を CNF-013 が照合し、上流の tag との照合は無い

### QLT-012 — 検証の頻度は変更に従う

検証済みの実装・テスト・関連依存と必要な環境条件が変わらなければ、成功済み結果を push・レビュー・merge で再利用する。
担当・工程・文書追記・コミット ID の変更だけでは再実行しない。関連する変更・失敗・具体的な未確認事項がある場合だけ、その範囲を再検証する。
PR に「確認する退行」「対象・依存」「検証結果（コマンド・結果・記録の所在）」「再利用（元の記録と不変性の根拠、または初回検証）」を残す。
CIは非文書変更のマージ直前だけ、`eng/merge-pr.py --execute`が`check.yml`を手動起動する（Issue #430・[ADR 0118](adr/0118-ci-only-at-merge-except-documentation.md)）。
PR作成・Ready・push・本文編集では起動しない。`docs/`配下、ルートの`.md`、`LICENSE`、`THIRD_PARTY_NOTICES.txt`だけの変更はマージ時もCI不要。
文書のみは差分と必要な目視で確認し、代替の検証スクリプトや長い検証記録を作らない。renameは変更前のパスも判定する。
CIの`check` jobはconformanceの自己テストと木の検査（#568・#648）・Git規約・記録の存在・空白を確認し、並列の`build-and-test` jobはPRの最終HEADをReleaseで全targetビルドしてctestを回し、並ぶ`tidy` job（3 shard）が同じ行の集合にclang-tidyを掛ける（2026-12-18 の追補・#2393・[ADR 0136](adr/0136-ci-builds-product-and-tests-in-release.md)・D46。Debug（ASan / UBSan）と速さは実機のまま）。統合道具は対象runの成功とPR/head/workflowの一致を確認してからマージする。
CIはPRのheadの木で走るので、非文書変更のsquash mergeはheadが今のmainの先端を祖先に含むことを、CIを起動する前とmergeの直前の2回GitHubのcompareで確かめ、含まなければ断る（#2444）。こうしてCIが見た木とmerge後の木を一致させる。まとめ枝は従来どおり先端を含むことを求める。
CI 成功は検証記録の代わりではなく、製品の動作も保証しない。関連入力の不変性と検証の十分性はレビューし、フックや merge のために同じテストを繰り返さない。

本件が原因の失敗は修正する。無関係と判断できる既存失敗は、その根拠と別 Issue を記録して本件を継続する。
無関係な全件再試行や別件修正へ脱線せず、成功するまで繰り返して不安定なテストを合格扱いにしない。

- 機械強制: **active**（`eng/validate-git.ps1` が検証記録の欄を要求し、正典の統合道具 `eng/merge-pr.py` が非文書変更で `check.yml` を起動して PR の最終 HEAD を Release で全 target ビルドし ctest を回す。初回の run 38816724375 の `build-and-test` 10 分 8 秒・成功を [gate-proofs](quality/gate-proofs.md#1-f-ci-の製品ビルドと単体テストadr-0136d46) に引用・ADR 0136・D46 / D49。非文書変更の squash は head が main の先端を含まなければ CI の前と merge の直前に断る（反例は `tests/conformance/test_merge_pr.py` の `SquashHoldsMain`・#2444）。守れていない部分: 文書のみなら起動せず main の先端も求めない、最後の確認から merge の命令までの数秒に main が動く筋は残る、GitHub UI や直接 CLI の merge まで対象別に強制するものではない、結果の真偽・再利用条件・失敗との因果はレビュー事項）

### QLT-013 — 環境依存の主張は正直に名付ける

単体テストは表示サーバ・実機・実 GPU・実 OS 資源・実物の Vim を必要としない。単体テストが通ったことを「実機で動く」の証拠として扱わない。
表示・DPI・IME・実 GPU の遅延・oracle の再生成を伴う確認は [quality/gate-proofs.md](quality/gate-proofs.md) に環境と手順を書いて別に記録する。
ui/win32 の描画の保持の契約（CTest `nib_window`・`tests/ui`・ADR 0077）は窓・GPU を使わず、DirectWrite の factory と WIC のソフトウェアの描画先だけで回す。インストール済みのフォントに依る検査は環境依存と名付け、無い機械では `not measured (environment)` と 1 行言って数に入れない。
本窓のつなぎの契約（CTest `nib_window_sound`・ADR 0211）だけは本窓と GPU を使う。使う人の画面に出ない別の desktop に作り、描けない環境では同じく 1 行言い、CTest には合格ではなく Skipped と出す（`SKIP_RETURN_CODE`）。窓の class の登録と窓の作成の失敗は環境と呼ばず、落とす。

- 機械強制: **planned**

### QLT-014 — 速さの退行はゲートが落とす

既定のベンチ 8 本（`eng/measure-speed.py` の `BENCHES` が正本。起動→最初の描画 / 窓が見えるまで / 1 打鍵 / 200 打鍵 / 16 MiB を開く / 16 MiB で 200 打鍵 / 5000 件の面 / 長い行の 1 打鍵。起動の 1 回から
「窓が見えるまで」（`startup-window-shown`・[ADR 0013](adr/0013-startup-shows-the-window-before-the-device.md)）も取る）を `eng/` の計測スクリプトで測り、`eng/perf-reference.json` の基準値からの
退行でゲートを落とす（[ADR 0006](adr/0006-speed-gate-simd-and-table-driven-dispatch.md)）。許容退行を広げる（基準値を下げる）には ADR が要る。
CI 機で測るとき（`check.ps1 -Full` の明示実行。必須 check は測らない・QLT-012）は同じ CI 機での相対退行だけを見て、絶対値の目標は施主の実機で記録する。
CI の共有ランナーは host の CPU 世代が混ざり、世代差は許容 25% を越えるので、基準値は実機と同じく**指紋ごと**に持つ（[ADR 0016](adr/0016-ci-speed-reference-per-host-fingerprint.md)）。
基準値の無い host は記録だけで通るが、`Speed: no reference for <指紋> (<CPU>); recorded only -- QLT-014 is not judged on this host` を出して黙らない。
刺激が窓に届かなかった試行は値にせず**欠測**として記録し、有効な試行が 3 本に満たないベンチは「退行」ではなく**計測不能**として
退行と別の終了コード 2 でゲートを落とす（Issue #30。どちらでも落ちるが、直す先が違うので別の文で言う）。
長い日本語行の 1 打鍵 `key-to-frame-single-long-line`（#291 の文書を道具が作って SHA-256 で照合・`key-to-frame-single` と同じ試行・[ADR 0075](adr/0075-merge-acceptance-uses-the-speed-gate-and-effect-size.md) 決定 7・#298）は、許容に床 2 ms が効く（基準値の 25% が床より小さい。実機の基準値は `eng/perf-reference.json` が正本で、2026-10-18 の採り直しで 1.574 ms）。実機の指紋 `bc8a356f37c68491` で判定する。CI の指紋は基準値を採るまで記録だけ。
既定の 8 本のほかに、任意のベンチ（`OPTIONAL_BENCHES`・`--bench` で名指ししたときだけ測る）がある。最初の 2 本は 1 行が 16 MiB の文書の `open-giant-line-16mib` と `key-to-frame-single-giant-line-16mib`（実機の値は 2026-10-18 に記録済み・既定の判定の 8 本には入れない・[ADR 0138](adr/0138-giant-line-bench.md)・#513）がある。
LSP オンの速さは、オフの 8 本と混ぜない任意のベンチで記録する（施主決定 D60・[ADR 0161](adr/0161-language-server-diagnostics-are-document-values-drawn-as-underlines.md) 決定 7・#995 / #1216）。どれも `--bench` で名指ししたときだけ測り、`--record` だけを受け（`--check` `--adopt` `--values` は拒否）、基準値は L1 の試用の後に hide が採るまで無い（**planned**）。替え玉のサーバーは測る exe と同じ build の `nib_fake_language_server.exe` で、道具の profile `out/speed/profile-lsp` の `settings.v4` に `lsp=on` と `lsp.cpp.command` を書き、構文の色分けと同じ `single-cpp-1000.cpp` を開いて、替え玉が窓の子として起きて窓のスレッドが静かになってから暖機する。

| ベンチ | 替え玉 | 値 |
|---|---|---|
| `lsp-single-key` | `--silent` | `key-to-frame-single` と同じ暖機の後の 1 打鍵の `input_received` → 次の `frame_presented`（単打の段の内訳つき） |
| `lsp-burst-200` | `--silent`（同じ試行） | `key-to-frame-burst-200` と同じ 200 打鍵（到着の幅 50 ms） |
| `lsp-diagnostics-ready`（参考値） | `--diagnostics 100` | 静かになってから送る 1 打鍵の `input_received` → その後の **2 枚目**の `frame_presented`（診断の節目が無いので「下線の載った frame」の近似） |

- 機械強制: **active**（施主の実機と、CI の指紋 `e7a87d5b`。[ADR 0011](adr/0011-speed-measurement-timing-port-and-paint-coalescing.md)・Issue #16／[ADR 0016](adr/0016-ci-speed-reference-per-host-fingerprint.md)・Issue #47。`eng/check.ps1` が Release の exe で `eng/measure-speed.py --check` を走らせ、
  `eng/perf-reference.json` に指紋の一致する機械では基準値との比較で落ちる。**CI で active なのは指紋 `e7a87d5b`（AMD EPYC 7763）の run だけ**で、他の指紋の host は記録だけ・打鍵 2 本は許容の floor 2 ms に飲まれて判定にならない — どちらも **planned**。
  記録だけの run もそのことを 1 行で言う。性能への影響がある場合に選んで実行し、`out/speed/*.json` の記録先を PR に示す。通常の CI は性能を測り直さない（ADR 0021）。過去の artifact `speed-records` は当時の証拠）

**2 つの exe の交互の測定（`--pair`・#2276）。** 基準値との比較は長い期間のずれを見る物で、PR が足した 1 割は打鍵のベンチでは床 2 ms に飲まれる（2026-12-12 の速さの洗い直し）。
`python eng/measure-speed.py --pair <起点の exe> <枝の exe> --bench <名前> [--bench <名前> ...] [--rounds 2] [--repetitions 5]` は、名指しのベンチを巡ごとに A B B A の順で測り、ベンチごとに A と B の中央値・差（ms と %）・巡ごとの差・有効な巡の差の符号がそろったかを出し、`out/speed/pair-<時刻>.json` に全部の脚の値と一緒に残す。
測る間は 5 秒ごとにビルドと試験の process（2026-12-11 の `gate58.sh` の `PROCS` と同じ並び）を数え、1 度でも居た巡は**値を見ずに**無効と印を付ける（全体の中央値と符号に入れない）。無効の巡か値の無い脚があれば終了コード 2、無ければ 0。測り直すかは呼ぶ側が決める。
道具は**合否を出さない**（終了コード 1 は無い・`--check` `--adopt` `--values` と一緒に使えない・基準値と許容は読まない）。

- 機械強制: 道具の順・集計・無効の印は **active**（`tests/conformance/test_speed.py` の `PairTests`・測定は替え玉）。「何 % 以上の差なら遅れ」の線と、PR に交互の測定を求める手順は **planned**（線は設計席と hide が決める・QLT-010）。窓を最前面に出すので、回すのは施主の了承の後（CLAUDE.md §2）。

---

## 2. 規約検査の規則（CNF-0xx）— `eng/conformance.py`

汎用の lint が見ないもの、つまり**このリポジトリ固有の規約**を検査する。依存ゼロで書く。
各規則には正例・反例の単体テストを付ける（QLT-007）。実行対象は差分で選び、検査器の全テストを工程ごとに回さない。

### CNF-001 — 禁止された総称名

`class` / `struct` / `enum` / `using` の名前とモジュール（ディレクトリ）名を字句検査する。CamelCase と snake_case の両方の語尾を見る。マクロで生成した名前は未対応。

- 対応する規則: CPP-010
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` にある。2026-10-16・Issue #516）

### CNF-002 — 1 ファイル 1 主要宣言

名前空間直下の型定義の数と、主要型名とファイル名の一致を字句検査する。テンプレート等を含む主要宣言の完全な分類は未完了。

- 対応する規則: CPP-011
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` にある。2026-10-16・Issue #516）

### CNF-003 — 抑制と waiver の結び付け

`#pragma clang diagnostic` / `#pragma warning` / `_Pragma` / `__pragma` / `NOLINT` 系のファイル単位の抑制を拒否。行単位（`NOLINTNEXTLINE`）には直前行の有効な waiver と検査名を要求する。
例外は、CNF-012 が正しいと認めた `// SDK-ABI:` の印の直後の `// NOLINTNEXTLINE(readability-function-size)` の 1 行だけ。印の無い NOLINT と、印の後でもほかの check を混ぜた NOLINT は今までどおり CNF-003。

- 対応する規則: CPP-015
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` にある。2026-10-16・Issue #516）

### CNF-004 — waiver 台帳の整合

命名・必須メタデータ・索引・Scope・期限を検査。期限は UTC 日付で、Expires 当日まで有効。解除条件本文の妥当性はレビュー。

- 対応する規則: CPP-015
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` にある。2026-10-16・Issue #516）

### CNF-005 — baseline とゲート無力化の禁止

禁止された設定ファイル名（`baseline` / `suppressions`）と既知の無力化オプション（`/WX-`・`/W0-3`・`/wd`・`-Wno-error`・`-w`・`ignoreFailures`・`continue-on-error` 等）を検査。
名指しの `-Wno-<診断名>`（`-Wno-switch-default` / `-Wno-language-extension-token`）は無力化ではなく規則の選択なので対象外。任意のスクリプトによる迂回を網羅したとは扱わない。

- 対応する規則: QLT-003
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` にある。2026-10-16・Issue #516）。CI の check job でも木を検査（#648）。文書のみの merge は CI を起動しないので、`merge-pr.py` が PR 本文の 0 violation の記録を求める

### CNF-006 — 文書整合

規則 ID の重複定義・未定義参照・マトリクス行と本文状態・active の証明行・相対リンク・未置換の雛形値を検査する。文言の真偽そのものは機械では判定しない。

- 対応する規則: QLT-007
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` がゲートで回る）

### CNF-007 — 検査設定の読込

`eng/config-bindings.json` の設定と参照先を照合する。文字列参照だけでは実行を証明しないため、整形・lint・CMake・リンカ検査は実ツールの反例も実行する（`eng/prove-gates.py`）。

- 対応する規則: QLT-007
- 機械強制: **active**（`eng/conformance.py`。`version_metadata_checks` が固定 manifest と版リテラルを拒否し、正例 1・反例 2 が `tests/conformance` にある。実ツールの反例は `eng/prove-gates.py`。2026-09-15・Issue #3。2026-11-14・#1677: `app_identity_checks` が、画面に出す版を `AppIdentity.cpp` へ渡す compile definition が `PROJECT_VERSION` から導かれることと、rc の `CompanyName` / `LegalCopyright` が `src/core/AppIdentity.hpp` の著作者と年と同じ文であることを照合する。反例 2 を足した・D90）

### CNF-008 — TODO と FIXME に Issue 番号

製品ソースと eng 内のコードにあるタスクマーカーは同じ行の Issue 番号を必須とする。検査器の正例・反例 fixture は対象外。

- 対応する規則: QLT-008
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` がゲートで回る）

### CNF-009 — 並行性と SIMD のヘッダの置き場

`src/adapters/win32` 以外の `src/` で並行性ヘッダ（`thread` `mutex` `atomic` `future` `condition_variable` `semaphore` `latch` `barrier` `stop_token` `process.h` `synchapi.h` ほか。正本は `eng/conformance-rules.json` の `concurrencyHeaders`）を
include したら CPP-013。`src/core/simd/` 以外の `src/` で SIMD ヘッダ（`immintrin.h` `intrin.h` `xmmintrin.h` 等）を include したら CPP-018。
リンカに見えない `std::atomic`（TH2）と、コンパイラの target feature 検査（S1）の置き場の側を字句で補う。ヘッダ名だけを見るので、
Interlocked 系の組み込みや `volatile` は見ない。tests/ は対象外。
同じ字句検査で、`src/` の中で `md4c.h` を include してよいのは `src/core/MarkdownParse.cpp` の 1 ファイルだけ（ほかは ARC-002・ヘッダ名と許す path は `eng/conformance-rules.json` の `markdownParserHeader` / `markdownParserAllowedPath`・[ADR 0151](adr/0151-md4c-vendored-as-third-party-target-with-digest-check.md) の決定 5）。

- 対応する規則: CPP-013 / CPP-018 / ARC-002
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` がゲートで回る。ヘッダ名の字句だけを見る）

### CNF-010 — 生成した fixture と `fixtures.json` の一致

`eng/vim-oracle.py` が生成物 `tests/vim/VimFixtures.hpp` の先頭に書いた 1 行（`fixtures.json` の SHA-256 と fixture の本数）を、
実際の `tests/vim/fixtures.json` のバイト列の SHA-256 と配列の長さと突き合わせる。記述が無い・SHA が違う・本数が違う、のいずれも CNF-010（[ADR 0012](adr/0012-vim-engine-first-slice-and-oracle-fixtures.md) の決定 7・Issue #44）。
SHA はファイルのバイト列そのままで、改行は正規化しない（`.gitattributes` の `eol=lf` が正本）。Vim が要らないので CI でも回る（merge 直前の CI の `check` job が木の conformance を回す・#648。ローカルは `check.ps1`）。
**期待値そのものが本物の Vim の答えかは見ない**（それは Vim のある機械での `--regenerate` と QLT-013 の記録）。
`tests/vim/fixtures.json` と `tests/vim/wrap-fixtures.json` の `settings` に Vim の `list`（`nolist` `invlist` `listchars` `lcs` と Nib の `listspace`）を書いた行も CNF-010（`eng/conformance.py` の `fixture_list_settings_checks`）。Vim は Tab を `^I` の 2 桁で見せて桁を動かすが、Nib の `:set list` は印だけで桁を動かさないので、再生が落ちずに違う桁を比べるため（#2047 のレビュー R7・ADR 0193）。oracle のコードは生成物の入力（digest）なので変えず、fixture の元を読んで断る。

fixture の鍵の記法の表（`<Esc>` `<NL>` `<Space>` など）は `eng/vim-oracle.py` の `KEY_TABLE` の 1 つだけで、C++ の表 `src/core/VimKeyNames.hpp` はその生成物である（core に置き、fixture の再生と設定の `map` の行が同じ表を読む・ADR 0176）（[ADR 0054](adr/0054-fixture-key-notation-has-one-table.md)）。
保存されている `src/core/VimKeyNames.hpp` のバイト列が oracle の `key_names_header()` の出力と一致することも CNF-010 で見る。無い・違う、のいずれも CNF-010（最初に違う行を示す）。
Vim を要らずに全文を作り直せるので、SHA の 1 行ではなく全文の一致を見る。直すのは `python eng/vim-oracle.py --key-names` だけ。
表の検査（名前の重複・`<` で始まり `>` で終わる形・ある名前が別の名前の接頭辞にならない）は oracle が読み込むときに例外で止め、表に無い列挙子の名前は生成物のコンパイルが落とす。
Vim の大小の写像の表 `src/core/CaseMappingTable.hpp` も同じ形の生成物で、`eng/case-mapping.py` の `case_mapping_header()`（固定の Python の `unicodedata`）の出力との全文の一致を CNF-010 で見る（Issue #781・ADR 0015 決定 10 の追記）。直すのは `python eng/case-mapping.py --write` だけ。
Markdown プレビューの名前つきの実体参照の表 `src/core/MarkdownEntityTable.hpp` も同じ形の生成物で、`eng/markdown-entities.py` の `markdown_entities_header()`（固定の Python の `html.entities.html5` の末尾が `;` の名前・名前のバイト順）の出力との全文の一致を CNF-010 で見る（#1840）。直すのは `python eng/markdown-entities.py --write` だけ。
見出しの名札で消す字の表 `src/core/HeadingSlugTable.hpp` も同じ形の生成物で、`eng/heading-slug-table.py` の `heading_slug_table_header()`（`third_party/github-slugger/regex.js` の版 2.0.0 と SHA-256 を道具が照合してから読んだ閉区間）の出力との全文の一致を CNF-010 で見る（#1869・ADR 0151 の段 L3）。直すのは `python eng/heading-slug-table.py --write` だけ。
折り返す窓の fixture の生成物 `tests/vim/VimWrapFixtures.hpp` は、`eng/vim-wrap-oracle.py --regenerate` が先頭に書いた入力 3 つ（`wrap-fixtures.json`・測定のコード `eng/vim-wrap-oracle.py`・共有の oracle `eng/vim-oracle.py`）の SHA-256 の行を、木のファイルのバイト列の SHA-256 と突き合わせる。入力の表は `eng/conformance-rules.json` の `wrapFixtureProvenance` の 1 つで、生成器が自分で照合する口（`python eng/vim-wrap-oracle.py`）と同じ 3 つ。生成物が無い・行が無い・SHA が違う・入力が無い、のいずれも CNF-010（Issue #1431）。
Vim を起動しないので CI でも回る。共有の oracle も入力に数えるので、`eng/vim-oracle.py` を変える PR は折り返す窓の fixture も Vim のある機械で測り直す。
fixture の `settings` は生成物の行の最後の欄に載り、再生が窓の後・鍵の前に `:` の行として流し、Nib が受けない行は再生の試験が落ちる: **active**（CTest `nib_unit` / `nib_unit_scopes` の fixture の再生・載せない行は oracle の `NIB_FIXED_SETTINGS` の表だけ・ADR 0012 の追記・#1626）。

- 対応する規則: QLT-013 / ARC-012
- 機械強制: **active**（`eng/conformance.py`。正例・反例は `tests/conformance` がゲートで回る。正例は oracle の `header()` が書いた行と `key_names_header()` の出力、折り返す窓の生成器の `provenance()` の行をそのまま読ませる）

### CNF-011 — `fixtures.json` の整形

`tests/vim/fixtures.json` は次の 1 つの形でだけ保存する。`[` と `]` は単独行、fixture は **1 行 1 件**で行頭 2 空白、区切りは `,` と `:` だけ（後ろに空白を置かない）、
キーは `name` → `text` → `keys` → `settings`（**中身があるときだけ**。空の `[]` は書かない）→ `viewport`（あるときだけ。中は `visible_lines` → `first_visible` → `line` → `column`）の順、
非 ASCII は `\u` エスケープせず UTF-8 のまま、改行は LF で末尾は `]` ＋ 改行。1 行 1 件なので fixture を 1 件足すと差分が 1 行になり、衝突がその fixture の中に収まる。
形を決めるのは `eng/vim-oracle.py` の `canonical_fixtures_json` **1 か所だけ**で（ARC-001）、検査はその関数を呼んで「保存されているバイト列 == 解析結果の正準形」を比べ、違う最初の行を行番号つきで拒否する。
検査は直さない（QLT-004）。書き戻すのは `python -X utf8 eng/vim-oracle.py --format`（Vim を起動せず、生成行は `--reuse-ref` から逐語再利用し、reuse ref が同じ記録を持つことを確かめてから header の SHA 行だけ書き替える）と、
測定の前に同じ関数を通す `--regenerate` だけである。未知のキー・必須キーの欠落・壊れた JSON・不正な `viewport` も、黙って落とさずに CNF-011 として拒否する（Issue #98）。

- 対応する規則: QLT-013
- 機械強制: **active**（`eng/conformance.py` の `fixture_format_checks`。正例・反例は `tests/conformance` がゲートで回る。正例は oracle の `canonical_fixtures_json` が書いたバイト列をそのまま読ませる）

### CNF-012 — SDK が固定した署名（COM と callback）の印

C++ のソースの `// SDK-ABI:` を含む行ごとに次を確かめ、1 つでも外れたら CNF-012（CPP-019・[ADR 0076](adr/0076-sdk-fixed-com-signatures-are-a-permanent-boundary-rule.md)・Issue #299）。

- 行が `// SDK-ABI: <Interface>::<Method>` ちょうど（行頭から・空白 1 つ・末尾に何も無い）
- ファイルが `src/ui/win32/` か `src/adapters/win32/` か `tests/ui/` の下（`src/adapters/win32/` は 2026-12-08 に足した・ADR 0076 の追補・#1014）
- `<Interface>::<Method>` が `eng/sdk-abi-signatures.json` の表にある（callback は「SDK の構造体::関数ポインタの欄」の名前で載せる。2026-12-30 に `TASKDIALOGCONFIG::pfCallback` を足した・ADR 0076 の追補・#2553）
- 次の行が `// NOLINTNEXTLINE(readability-function-size)` ちょうど（ほかの check を混ぜない）
- その次の行で始まる定義が `<Class>::<Method>(` の形で、関数名が印の `Method` と同じ
- 本体が 6 行以内。定義の `{` の行の次から対応する `}` の行の前までを数え、空行とコメントも 1 行に数える。`{` と `}` の対応は字下げではなく、コメントと文字列を除いた括弧の数で取る

印が正しいときだけ、その次の `NOLINTNEXTLINE` は CNF-003 の waiver の要求から外れる。
**表の「SDK の引数の数」は機械では照合しない**（字句では署名の引数を数えられない）。ループと保持（キャッシュの操作）を書かないことも見ない。どちらもレビュー事項。
本体 6 行・入れ子 3 の上限で関数の長さと入れ子は越えられず、認知的複雑度の検査は抑制されないので、抑制が実際に効くのは引数の数だけになる（ADR 0076）。

- 対応する規則: CPP-019 / CPP-015
- 機械強制: **active**（`eng/conformance.py` の `sdk_abi_checks`。正例・反例は `tests/conformance` の `SdkAbiChecks` がゲートで回る。2026-10-06・Issue #299）

### CNF-013 — 取り込んだ外部コードの SHA-256

`third_party/` の下のファイルは上流のバイト列のまま置く（ADR 0003・[ADR 0151](adr/0151-md4c-vendored-as-third-party-target-with-digest-check.md)・Issue #764）。
どのバイト列を取り込んだかの記録は `eng/conformance-rules.json` の `thirdPartyDigests`（path → SHA-256）の 1 つで、`eng/conformance.py` の `third_party_digest_checks` が次を確かめる。1 つでも外れたら CNF-013。

- 表の各 path の **git の index の blob**（`git cat-file blob :<path>`）の SHA-256 が表の値と一致する。作業ツリーは読まない（改行の変換は checkout の設定で変わり、blob は変わらない。`.gitattributes` の `third_party/md4c/** -text` で両者を揃える）
- 表の path が index に無い
- `third_party/` の下に表に無いファイルがある（追跡外を含む）

値は LF の blob の値（ADR 0003 にある CRLF の作業ツリーの値ではない）。検査はファイルも表も直さない。上流を更新するときは ADR で版を改め、表を書き換える。

- 対応する規則: CNF-005 / ARC-002
- 機械強制: **active**（`eng/conformance.py` の `third_party_digest_checks`。正例・反例は `tests/conformance` の `ThirdPartyDigestChecks` がゲートで回る。2026-10-21・Issue #764）

🔴 **検出語は検査器のソースに直書きしない**（検査器が自分自身を違反として報告する。前例: xi-tools 初版で 7 件の自己検出）。
🔴 **テストソースは検査対象から外す**（テストは意図的な違反を書く場所）。


### CNF-014 — 翻訳単位の大きさ（ADR 0158）

`src/**/*.cpp` と `tests/**/*.cpp` は 3,000 行以下に保つ（[ADR 0158](adr/0158-split-editor-controller-and-vim-step-by-meaning-without-behavior-change.md)・Issue #992）。超えたファイルを直す道は ADR 0158 の群の表に 1 行足して分けること。`eng/conformance.py` の `translation_unit_size_checks` が git の一覧（追跡と、無視されない未追跡）の `src/` と `tests/` の `.cpp` の行数を数え、3,000 を超えたら `CNF-014: <path>: <行数> lines > 3000`。`third_party/` と header は数えない。

- 機械強制: **active**（正例・反例は `tests/conformance` の `TranslationUnitSizeChecks` がゲートで回る。2026-10-28・Issue #992・PR #1053。分けた直後の最大は `EditorWindow.cpp` の 2,906 行）

### CNF-015 — 機能の表のベンチの実在と測った数字の一致（ADR 0170）

core の `feature_costs` の表（`src/core/FeatureCosts.hpp`）の測った行（`bench` が空でない行）について、`eng/conformance.py` の `feature_cost_checks` が次を確かめる（[ADR 0170](adr/0170-settings-modal-lists-features-with-measured-speed-cost-tiers.md) の決定 2・7・2026-11-18 の追補 3・Issue #1016 / #1828）。(1) `bench` が `eng/measure-speed.py` の `OPTIONAL_BENCHES` に在る（script は実行せず、module の代入を `ast` で辿る）。(2) `docs/quality/feature-costs.md` の表の「機能・ベンチ・1 打鍵の増分 µs」の 3 列の行の集合が、表の測った行の `name` `bench` `single_key_delta_us` の集合と同じ。(3) 読めた表の行の数が `std::array<FeatureCost, N>` の N と同じ（行の形が変わって読めない行を見落とさない）。外れたら `CNF-015: <path>: …`。

- 機械強制: **active**（正例・反例は `tests/conformance` の `FeatureCostChecks`。2026-11-18・Issue #1828）。守れていない部分: 数字が品質の記録（出典の文書）の値と同じかは見ない（写すときのレビュー事項）・表の行の機能が段の印を持つべきか（測ったのに `bench` を空にした行）は見ない

### CNF-016 — 画面の文のリテラルは文の表の外に書かない（ADR 0123）

画面の文は `core::UiMessage` の文の表から `ui_text` で引く（[ADR 0123](adr/0123-ui-language-is-a-versioned-setting.md) の 2026-11-13 の追補の決定 4・12・Issue #1019）。`eng/conformance.py` が 3 つを確かめる。(1) `ui_text_literal_checks`: `src/**/*.cpp` `*.hpp` の文字列リテラルと文字リテラル（`"…"` `u8"…"` `L"…"` `R"(…)"`・コメントは数えない）の中のひらがな・カタカナ・CJK 統合漢字・半角カタカナを数え、`eng/conformance-rules.json` の `uiTextLiteralAllowedPaths`（日本語と中国語の列・読みの表 `OperationReadings.hpp`・言語の自称 `DisplayLanguageNames.cpp`・「解読」の乱れた字の表 `DecodeNoise.hpp`（ADR 0203 の段 3 の追補 7））の外にあれば `CNF-016: <path>: line N: Japanese or Chinese text in a string literal; …`。`tests/` は数えない。英語の列は許した場所に入れない。(2) `enum_table_checks`: `enumTables` の各表について、enum の列挙子の列と、数の名指し（`<数> = std::to_underlying(<enum>::<最後>) + 1U` か、それを返す関数）が最後の列挙子であることと、表の行の数と順を比べる（C++ の `static_assert` は、最後の値の後ろに値だけを足して行を書かない形を通すため・V-1598 の A-M1）。表は `UiMessage`（`src/core/UiMessage.hpp`・`ui_message_count`・3 列）と `EditorOperation`（`src/core/EditorOperation.hpp`・`OperationTexts.cpp` の `operation_count`・`operation_texts` と `operation_readings`・#1790 で網羅の switch が関数の長さの上限を超えたため・ADR 0078 の追補の 8）。(3) `key_wording_checks`: 日本語の列 `UiTextsJapanese.hpp` の文字列リテラルと日本語の手引き `docs/manual/ja/*.md` に、キーボードのキーの意味の「鍵」が無いことを見る（「キー」と書く・「打鍵」は数えない・コメントとほかの文書は読まない・D187・#2508）。画面に出る英語の直書きは機械では見分けられないので、棚卸しの表と独立レビューで守る。

- 機械強制: **active**（正例・反例は `tests/conformance` の `UiTextChecks` がゲートで回る。2026-11-13・Issue #1602）

### CNF-017 — XAudio2 の callback を登録しない（ADR 0211）

`src/` のコード（コメントと文字列を除く）に `RegisterForCallbacks` `IXAudio2EngineCallback` `IXAudio2VoiceCallback` の名前があれば CNF-017（正本は `eng/conformance-rules.json` の `audioCallbackNames`・[ADR 0211](adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) の決定 2）。callback は XAudio2 の処理スレッドで走るので、登録した時点で Nib のコードが 3 本目のスレッドに乗る。そのスレッドは OS の部品の中で作られ、`eng/symbols.py` には見えない。

- 対応する規則: CPP-013 / ARC-003
- 機械強制: **active**（正例・反例は `tests/conformance` がゲートで回る。#2505）。名前だけを見るので、別の OS の音の部品の callback は見ない（レビュー事項）

### CNF-018 — exe に埋める音のバイト列と過不足（ADR 0211）

タイプライターの音の WAV は `src/adapters/win32/sounds` に置き、記録は `eng/conformance-rules.json` の `typingSoundDigests`（path → SHA-256）の 1 つ（[ADR 0211](adr/0211-typing-sounds-are-cued-by-the-application-and-played-after-the-frame.md) の決定 7）。`eng/conformance.py` の `typing_sound_checks` が次を確かめる。1 つでも外れたら CNF-018。

- 記録の各 path の **git の index の blob** の SHA-256 が記録と一致する（CNF-013 と同じく作業ツリーは読まない）
- 記録・フォルダの中身・`TypingSounds.rc` の RCDATA の行・`EmbeddedTypingSounds.cpp` の名前の表が、`TypingSoundKind` の全部の値 × 6 つの音（打鍵 4・消し・改行）とちょうど同じ
- 製品の `src/app/NeNeNib.rc` が `TypingSounds.rc` を取り込み、`src/app/Main.cpp` の `sound_source` が `embedded_typing_sounds` を渡している。コメントの中と `#if` の中の行は、無い物として数える

音を作り直す `eng/render-typing-sounds.py` は numpy が要り、numpy の版が違うとバイト単位の一致を保証できないので、ゲートと CI では流さない。埋めた音が読めて形の条件に合う事は CTest `nib_adapters_typing_sound` が見る。

- 対応する規則: CNF-013 / CPP-002
- 機械強制: **active**（正例・反例は `tests/conformance` の `TypingSoundChecks` がゲートで回る。#2515）

---

## 3. 強制マトリクス

規範の各規則が、いまどの層で守られているか。**この表が実装と食い違ったら merge を止める。**
CNF-006 が「本文に定義があるのにここに行が無い」を拒否する。

| 規則 | 状態 | 機械強制の実体 |
| --- | --- | --- |
| ARC-001 | planned | レビュー事項（CNF-001 が温床を減らす） |
| ARC-002 | active | eng/targets.cmake（configure で宣言外の依存と OS ライブラリを拒否）＋ eng/conformance.py --build-dir（File API の実グラフ・include）。対象は `eng/architecture.json` の全モジュール |
| ARC-003 | active | eng/symbols.py --require core application（llvm-nm ＋ eng/symbol-allowlist.json・third_party の定義で解決するのは `eng/architecture.json` の `exports` の名指しの API だけ・#772）＋ 字句検査。CI の `build-and-test` でも active（Release の .lib・ADR 0136 の決定 7） |
| ARC-004 | planned | |
| ARC-005 | active | clang-tidy cppcoreguidelines-avoid-non-const-global-variables（可変グローバルのみ・eng/prove-gates.py の反例）。区画の意味はレビュー |
| ARC-006 | planned | |
| ARC-007 | active | eng/symbols.py の nondeterministic 分類（src/adapters/win32 だけ対象外）＋ 字句検査 |
| ARC-008 | planned | レビュー事項 |
| ARC-009 | planned | |
| ARC-010 | active | `[[nodiscard]]`＋`-Wunused-result`（eng/prove-gates.py の反例）。`[[nodiscard]]` を付けたかと失敗の意味分類はレビュー |
| ARC-011 | planned | |
| ARC-012 | 不能 | QLT-010 の手続き |
| CPP-001 | planned | |
| CPP-002 | active | clang-cl `-Wswitch-enum` / `-Wcovered-switch-default`（eng/prove-gates.py の反例 2 本・ADR 0187）。`if` / `else` の分類はレビュー |
| CPP-003 | active | `-Wold-style-cast`・clang-tidy cppcoreguidelines-pro-type-const-cast（eng/prove-gates.py の反例）。misc-non-private-member-variables はメソッドを持つ型だけで反例は未登録、メソッドの無い aggregate と `mutable` は通る（`mutable` の例外は adapters の同期原始だけ・ADR 0187） |
| CPP-004 | active | `-Wzero-as-null-pointer-constant`・clang-tidy clang-analyzer-core.NullDereference / bugprone-unchecked-optional-access（`value()`）（eng/prove-gates.py の反例）。optional の `*` は落ちない（MSVC STL の穴・字句検査は planned）。`-Wuninitialized` は反例未登録 |
| CPP-005 | active | `[[nodiscard]]`＋`-Wunused-result`（eng/prove-gates.py の反例）。結果型の選択と `catch` の広さはレビュー |
| CPP-006 | planned | |
| CPP-007 | planned | 非公開コンストラクタ。`malloc` は許可シンボル外 |
| CPP-008 | planned | |
| CPP-009 | active | clang-tidy cppcoreguidelines-pro-type-reinterpret-cast（eng/prove-gates.py の反例）・抑制の `#pragma` は CNF-003（`#pragma once` は禁じない・ADR 0187）。そのほかの言語マジックの字句検査は planned |
| CPP-010 | active | CNF-001（`tests/conformance` の `test_cnf001_*` 5 件・#571）。「常に禁止」の語だけ。文脈次第の語とマクロで生成した名前はレビュー |
| CPP-011 | active | CNF-002（`tests/conformance` の `test_cnf002_*` 6 件・#571）。無名名前空間の `struct` は字句検査が名前空間として数えるが専用の反例は無い。テンプレート等の完全な分類は未完了 |
| CPP-012 | active | clang-tidy readability-function-size / readability-function-cognitive-complexity（eng/prove-gates.py の引数の数の反例・ADR 0187）。行数・入れ子・複雑度の反例は未登録 |
| CPP-013 | active | eng/symbols.py の concurrency 分類（core / application の実ライブラリ）＋ CNF-009 |
| CPP-014 | planned | eng/symbols.py（setlocale / locale） |
| CPP-015 | active | CNF-003 ＋ CNF-004（`tests/conformance` の `test_cnf003_*` 6 件・`test_cnf004_*` 6 件・#571）。waiver の理由と解除条件の妥当性はレビュー |
| CPP-016 | active | `-Werror=vla-cxx-extension`・clang-tidy clang-analyzer-cplusplus.NewDeleteLeaks / bugprone-use-after-move（eng/prove-gates.py の反例）。ASan / UBSan は Debug に結線済みだが反例は未登録。所有と借用の型はレビュー |
| CPP-017 | planned | platformLibraries（GDI を結べない） |
| CPP-018 | active | clang-cl の target feature 検査（eng/prove-gates.py の反例）＋ CNF-009（ADR 0187）。fallback の存在はレビュー。いまは SIMD の実装が 0 件 |
| CPP-019 | active | CNF-012（`tests/conformance` の反例・ADR 0187。表の引数の数とループ・保持はレビュー事項） |
| GIT-001 | planned | PR テンプレート＋CI（`Closes #N`） |
| GIT-002 | planned | ruleset＋CI（head ブランチ名） |
| GIT-003 | active | `.githooks/commit-msg` → eng/validate-commit-message.ps1 → eng/git-conventions.py ＋ CI の eng/validate-git.ps1（全コミットと PR タイトル）・tests/conformance の GitChecks |
| GIT-004 | planned | PR テンプレート＋ruleset（squash・まとめ枝だけ rebase・ADR 0021 追補） |
| QLT-001 | planned | check.ps1 の全件明示指定。検証選択の妥当性はレビュー |
| QLT-002 | active | clang-cl・clang-tidy・clang-format と実ツール反例（eng/prove-gates.py） |
| QLT-003 | active | CNF-005（`tests/conformance` の `test_cnf005_*` 4 件・#571）。CI の check job でも木を検査（#648）。任意のスクリプトによる迂回は網羅しない |
| QLT-004 | active | clang-format --dry-run --Werror（`eng/format-check.ps1`・check.ps1 と CI の `build-and-test` job でも・#1057） |
| QLT-005 | planned | |
| QLT-006 | planned | |
| QLT-007 | planned | eng/prove-gates.py が 33 本の実ツールの反例を回す（#516・#571）。merge 直前の CI の `check` job が `eng/test-conformance.py` を回す（#568）。新しいゲートに証明を要求する機械は無い（レビュー事項） |
| QLT-008 | planned | レビュー事項 |
| QLT-009 | active | LLVM 計装・llvm-cov・eng/coverage.py（分岐 90%・反例・旗は compile_commands.json から・#1921）。2026-11-14〜11-24 は判定していない。#2013 の試験で 90.43 %（PR #2030 の計測・2026-11-24・main `a6b20294` を取り込んだ形・application 単独は 87.69 %）で合格 |
| QLT-010 | 不能 | PR の手続き |
| QLT-011 | active | eng/toolchain.ps1 ＋ eng/tool-versions.json（eng/prove-gates.py の反例・#571）。照合は cmake・ninja・LLVM・python・PowerShell の下限。msvcToolset は `-vcvars_ver` に渡すだけで実際の版と照合する反例は無い・vim は `tool-versions.json` にあるが照合しない（oracle は版を生成物に書くだけ）・Windows SDK は固定しない・取り込み依存（md4c）は SHA-256 を CNF-013 が照合し、上流の tag との照合は無い |
| QLT-012 | active | validate-git.ps1 / git-conventions.py の検証記録確認 ＋ merge-pr.py → check.yml の build-and-test（PR の最終 HEAD の Release ビルドと ctest・ADR 0136・run 38816724375 を gate-proofs 1-f に引用）。結果の真偽・再利用条件・GitHub UI の直接 merge はレビュー |
| QLT-013 | planned | |
| QLT-014 | active | eng/measure-speed.py / eng/perf-reference.json / eng/check.ps1 / eng/prove-gates.py。施主の実機の指紋で判定（必要な変更で選んで実行・`-Full` の明示実行）。merge 直前の CI（`check` / `build-and-test`）はベンチを回さず（ADR 0021 / 0136）、CI の指紋 `e7a87d5b` の基準値は記録として残る。打鍵 2 本（floor 2 ms に飲まれる）は planned（ADR 0016） |
| CNF-001 | active | eng/conformance.py / tests/conformance |
| CNF-002 | active | eng/conformance.py / tests/conformance |
| CNF-003 | active | eng/conformance.py / tests/conformance |
| CNF-004 | active | eng/conformance.py / tests/conformance |
| CNF-005 | active | eng/conformance.py / tests/conformance。CI の check job でも木を検査（#648） |
| CNF-006 | active | eng/conformance.py / tests/conformance |
| CNF-007 | active | eng/conformance.py / tests/conformance |
| CNF-008 | active | eng/conformance.py / tests/conformance |
| CNF-009 | active | eng/conformance.py / tests/conformance |
| CNF-010 | active | eng/conformance.py / tests/conformance（鍵の記法の生成物 `src/core/VimKeyNames.hpp` は eng/vim-oracle.py の `key_names_header` と全文一致・ADR 0054。折り返す窓の生成物 `tests/vim/VimWrapFixtures.hpp` は入力 3 つの SHA-256 の行と一致・#1431。実体参照の表 `src/core/MarkdownEntityTable.hpp` は eng/markdown-entities.py の `markdown_entities_header` と全文一致・#1840。見出しの名札の表 `src/core/HeadingSlugTable.hpp` は eng/heading-slug-table.py の `heading_slug_table_header` と全文一致・#1869） |
| CNF-011 | active | eng/conformance.py / tests/conformance（整形の正本は eng/vim-oracle.py の `canonical_fixtures_json` 1 か所） |
| CNF-012 | active | eng/conformance.py / tests/conformance（表は eng/sdk-abi-signatures.json の 1 つ・引数の数は照合しない） |
| CNF-013 | active | eng/conformance.py / tests/conformance（表は eng/conformance-rules.json の `thirdPartyDigests` の 1 つ・照合は git の index の blob） |
| CNF-014 | active | eng/conformance.py / tests/conformance（ADR 0158・3,000 行・PR #1053） |
| CNF-015 | active | eng/conformance.py の `feature_cost_checks`（ADR 0170・`tests/conformance` の反例・#1828） |
| CNF-016 | active | eng/conformance.py / tests/conformance（ADR 0123 の 2026-11-13 の追補・許した場所と表の在りかは eng/conformance-rules.json・#1602） |
| CNF-017 | active | eng/conformance.py の `audio_callback_checks` / tests/conformance（ADR 0211・名前の表は eng/conformance-rules.json・#2505） |
| CNF-018 | active | eng/conformance.py の `typing_sound_checks` / tests/conformance（ADR 0211・記録は eng/conformance-rules.json の `typingSoundDigests`・照合は git の index の blob・#2515） |

---

## 4. 選択できる検査（全件は `eng/check.ps1 -Full -Reason <理由>`）

下表は検査の一覧であり、毎回全部を実行する指示ではない。関連する target / test / 検査関数を既存の引数で指定する。
例: 文書整合は `eng/conformance.py` の `document_checks`、中核は `cmake --build build --target nib_tests` と `ctest --test-dir build -R '^nib_unit' --output-on-failure`（`nib_unit` は既定実行・`nib_unit_scopes` は名指しの scope を全部回す `nib_tests --every-scope`。名指しの scope にしかない検査も CTest で回る: **active**・ADR 0042 の追補・#1324）、
検証ツールは `python -m unittest discover -s tests/conformance -p '<該当テスト>.py'`。全件が必要なときだけ上記の明示指定を使う。

| 層 | 目的 | 実体 |
| --- | --- | --- |
| コンパイル | 型安全・網羅性・警告ゼロ | clang-cl（C++23）・`eng/targets.cmake` の警告集合 |
| 整形 | 文字列としての正本 | clang-format / .clang-format |
| API 禁止 | 時刻・乱数・環境・OS import・並行性・宣言外の外部シンボル | `eng/symbols.py --require core application`（`llvm-nm` ＋ `eng/symbol-allowlist.json`。アーカイブ内と宣言済み依存で解決してから照合）。字句検査は補助 |
| 静的解析 | null 逆参照・未初期化・new/delete・optional・キャスト・可変グローバル・複雑度 | clang-tidy / .clang-tidy |
| アーキテクチャ | 宣言グラフ・実ターゲット・ソース所有 | targets.cmake / architecture.json / CMake File API |
| 規約検査 | NeNe Nib 固有 | `eng/conformance.py` |
| 検査自身のテスト | 規約検査・シンボル検査・カバレッジ判定・実ツールの正例・反例 | unittest / eng/prove-gates.py |
| 単体テスト | C++23 基盤のスモークと中核の振る舞い | CTest / tests/build・tests/unit（ASan / UBSan 付き・`-fno-sanitize-recover=all`。OS 資源と表示は使わない） |
| 描画の保持の契約 | 字体選択の保持（鍵・上限・OS の失敗）と字形の保持（棄却・画面外・画素の一致）を窓を作らずに | CTest `nib_window` / tests/ui（DirectWrite の factory と WIC のソフトウェアの描画先まで。フォントに依る検査は環境依存で、測れないときは 1 行言って数えない・ADR 0077） |
| プレビューの見た目の確かめ | Markdown プレビューの描画（案 B・D62）を設計席が画で見る。合否は判定しない | `nib_preview_capture`（tests/preview・WIC の bitmap に製品と同じ `PreviewPainter` で描いて PNG に落とす・CTest に登録しない・ADR 0151 の決定 18・#784） |
| probe の正しさ | 窓なしの固定 workload（`nib_perf_probes`）の期待値のずれ | **active**: CTest `nib_probe_expectations_1` `nib_probe_expectations_2`（`nib_perf_probes --expectations 1/2` と `2/2`・外した表を除く workload を並びの位置の交互で 2 組に分け、それぞれ warmup 1 回の結果を表の期待と照合・時間は測らない・どの workload もちょうど 1 組に入ることは `parts_cover_once` が流す前に数える・各 `TIMEOUT 60`・#2284・Debug で 60 秒に収まらない workload は `tests/performance/ProbeMain.cpp` の表で名指しで外す・CI の ctest も回す・#1604）と `eng/probe-smoke.ps1`（外した分を含む全 workload を warmup 1 + sample 1 で流し非 0 を落とす・`-Full` だけが回す・ADR 0082 の追補・#690） |
| 1 打鍵の確保の上限 | 1 打鍵の道（通常・1,000 行の中ほど・Vim の INSERT・診断 100 件・分割の別文書）と打鍵の後の frame の、ヒープの確保の回数と byte の和の増加 | **active**（Debug と Release）: `nib_perf_probes` の `keystroke-allocations-*` 5 本と `frame-allocations-after-key-1000-lines`（暖機 8 打鍵の後の 64 打鍵の合計を数える・Debug の 6 本で約 0.7 秒・Debug は ASan の確保の hook・Release は置き換えた `operator new`）が上限の表 `tests/performance/KeystrokeAllocationBudgets.hpp` を越えると `ProbeFailure::over_budget` を返し、CTest `nib_probe_expectations` が落ちる（手元の Debug と CI の Release の ctest の両方・2 つの構成の値は同じで 3 回とも同じ・#2276）。上限は実測の値そのもの（決定的なので余裕 0）。増やす差分は PR に理由を書いて表を上げ、減ったとき（標準エラーの `below budget`）は同じ PR で表を下げる。数えるのは確保だけで、move と時間は見ない（#2269 の `EditorState` の move は回数を変えない・それは `--pair` が見る） |
| カバレッジ | 中核の検証密度 | `eng/coverage.py` / `eng/coverage-policy.json`。測定ビルドで LLVM の実分岐を 90% 以上要求 |
| 速さ | 既定の 8 本のベンチ（`measure-speed.py` の `BENCHES`）の退行 | `eng/measure-speed.py --check`（一致する指紋の基準値で比較。必要な変更で選んで実行・QLT-014） |
| 依存 | 道具の版と実行時依存 0 | tool-versions.json / architecture.json / `/MT`（R1） |

---

## 5. マージゲート

`main` は次を必須とする。

- Pull Request 経由であること
- 必要な差分確認と根拠がPRにあること。文書のみなら差分・必要な目視でよく、CIは不要。それ以外は正典の統合道具がマージ直前に起動したCIの成功を確認すること
- 生成物のドリフトが無いこと（作業ツリーが汚れないこと）
- 期限切れ waiver が無いこと
- 未解決のレビュー指摘が無いこと
- squash merge（レビュー済みの PR を 1 PR = 1 commit で積んだまとめ枝だけ rebase merge・[ADR 0021 追補](adr/0021-diff-scoped-verification-and-result-reuse.md)・#1220）

`main` への直接 push・force push・ブランチ削除は禁止する。

main rulesetに全PR共通のrequired status checkを置かない（#430・ADR 0118）。PR必須・squash（まとめ枝は rebase）・削除/force push禁止は維持し、対象別CI判定は`eng/merge-pr.py`に集約する。

🔴 **リポジトリ設定（ruleset）を適用したら、その事実を [quality/gate-proofs.md](quality/gate-proofs.md) に記録する。**
**設定していないものを「必須になっている」と書かない。**
