#pragma once

#include "ExFailure.hpp"
#include "FilePath.hpp"

#include <expected>
#include <string_view>

namespace nenenib::core
{
// Ex のファイル名の引数（`:w {file}` `:saveas {file}` `:tabedit {file}`・ADR 0067）。ファイル名
// 展開はまだしないので、`+cmd` と展開の字（`%` `#` `$` `~` `*` `?` など）は unsupported_argument。
// Windows の区切りは保ち、空白の escape（`\ `）だけ外す。解いて絶対のパスにするのは controller。
[[nodiscard]] std::expected<FilePath, ExFailure> ex_document_path(std::string_view text);
} // namespace nenenib::core
