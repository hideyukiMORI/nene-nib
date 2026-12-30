#pragma once

#include <cstdint>

namespace nenenib::application
{
// 開けなかったことの告げ方（ADR 0060 の決定 7・ADR 0159 の決定 6）。呼び手ごとの今の規則で、
// 読みが裏で終わっても同じ告げ方を使うので要求に添えて覚える。閉じた集合（CPP-002）。
// dialog は Ctrl+O とドロップ（ADR 0010 の決定 9）。notice は一覧から選んだファイルの 1 行の
// 知らせ。notice_forgetting
// は履歴の候補で、無くなっていたファイル（not_found）を履歴から外す（D30）。new_document は Ex の
// `:tabedit {file}` の族と分ける命令で、書ける名前のファイルが無ければその名前の空の文書を開き、
// ほかは notice と同じ（ADR 0056 の 2026-12-28 の追補・#2251）。面の「新しいファイル」の行も同じ。
// dialog_or_new_document は起動引数で、無い名前は new_document と同じ、ほかは dialog と同じ
// （ADR 0056 の 2026-12-29 の追補・#2538）。
enum class OpenFailureReply : std::uint8_t
{
    dialog,
    notice,
    notice_forgetting,
    new_document,
    dialog_or_new_document
};
} // namespace nenenib::application
