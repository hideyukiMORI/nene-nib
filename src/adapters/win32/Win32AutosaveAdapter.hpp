#pragma once

#include "AutosaveFailure.hpp"
#include "AutosaveId.hpp"
#include "AutosaveOutcome.hpp"
#include "AutosavePort.hpp"
#include "AutosaveRemnant.hpp"
#include "AutosaveShelf.hpp"
#include "AutosaveSnapshot.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "ProcessInstance.hpp"
#include "Win32Worker.hpp"

#include <windows.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace nenenib::adapters::win32
{
// 自動退避の置き場（ADR 0137 の決定 4）。設定と同じ親の `autosave`。
[[nodiscard]] std::optional<core::FilePath> local_autosave_root();

// 確かめずに未保存が残る終わり方で、頼んだ退避が片付くのを flush が待つ上限（ADR 0137 の決定 9）。
// OS の WM_ENDSESSION の猶予の内。超えたら待たずに終わる（前回の退避が残る）。製品はこの値だけを
// 使い、試験だけが構築の引数で機械の速さに依らない値を渡す（#2049）。
inline constexpr DWORD autosave_flush_wait_milliseconds = 3000;
// 窓が閉じていくときに clear が走っている仕事を待つ上限（ADR 0137 の決定 5）。超えたら消せるもの
// だけ消す。製品はこの値だけを使い、試験だけが構築の引数で別の値を渡す（#2049）。
inline constexpr DWORD autosave_clear_wait_milliseconds = 5000;

// 未保存の編集を裏で退避する（ADR 0137 の決定 4〜6）。置き場は root の下のこの起動のフォルダ
// （`<pid>-<作成時刻>` の小文字 16 進・名前は autosave_folder の 1 本・#1634）。
// 中身は一覧 `autosave.v1` と本文 `<番号>.body`。
// どちらも files の原子的な書き（一時ファイル → 置き換え・ADR 0010 / 0135）で、ワーカーの
// スレッドから書く。一覧は自分のワーカーだけが触るので、読む → 直す → 書く。
// store と discard の結果は成功でも失敗でも id つきで棚にたまり、bind された合図を仕事が
// 1 つ終わるたびに 1 回呼ぶ。HWND も窓メッセージの番号も知らない。
// root が無ければ store は location_unavailable で失敗する。
class Win32AutosaveAdapter final : public application::AutosavePort
{
  public:
    // flush_limit と clear_limit は flush と clear の待ちの上限（ミリ秒・OS の待ちの上限で、時計は
    // 読まない）。
    Win32AutosaveAdapter(Win32Worker &worker, application::FilePort &files,
                         std::optional<core::FilePath> root,
                         DWORD flush_limit = autosave_flush_wait_milliseconds,
                         DWORD clear_limit = autosave_clear_wait_milliseconds);
    ~Win32AutosaveAdapter() override;
    Win32AutosaveAdapter(const Win32AutosaveAdapter &) = delete;
    Win32AutosaveAdapter(Win32AutosaveAdapter &&) = delete;
    Win32AutosaveAdapter &operator=(const Win32AutosaveAdapter &) = delete;
    Win32AutosaveAdapter &operator=(Win32AutosaveAdapter &&) = delete;

    // 合図はワーカーのスレッドから、store か discard の仕事が 1 つ終わるたびに呼ばれる。
    void bind(std::function<void()> finished);
    void store(application::AutosaveSnapshot snapshot) override;
    void discard(application::AutosaveId id) override;
    [[nodiscard]] std::vector<application::AutosaveOutcome> collect() override;
    void clear() override;
    // 頼んだ store と discard（順番待ちと走っているもの）が片付くのを上限つきで待つ（ADR 0137 の
    // 決定 9）。ワーカーの前に載ったほかの仕事（フォルダの列挙）も待つことになる。
    [[nodiscard]] bool flush() override;
    [[nodiscard]] std::expected<std::vector<application::AutosaveRemnant>,
                                application::AutosaveFailure>
    remnants() override;
    [[nodiscard]] std::expected<std::vector<std::byte>, application::AutosaveFailure>
    read(const application::AutosaveRemnant &remnant) override;
    void forget(const application::AutosaveRemnant &remnant) override;
    // 構築で決まった flush と clear の待ちの上限（ミリ秒）。引数を渡さずに作った adapter が製品の
    // 上限を持つことを試験が縛るための読み口（#2049 のレビュー m1）。
    [[nodiscard]] DWORD flush_limit() const noexcept
    {
        return flush_limit_;
    }
    [[nodiscard]] DWORD clear_limit() const noexcept
    {
        return clear_limit_;
    }

  private:
    Win32Worker &worker_;
    application::FilePort &files_;
    std::optional<core::FilePath> root_;
    DWORD flush_limit_;
    DWORD clear_limit_;
    std::shared_ptr<AutosaveShelf> shelf_;
    // この起動の印。最初に自分の置き場の名前が要るときに 1 回だけ読む（UI スレッドだけが触る）。
    std::optional<ProcessInstance> self_;

    [[nodiscard]] ProcessInstance self();
    // root の下のこの起動のフォルダ（root が無ければ無し）。
    [[nodiscard]] std::optional<std::string> own_folder();
};
} // namespace nenenib::adapters::win32
