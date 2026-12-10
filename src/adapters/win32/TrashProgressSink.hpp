#pragma once

#include "RecycleRule.hpp"

#include <shobjidl_core.h>
#include <windows.h>
#include <wrl/implements.h>

namespace nenenib::adapters::win32
{
// ごみ箱へ送る IFileOperation の進みを受ける sink（ADR 0204 の決定 5）。完全に消すことを断る 2 段の
// 見張り: (i) PreDeleteItem で rule が送れないと言えば止める、(ii) PostDeleteItem でごみ箱の中の
// 項目が無ければ（完全に消えた）覚える。ほかの通知は何もしない。STA の 1 スレッドだけが呼ぶ。
class TrashProgressSink final
    : public Microsoft::WRL::RuntimeClass<
          Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IFileOperationProgressSink>
{
  public:
    explicit TrashProgressSink(RecycleRule rule) noexcept;

    // PreDeleteItem で断ったか。
    [[nodiscard]] bool refused() const noexcept;
    // 消せたのにごみ箱の中の項目が無かったか（完全に消えた）。
    [[nodiscard]] bool vanished() const noexcept;
    // 最後の PostDeleteItem の結果（呼ばれなければ S_OK）。
    [[nodiscard]] HRESULT deleted() const noexcept;

    HRESULT STDMETHODCALLTYPE StartOperations() noexcept override;
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT) noexcept override;
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD, IShellItem *, LPCWSTR) noexcept override;
    HRESULT STDMETHODCALLTYPE PostRenameItem(DWORD, IShellItem *, LPCWSTR, HRESULT,
                                             IShellItem *) noexcept override;
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD, IShellItem *, IShellItem *,
                                          LPCWSTR) noexcept override;
    HRESULT STDMETHODCALLTYPE PostMoveItem(DWORD, IShellItem *, IShellItem *, LPCWSTR, HRESULT,
                                           IShellItem *) noexcept override;
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD, IShellItem *, IShellItem *,
                                          LPCWSTR) noexcept override;
    HRESULT STDMETHODCALLTYPE PostCopyItem(DWORD, IShellItem *, IShellItem *, LPCWSTR, HRESULT,
                                           IShellItem *) noexcept override;
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags, IShellItem *) noexcept override;
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD, IShellItem *, HRESULT result,
                                             IShellItem *recycled) noexcept override;
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD, IShellItem *, LPCWSTR) noexcept override;
    HRESULT STDMETHODCALLTYPE PostNewItem(DWORD, IShellItem *, LPCWSTR, LPCWSTR, DWORD, HRESULT,
                                          IShellItem *) noexcept override;
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT, UINT) noexcept override;
    HRESULT STDMETHODCALLTYPE ResetTimer() noexcept override;
    HRESULT STDMETHODCALLTYPE PauseTimer() noexcept override;
    HRESULT STDMETHODCALLTYPE ResumeTimer() noexcept override;

  private:
    RecycleRule rule_;
    bool refused_ = false;
    bool vanished_ = false;
    HRESULT deleted_ = S_OK;
};
} // namespace nenenib::adapters::win32
