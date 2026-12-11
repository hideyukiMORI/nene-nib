#pragma once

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
// - preview は変数の値なしで読んだ本文の 1 行目を下見の上限で切った字（面の候補の入れる字と
//   ゴースト）。読むときに 1 回だけ作り、本文は面へ写さない（確定と展開は body から読み直す）。
// 公開 aggregate（CPP-003）。
struct UserSnippet
{
    std::vector<std::string> languages;
    std::vector<std::string> prefixes;
    std::string detail;
    std::string body;
    std::string preview;
};
} // namespace nenenib::core
