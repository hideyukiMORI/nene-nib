#pragma once

#include "FilePath.hpp"
#include "FileWriteMode.hpp"
#include "SaveGuard.hpp"
#include "SaveIdentity.hpp"
#include "TextEncoding.hpp"

namespace nenenib::application
{
// ファイルを保存する。文字コードは意図が必ず運び、controller は状態から勝手に変えない（決定 5）。
// guard は保存の前に外の変更を確かめるか（ADR 0202 の決定 6・既定は確かめる）。
struct SaveDocument
{
    core::FilePath path;
    core::TextEncoding encoding;
    FileWriteMode mode = FileWriteMode::replace;
    SaveIdentity identity = SaveIdentity::update_document;
    SaveGuard guard = SaveGuard::check;
};
} // namespace nenenib::application
