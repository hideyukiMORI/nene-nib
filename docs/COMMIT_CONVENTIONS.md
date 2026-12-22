# コミットとリポジトリの規約 — NeNe Nib

> Status: normative（規範）/ 2026-09-15 初版
> 出典: NeNeCommander `docs/COMMIT_CONVENTIONS.md`（GIT-001〜004・`commit-msg` フックで機械強制）

変更の経路は一つである: Issue → 焦点を持つブランチ → 一貫したコミット → PR → マージ直前のCI（文書のみなら不要）→ squash merge（まとめ枝は rebase merge・GIT-004）→ 同期した綺麗な `main`。

読み方（**active / planned / 不能 / 不採用**）は [ARCHITECTURE_CONSTITUTION.md](ARCHITECTURE_CONSTITUTION.md) 第 0 節と同じ。

---

### GIT-001 — すべての変更は 1 つの Issue から始まる

Issue には問題と根拠・意図する結果・影響する規則 ID とモジュール・受け入れ条件・検証の計画・**やらないこと**を書く。
読み取りだけの調査は Issue 無しでよい。リポジトリの初期化コミットと Issue #1 だけが例外。

- 機械強制: **planned**（PR テンプレートの `Closes #N` を CI が検査する）
- 機械強制: **不能**（Issue の中身の妥当性）

### GIT-002 — ブランチ名は一つの形

```text
<type>/<issue番号>-<short-kebab-summary>
```

例: `feat/12-loupe-sampling`。`main` での直接開発・force push・既定ブランチの削除は禁止（初期化の例外を除く）。

- 機械強制: **planned**（ruleset で `main` を保護。ブランチ名の形は CI の `validate-git.ps1` が PR の head で検査する。文書のみの PR は CI を起動しないので、枝名は機械で検査されない）

### GIT-003 — コミットメッセージは一つの形

Conventional Commits を、この正確な形で書く。

```text
<type>(<scope>): <日本語の説明> (#<issue番号>)
```

- `type` は `feat` / `fix` / `docs` / `refactor` / `test` / `build` / `ci` / `chore` のいずれか
- `type`・`scope`（小文字・省略可）・`BREAKING CHANGE` 等の Conventional Commits の語は英語。**説明と本文は日本語**
- 件名は 100 文字以内。末尾に `(#N)` を必ず付ける
- 互換性を壊す公開契約の変更は `:` の前に `!` を付け、フッタに `BREAKING CHANGE:` を書く
- 件名には「何を」ではなく**判断**を置く（例: `版は rust-toolchain.toml が正で、CI には書かない`）

- 機械強制: **active**（`.githooks/commit-msg` → `eng/validate-commit-message.ps1` → `eng/git-conventions.py`、CI は `eng/validate-git.ps1` が全コミットと PR タイトルを見る。反例は `tests/conformance` の `GitChecks` と hook の実測・2026-10-16・Issue #516。参照実装は NeNeCommander）
- 補足: squash merge の件名も同じ形。**マージ時に人が書き換える件名が最後の穴**なので、PR タイトルを同じ形に揃え、CI が PR タイトルも検査する

### GIT-004 — PR が統合の境界

PR の本文は行頭の `Closes #N` と必須欄を持つ（欄の正本は `eng/git-conventions.py` の `PR_FIELDS`。写しは DEVELOPMENT_WORKFLOW 第 7 節と `.github/pull_request_template.md`）。
1 つの PR に 1 つの作業単位。マージは squash（レビュー済みの PR を 1 PR = 1 commit で積んだ**まとめ枝**だけ rebase・[ADR 0021 追補](adr/0021-diff-scoped-verification-and-result-reuse.md)・#1220）。マージ後はローカル `main` を綺麗に同期する。

