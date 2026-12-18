# ADR 0136 — マージ直前の CI は製品と単体テストを Release でビルドして回す

- 状態: 受理（設計席 2026-10-16 の提案。実装は #514。初回の run 38816724375 が通り、QLT-012 が引用している・状態の欄は 2026-11-15 の #1716 で直した）
- 日付: 2026-10-16
- Issue: #514（施主決定 D46・外部講評 2026-10-15）
- 規則: QLT-001 / QLT-002 / QLT-007 / QLT-012 / QLT-014、ADR 0016 / 0021 / 0118

## 文脈

CI の中身は Git 規約・検証記録・差分空白の確認だけで（ADR 0118）、製品のビルドと単体テストは実機の `eng/check.ps1` と PR の検証記録に頼っている。外部講評は「AI が書いた物を AI の検証記録で通す」構造の一番弱い所と指摘し、施主は D46 で「CI で製品をビルドし単体テストを回す。速さのベンチは実機のまま。差分検証の方針は変えず、PR の最終 HEAD の機械の裏付けを足す」と決めた。`measure-speed.yml` が `windows-2022` の runner で `eng/build-release.ps1` の Release を作れることは実測済み（ADR 0016 / 0062）。

## 決定

1. **`check.yml` に job `build-and-test` を足す。** 既存の `check` job と並列に、同じ `inputs.expected_head` を checkout する。起動の契機は今日どおり `eng/merge-pr.py --execute` の `workflow_dispatch` だけで、文書のみの PR では起動しない（ADR 0118）。`check` job は規約と記録に加えて、その前の step で `python eng/test-conformance.py`（conformance の自己テスト・約 12 秒）も回す。#554 のような契約の遅れを merge 前に止めるため（#568）。自己テストの直後の step「Conformance (tree)」で `python eng/conformance.py`（build dir 無しの字句と名前の検査・数秒）も回し、木の違反で job を落とす（#648。PR #645 は自己テストが通ったまま CNF-005 の違反を main へ入れた）。
2. **構成は Release 1 つ。** `check.ps1` の Release の段と同じ `cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release` で configure し、`cmake --build build-release`（全 target・製品と試験の実行ファイル）→ `ctest --test-dir build-release --output-on-failure --no-tests=error`。警告集合と clang-tidy は Release にも同じものが掛かる（`CMAKE_CXX_CLANG_TIDY` は構成を問わない）ので、迂回路にならない。
3. **Debug（ASan / UBSan）の全件と速さは CI に載せない。** Debug は実機の `check.ps1` の範囲のまま、速さは QLT-014 のとおり実機で測る。CI の `build-and-test` は「PR の最終 HEAD が製品としてビルドでき、単体テストが通る」ことの機械の裏付けであって、検証記録（QLT-012）の代わりではない。
4. **`merge-pr.py` は変えない。** run の conclusion は全 job を含むので、どちらかの job が落ちれば統合は止まる。失敗を自動で再試行しない（ADR 0118）。timeout は job ごと（`check` 5 分のまま・`build-and-test` 45 分）。
5. **道具の版は今日の経路で照合する。** `eng/tool-versions.json` の Python と、`toolchain.ps1` が固定する clang-cl（`measure-speed.yml` と同じ）。runner の道具が版と違えば configure で落ちる。
6. **規則の表記は証明を足してから直す。** QLT-007 / QLT-012 の「機械強制」の行は、初回の run（run ID・所要時間）を gate-proofs に引用した commit で active に直す（D49・ADR 0001）。

7. **追補（2026-10-28・#1024）: リンカのシンボルの検査も `build-and-test` で回す。** Release のビルドの直後の step「Linker symbols」で `python eng/symbols.py --build-dir build-release --require core application` を回し、許可の外の未定義シンボルで job を落とす。`symbols.py` は CMake File API の返答から .lib を探すので、configure の step が先に `build-release/.cmake/api/v1/query/codemodel-v2` を置く（`check.ps1` と同じ形）。Release の .lib でも Debug と同じ違反が出ることを手元で確かめた（直す前の main `cb612530` で両方とも `?_Xbad_function_call@std@@YAXXZ` の 1 件・直した後は両方 0）。経緯: #972 が application に `std::function` を持ち込み ARC-003 の違反になったのに、検査が `check.ps1` の中だけで CI は緑のまま main に入った（#1023）。

8. **追補（2026-10-30・#1057）: 整形の検査（QLT-004）も `build-and-test` で回す。** 検査の本体を `eng/format-check.ps1` の 1 本に移し（`git ls-files` の C++ を `third_party/` を除いて `clang-format --dry-run --Werror --style=file:` で照らし、落ちたファイル名を出して非 0）、`eng/check.ps1` と `build-and-test` の step「Formatting (QLT-004)」（configure の前）の両方から呼ぶ。clang-format は clang-cl と同じ VS の LLVM（19.1.5）から来て、版は `toolchain.ps1` が照合する（runner でも照合が通っていることは run 40904129822 の configure の step で確かめた）。`check` job は 5 分の上限で toolchain を読まないので足さない。経緯: #1073 の分割の前の `EditorWindow.cpp` に整形の差分が 2 か所あったまま main にあった。検査が `check.ps1` の手元だけで、merge の直前の CI が見ていなかった。

