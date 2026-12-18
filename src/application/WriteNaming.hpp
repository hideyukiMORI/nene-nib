#pragma once

namespace nenenib::application
{
// 書いた後に置いた名前の実体の名前（WrittenFile.identity）を読むか（ADR 0056 の 2026-12-18 の
// 追補・#2352）。読むのは値を使う文書の保存だけで、設定・一覧・履歴・自動退避の書きは読まない
// （OS の呼び出しを 1〜2 回減らす）。
enum class WriteNaming
{
    skipped,
    wanted,
};
} // namespace nenenib::application