実装中とレビュー中は draft。必要な差分検証と結果・再利用の根拠がそろったら Ready にする（QLT-001 / QLT-012）。
push・レビュー・merge・担当変更・文書追記・SHA 変更だけでは成功済み検証を繰り返さない。
外部コード（`third_party/md4c/**`）は `.gitattributes` の `-whitespace` で差分の空白の検査の対象外（上流のバイト列は CNF-013 が守る・[ADR 0151](adr/0151-md4c-vendored-as-third-party-target-with-digest-check.md) の決定 13）。
CIは非文書変更のマージ直前だけ起動し、`check` jobがconformance・Git規約・検証記録の存在・差分の空白を確認し、`build-and-test` jobがReleaseの全targetビルドとctestを回し、`tidy` job（3 shard）が同じ行の集合にclang-tidyを掛ける（ADR 0136・#2393）。文書のみならCIを起動せず、差分と必要な目視で確認する（QLT-012・ADR 0118）。その代わり PR 本文の `検証（実行したコマンドと結果）:` の行に `eng/conformance.py` の `0 violation` を記録し、無ければ `merge-pr.py` が拒否する（#648）。記録の妥当性はレビューし、CI成功を製品テストの実行証拠とは扱わない。

統合操作は `eng/merge-pr.py <PR番号> --expected-head <40桁SHA>` のplanを確認してから、同じ指定に `--execute` を付ける（#384）。非文書変更の squash は head が main の先端を含まなければ断られるので、main を取り込んで検証し push してから同じ手順をやり直す（#2444）。まとめ枝は同じ道具の `--integration`（head の全 commit が GIT-003 で本文に件名と同じ `Closes #N`・枝が main の先端を含む・ruleset が rebase を許す・CI 緑 → `--rebase`・merge 後に commit の数を照合し元の PR を閉じる・#1220）。
件名は取得したPRtitleを既存の検査器で検証し、title末尾と唯一の`Closes #N`が指すIssue番号を照合して、一字不変で渡す。
PR番号を件名のIssue番号へ転記せず、任意のsubject引数も設けない。ready/OPEN/main/期待headを確認し、非文書変更は手動workflowの対象run成功がなければ統合しない。
planではCIも起動しない。`--execute`が文書判定・必要なCI・統合を進める。CI待機が切れたら表示された`--ci-run <ID>`で同じrunを確認する。
repoは正本へ明示固定し、Unicode改行を含む複数論理行とmerge queueを拒否する。完了は同repoのMERGED状態とmergeCommitを読み取って確認する。
失敗を再試行せず（merge の呼び出しの GitHub の 5xx / `Merge already in progress` だけは PR が OPEN かつ head 不変の間、同じ命令を 30 秒ごとに最大 10 回・ADR 0021 追補 決定 8）、timeout等で成否不明ならPRを読み取って確認する。GitHub UIや直接CLIまでの全経路を強制するものではないため、機械強制の状態をactiveへ変更しない。

- 機械強制: **planned**（PRテンプレート・対象別CIを扱う統合道具・rulesetの `allowed_merge_methods: [squash, rebase]`（rebase はまとめ枝の道具だけが使う）。全PR一律のrequired status checkは置かない）

---

## フックの導入

フックはリポジトリが所有する（`.githooks/`）。clone 直後に 1 回、次を実行する。

```powershell
pwsh -NoProfile -File ./eng/bootstrap.ps1     # core.hooksPath=.githooks を設定し、道具の版を確認する
```

`bootstrap.ps1` はグローバルの git 設定を変えない。既存の `pre-commit` は staged 差分の空白、`commit-msg` はメッセージだけを確認する。
push / merge フックは置かない。フックで指定なしの全件検証や成功済みテストの再実行を強制しない。
必要な挙動の検証は差分から選んで PR に記録する。フック成功だけで検証済みとは扱わない。

🔴 フックはローカルでしか動かない。`--no-verify` で迂回できるので、**CI が PR の全コミットと PR タイトルを同じ検証器で検査する**ことで初めて active と書ける。
