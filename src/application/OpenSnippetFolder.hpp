#pragma once

namespace nenenib::application
{
// 操作「スニペットのフォルダを開く」（ADR 0205 の決定 2・操作 open_snippet_folder）。鍵なしで F1 の
// 一覧から。フォルダが無ければ作ってからエクスプローラーで開く。使う人の操作。
struct OpenSnippetFolder
{
};
} // namespace nenenib::application
