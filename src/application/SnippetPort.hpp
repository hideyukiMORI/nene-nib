#pragma once

#include "SnippetFolderFailure.hpp"
#include "UserSnippetBook.hpp"

#include <expected>
#include <optional>
#include <vector>

namespace nenenib::application
{
// 自分で登録するスニペットのフォルダの口（ADR 0205 の決定 1・2・ADR 0004 の仕事の種類ごとの
// port・ARC-007: ファイルとシェルに触れるのは src/adapters/win32 だけ）。置き場（設定と同じ親の
// `snippets`）は adapter が持ち、controller は道を知らない。UI スレッドだけが呼ぶ。
// - request はフォルダを裏で 1 回読むよう頼んですぐ戻る。フォルダが無ければ空の結果（作らない）。
//   collect は届いた結果を受け取る（まだなら値なし・続けて頼んだら最後の結果だけ）。
// - open_folder はフォルダを（無ければ作ってから）エクスプローラーで開くよう頼んですぐ戻る。
//   collect_opened は終わった頼みの結果を頼んだ順に全部返す（無ければ空）。
// controller が呼ぶのは、補完の面を最初に開くとき・F1 の 2 つの操作のときと、頼んだ後の合図の
// ときだけ。起動・開く・切り替え・保存・打鍵の道では呼ばない（契約 verify_quiet_paths）。
class SnippetPort
{
  public:
    SnippetPort() = default;
    virtual ~SnippetPort() = default;
    SnippetPort(const SnippetPort &) = delete;
    SnippetPort(SnippetPort &&) = delete;
    SnippetPort &operator=(const SnippetPort &) = delete;
    SnippetPort &operator=(SnippetPort &&) = delete;

    virtual void request() = 0;
    [[nodiscard]] virtual std::optional<core::UserSnippetBook> collect() = 0;
    virtual void open_folder() = 0;
    [[nodiscard]] virtual std::vector<std::expected<void, SnippetFolderFailure>>
    collect_opened() = 0;
};
} // namespace nenenib::application
