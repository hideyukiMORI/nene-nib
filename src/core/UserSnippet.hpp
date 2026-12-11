#pragma once

#include "LspSnippet.hpp"

#include <string>
#include <vector>

namespace nenenib::core
{
// 自分で登録するスニペット 1 つ（ADR 0205 の決定 3）。VS Code の形式の 1 項目を読んだ物。
// - languages は効く言語の id（core::lsp_language_id の名前）。空なら全部の言語（`.code-snippets`
//   で `scope` が無い項目）。
// - prefixes は確定と Tab の展開の鍵（1 つ以上・どれも空でない）。
// - detail は面の右に添える字（`description`・無ければ項目の名前）。
// - body は印つきの本文（配列の行は "\n" で繋いだ物）。入れるときに変数の値つきで読み直す。
// - shown は変数の値なしで読んだ本文（面の候補とゴーストの字・場所）。読むときに 1 回だけ作る。
// 公開 aggregate（CPP-003）。
struct UserSnippet
{
    std::vector<std::string> languages;
    std::vector<std::string> prefixes;
    std::string detail;
    std::string body;
    LspSnippet shown;
};
} // namespace nenenib::core
