#pragma once

namespace nenenib::application
{
// 操作「スニペットを読み直す」（ADR 0205 の決定 5・操作 reload_snippets）。鍵なしで F1 の一覧から。
// スニペットのフォルダを裏で読み直し、読んだ数を 1 行で知らせる。使う人の操作。
struct ReloadSnippets
{
};
} // namespace nenenib::application