## 却下した選択肢

- Debug 構成を CI で回す: ASan / UBSan ＋ clang-tidy の全件は 4 core の runner で長く、合図の 45 分に収まる保証が無い。Debug は実機の gate が守る。
- 別の workflow にする: `merge-pr.py` が 2 本の run を起動・照合する形になり、ADR 0118 の「1 つの run の conclusion」が崩れる。
- required status check に戻す: ADR 0118 が文書免除のために外した。
- `build-release.ps1` で製品だけ作る: 試験の実行ファイルを作らないので単体テストが回らない。配布用の記録（SHA-256・所要時間）は配布の道の持ち物のまま。

## 検証

- この PR 自身の merge の手動実行（`merge-pr.py --execute`）で 2 job が緑。`gh run view <id> --json jobs` の job 名・所要時間を記録に残す。
- 製品の動作は変えないので、実機の製品試験は不要（QLT-012）。

## 限界

- CI の成功は製品の動作・検証記録の真実性を保証しない（ADR 0118 と同じ）。
- runner の GPU は WARP 相当で、`nib_window` のような窓を作る試験は runner の desktop で動く前提。動かなければその試験だけ CI で外す ADR を別に書く（黙って外さない）。

## 追補（2026-11-16・#1752）: job の上限と道具の待ちを 90 分に上げる

`build-and-test` の「Build all Release targets」は、この ADR を書いたとき 7〜11 分だった。2026-11 には 25〜44 分かかる（run 43704085729 = 25 分・43568791652 = 39 分・43679717232 = 40 分。同じ木でも runner で 1.6 倍振れる）。2026-11-16 のまとめ枝 36（PR #1750・run 43773858443）は 44 分走って job の上限 45 分で cancelled になった（668 個中 622 個・失敗ではない）。

- `check.yml` の `build-and-test` の `timeout-minutes` を 45 → 90、`eng/merge-pr.py` の `WATCH_SECONDS` を 2700 → 5400（同じ値）。**検査の中身・閾値・除外・重大度は変えない**（QLT-010 が守るのはそちらで、ここで変えるのは待つ時間だけ）。
- 却下した選択肢の「Debug 構成を CI で回す」の理由にある「合図の 45 分」は、この追補で 90 分に読み替える（Debug を回さない判断は変えない）。
- 時間が伸びた内訳を調べて縮めるのは別の Issue（#1753）。上限を上げ続けて済ませない。

## 追補（2026-12-18・#2390）: job の上限と道具の待ちを 180 分に上げる

1 か月で「Build all Release targets」は 67〜89 分になった（2026-12-18 の run 50223798152 = 67 分・50243313312 = 77 分・50256678764 = 89 分で job の上限に届いて cancelled・1102 個のうち 1065 個まで進んでいた・失敗した検査は無い）。3 本は続いたまとめ枝（60・61・61 に試験 1 ファイルの直し）で、木の差より runner の振れが大きい。

- `check.yml` の `build-and-test` の `timeout-minutes` を 90 → 180、`eng/merge-pr.py` の `WATCH_SECONDS` を 5400 → 10800（同じ値）。**検査の中身・閾値・除外・重大度は変えない**（2026-11-16 の追補と同じく、変えるのは待つ時間だけ）。
- 上の追補の「90 分」は、この追補で 180 分に読み替える。
- 上限を 2 回上げた。次に届く前に時間を縮める（#1753 の続き）。merge の直前の CI が 1 時間を超えると、まとめ枝を 1 日に出せる回数が減り、直しの 1 往復が 3 時間になる。

## 追補（2026-12-18・#2393）: clang-tidy を別の job（3 shard）に分けて並べる

「Build all Release targets」の時間の約 75〜78% は clang-tidy だった（#1753 の実験・windows-2022・枝 `ci/1753-ci-time-experiment`・run [50285924958](https://github.com/hideyukiMORI/nene-nib/actions/runs/50285924958) と [50289101274](https://github.com/hideyukiMORI/nene-nib/actions/runs/50289101274)）。

| 形 | 実測（分） |
|---|---|
| 今の形（co-compile の tidy つき全 target ＋ symbols ＋ ctest） | ビルド 67.9・job 70.2 |
| tidy なしのビルド ＋ symbols ＋ ctest | ビルド 15.6〜19.4・job 16.9〜21.1 |
| tidy の行だけ 3 shard | 12.2 / 15.7 / 16.6（job 最大 17.2）・CPU 合計 10,534 秒 |
| target の群で 2 job（tidy つき） | 63.5 と 44.7 |

決定:

