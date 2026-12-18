#pragma once

#include "FileIdentity.hpp"
#include "FileStamp.hpp"

#include <optional>

namespace nenenib::application
{
// 書けた後のファイル（FilePort::write の成功の値）。stamp は書いた後の印（ADR 0202 の決定 1・
// 置き換えの後に読めなければ値なし）。identity は置いた名前の実体の名前（ADR 0056 の
// 2026-12-18 の追補・#2352）で、一時ファイルを書いたハンドルの最終の実パスのフォルダに置いた
// 名前を足した綴り（開き直さない）。取れなければ値なし。印と実体の要らない呼び手（設定・一覧・
// 自動退避）は値を捨てる。公開 aggregate（CPP-003）。
struct WrittenFile
{
    std::optional<FileStamp> stamp = std::nullopt;
    std::optional<FileIdentity> identity = std::nullopt;
};
} // namespace nenenib::application
