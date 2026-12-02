#pragma once

#include "VimMarkPosition.hpp"

namespace nenenib::core
{
// マークの一覧の 1 行（#1932・ADR 0197 の決定 2）。name は Vim の `:marks` の字（`'` a〜z `^`
// `.`）、at はその位置。どちらも単独で妥当なので公開 aggregate（CPP-003）。
struct VimMarkEntry
{
    char name;
    VimMarkPosition at;
};
} // namespace nenenib::core
