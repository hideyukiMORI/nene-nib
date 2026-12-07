#pragma once

#include "AutosaveId.hpp"
#include "FilePath.hpp"
#include "FileWriteMode.hpp"
#include "SaveGuard.hpp"
#include "SaveIdentity.hpp"
#include "TextEncoding.hpp"

#include <optional>

namespace nenenib::application
{
// ファイルを保存する。文字コードは意図が必ず運び、controller は状態から勝手に変えない（決定 5）。
// guard は保存の前に外の変更を確かめるか（ADR 0202 の決定 6・既定は確かめる）。answering は外の
// 変更の問いの答えとして送る保存の、問いを立てた文書（アクティブがそれと違えば何もしない・#2166
// のレビュー m1）。
struct SaveDocument
{
    core::FilePath path;
    core::TextEncoding encoding;
    FileWriteMode mode = FileWriteMode::replace;
    SaveIdentity identity = SaveIdentity::update_document;
    SaveGuard guard = SaveGuard::check;
    std::optional<AutosaveId> answering = std::nullopt;
};
} // namespace nenenib::application
