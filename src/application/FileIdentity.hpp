#pragma once

#include "FilePath.hpp"

namespace nenenib::application
{
// ファイルの実体の名前（ADR 0056 の 2026-12-18 の追補・#2352）。本文を読むために開いたハンドルの
// 最終の実パス（GetFinalPathNameByHandleW・junction・シンボリックリンク・subst・8.3 名・割り当てた
// ドライブを解いた綴り）。同じ実体かは FilePort::same_file で 2 つの final_path を比べる。ハード
// リンクの 2 つの名前は実パスが違うので別のファイル（保存の置き換えで実体が分かれるため）。
// 取れない共有・取れない形は値を持たない（std::optional の値なし）で、呼び手は経路の文字列の比べ
// だけに落ちる。公開 aggregate（CPP-003）。
struct FileIdentity
{
    core::FilePath final_path;
};
} // namespace nenenib::application
