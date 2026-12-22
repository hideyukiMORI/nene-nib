#pragma once

namespace nenenib::application
{
// 操作「カスタマイズを開く」（#2443・ADR 0206・操作 open_customization・D174）。鍵なしで F1 の
// 一覧から。効いている方の `.nibrc`
// を開き、どちらも無ければ直下の名前の雛形のタブを開く（ファイルは
// 保存まで作らない）。使う人の操作。
struct OpenCustomization
{
};
} // namespace nenenib::application
