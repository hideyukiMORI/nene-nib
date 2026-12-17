#pragma once

#include "ExReadRequest.hpp"

#include <string>

namespace nenenib::application
{
// `:r {file}` の engine の 1 歩の出どころ（#2320・#2193 の段 3）。request は Ex の字面、body は
// controller が開く道と同じ読みの port で読んで復号し、LF に写した本文。公開 aggregate（CPP-003）。
struct ReadLines
{
    core::ExReadRequest request;
    std::string body;
};
} // namespace nenenib::application
