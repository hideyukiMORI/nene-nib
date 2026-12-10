#pragma once

#include <cstdint>

namespace nenenib::core
{
// 字下げの作り直し（#2231）を断る理由。too_large は作り直した後の文書が上限（製品は
// maximum_document_bytes・ADR 0159 の決定 7）を超える（Tab を空白へ開くと本文が増える）。
enum class RetabFailure : std::uint8_t
{
    too_large
};
} // namespace nenenib::core