1. **CMake に option `NENENIB_CLANG_TIDY` を 1 つ足す（既定はオン＝今と同じ）。** オフにするのは `check.yml` の `build-and-test` の configure だけ。手元の configure（`eng/check.ps1` の Debug と Release・`eng/build-release.ps1`・`eng/prove-gates.py`・`eng/protected-diff.py`）と `tidy` の job はオンを明示する（option は CMakeCache に残るので、オフで作った build dir を使い回しても tidy が抜けないように）。手元では今までどおりコンパイルと同時に掛ける。
2. **`check.yml` に job `tidy`（matrix 3 shard）を足す。** 手元と同じ configure（option の既定のオン）の build dir から、`eng/tidy-shards.py` が `ninja -t commands` の co-compile の行（`cmake -E __run_co_compile --tidy=<list> --source=<src> -- <compile>`）を全部拾い、CMake の HandleTidy と同じ形 `<list…> <src> -- <compile>` で clang-tidy を起こす。分け方は行の文字列の整列順位の剰余（純関数）。shard の数は matrix の並びの 1 か所で、道具には `strategy.job-index` と `job-total` を渡す。各 shard は全体の本数・整列した全行の SHA-256・自分の本数をログに出す（3 つの job の configure が同じ集合だった事を run の記録で照合できる）。
3. **決定 2 の「同じ命令」は「同じ行の集合」に読み替える。** 翻訳単位 × 引数・`.clang-tidy`・tidy の引数（`--extra-arg` と CMake が足す `--extra-arg-before=--driver-mode=cl`）は CMake が書いた行そのもの。実験の 2 回とも、shard の和は全 1057 行で重複も欠けも無く、行の compile の部分は tidy なしの configure の C++ のコンパイル行 1057 本と文字列で一致した。`ToolchainSmoke.cpp` に `reinterpret_cast` を植えると、その行は `cppcoreguidelines-pro-type-reinterpret-cast` で非 0 を返した（run 50289101274 の job `tidy-negative`）。
4. **守りは道具の自己試験と workflow の契約の試験。** `tests/conformance/test_tidy_shards.py` が守るのは道具の性質: 同じ行の集合なら shard の和が全部で重複が無い（ninja の出した順に依らない）・行が 0 本・co-compile の行の形が読めない・ninja が落ちる・tidy の process が起きない・worker が例外を出す・tidy が非 0、のどれでも道具が非 0・引用符と空白を含む `--tidy` の往復・全行の SHA-256 が順に依らない。`tests/conformance/test_verification_policy.py` が守るのは置き方: 既定がオン・オフの字は `eng/` と `.github/workflows/` の中で `check.yml` の `build-and-test` の 1 か所だけ・手元の configure と `tidy` の job はオンを明示・`tidy` の job は `fail-fast: false` で `continue-on-error` と `if:` を持たない。3 つの job が同じ集合を見た事は試験では守れず、各 shard のログの本数と SHA-256 で run ごとに照合できる形にする。shard の和を照合する job は足さない（`actions/download-artifact` の新しい pin が要る）。所見で落ちることを毎回確かめる job も入れない。
5. 同じソースが複数の target に出る 24 行（`tests/adapters/TemporaryTestDirectory.cpp` など）は、今と同じ集合のまま 1 行ずつ回す。
6. `eng/merge-pr.py` と `WATCH_SECONDS` は変えない。run の conclusion は全 job を含む（決定 4）。tidy が落ちてもビルドと試験は止まらずに走り切り、run は失敗になる（今は tidy の失敗でビルドが止まる。結論は同じ）。

上限との関係: 2026-11-16（45 → 90 分）と 2026-12-18・#2390（90 → 180 分）の追補で上げた上限は、この追補では下げない。入った後の実績を見てから別の Issue で下げる。

却下した選択肢:

- target の群で `build-and-test` を 2 job に分ける（tidy つき）: 実測 63.5 分で −7 分だけ。`nenenib_core` と `nenenib_application` を両方の job が作り直す。
- 重い翻訳単位の include を軽くする: この形の後に効くのはビルドの job の側だけで、見込み −1〜−3 分。ソースの変更なので急がない。
- tidy を 4 shard 以上にする: 長い方はビルドの job（17〜21 分）で、合図は早くならない（4 shard も 12.1〜16.0 分）。
- static analyzer を外す・変えた所だけ tidy を掛ける: 検査の集合が減る（QLT-010）。

限界: この追補の PR 自身の merge の CI は main の `check.yml` の定義で走る（ADR 0143）ので、新しい形が本番で初めて走るのは入った後の最初の merge になる。PR の head の `check.yml` と同じ中身を実験の枝で push 起動して全 job が緑の run を取った（PR に記録）。co-compile の行の形は CMake の版（`eng/tool-versions.json` で固定）に依り、形が変われば道具が落ちる（素通りしない）。runner を同時に 4 台使う（公開リポジトリで費用は増えない）。
