#pragma once

#include "FileStampBatch.hpp"
#include "FileStampPort.hpp"
#include "FileStampRequest.hpp"
#include "FileStampShelf.hpp"
#include "Win32Worker.hpp"

#include <functional>
#include <memory>
#include <stop_token>
#include <vector>

namespace nenenib::adapters::win32
{
// 要求のタブごとに file_stamp_at（GetFileAttributesExW の 1 回・中身は開かない。シンボリックリンク
// だけは先を FILE_READ_ATTRIBUTES で開いて実体の印を読む・#2329）で印を読んだ答え（ADR 0202 の
// 決定 2）。stop が来たら残りのタブは読まずに止める（途中までの答えは呼び手が捨てる）。ワーカーの
// スレッドで呼ぶ。
[[nodiscard]] application::FileStampBatch
file_stamps_on_disk(const application::FileStampRequest &request, const std::stop_token &stop);

// 開いているファイルの印を裏で読む本物（ADR 0202 の決定 2・段 2・Win32LanguageRootAdapter と同じ
// 形）。読むのはワーカーを借りて 1 要求ずつ走り（UI スレッドを止めない・ネットワークのドライブで
// 遅くても窓は待たない）、答えは棚にたまる。「届いた」の合図は bind
// で後から受け取る（渡されるまでは 知らせない）。HWND も窓メッセージの番号も知らない。
class Win32FileStampAdapter final : public application::FileStampPort
{
  public:
    explicit Win32FileStampAdapter(Win32Worker &worker);
    ~Win32FileStampAdapter() override;
    Win32FileStampAdapter(const Win32FileStampAdapter &) = delete;
    Win32FileStampAdapter(Win32FileStampAdapter &&) = delete;
    Win32FileStampAdapter &operator=(const Win32FileStampAdapter &) = delete;
    Win32FileStampAdapter &operator=(Win32FileStampAdapter &&) = delete;

    // 合図はワーカーのスレッドから、たまりが空から 1 つ以上になったときだけ呼ばれる。
    void bind(std::function<void()> arrived);
    void check(application::FileStampRequest request) override;
    [[nodiscard]] std::vector<application::FileStampBatch> collect() override;

  private:
    Win32Worker &worker_;
    std::shared_ptr<FileStampShelf> shelf_;
};
} // namespace nenenib::adapters::win32
