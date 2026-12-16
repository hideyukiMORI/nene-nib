#pragma once

#include "AnswerWaitFailure.hpp"
#include "LanguageServerEvent.hpp"
#include "LanguageServerSlot.hpp"
#include "ServerEvent.hpp"
#include "ServerFailure.hpp"
#include "ServerLaunch.hpp"

#include <chrono>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

namespace nenenib::application
{
// 言語サーバーと話す口（ADR 0160 の決定 1・追補）。プロセス・パイプ・待ちの handle は adapters
// に閉じ、ここには出さない（ARC-007）。UI スレッドだけが呼ぶ。port は 1 本で、席の番号
// （LanguageServerSlot）で子を指す（2026-11-20 の追補・段 S2）。start はその席に子を起こして
// すぐ戻る（その席に前に起きていた子は先に stop する）。起こせなければ失敗の値。send はその席の
// 子へ JSON-RPC の本文 1 通を送る（見出しは adapter が付ける・送れなければその席の ServerFailed）。
// stop はその席の子へ shutdown も exit も送らず（呼ぶ側の役）、パイプを閉じて子を待たずに戻る。
// その席のまだ collect していない出来事は列から外して届いた順に返す（古い子の本文を次の子の前に
// 混ぜない・ほかの席の出来事は残す）。controller は返った出来事を記録にだけ写し、ほかには使わない
// （止める前の標準エラーと logMessage を失わない・2026-11-22 の追補の #1950 のレビュー M1）。
// collect は全部の席のたまった出来事を、出した席を添えて届いた順に受け取る（無ければ
// 空）。届いた合図は既存の work_message の道（新しい合図は足さない）。expire_retired は stop の後に
// まだ終わっていない退く子を全部の席の分まとめて片付ける（追補・controller が LanguageServerTick で
// 呼ぶ・待たない）。
// await_answer は席 slot の要求 id の答え（JSON-RPC の本文 1 通）を budget の間だけ待って引き取る
// （#2270・ADR 0200 の 2026-12-16 の追補）。補完の確定の `completionItem/resolve` だけが呼ぶ。
// 時刻を読むのは adapter だけ（ARC-007）。待つ間は窓のメッセージを回さず（controller へ入り直さ
// ない）、その間に届いたほかの出来事は列に残して次の collect で渡す（合図も今までどおり）。届いた
// 答えの本文だけを列から外して返す。引き取れなければ理由（時間切れ・子の終わりか送れない）を返す
// （ほかの出来事は列に残る）。
class LanguageServerPort
{
  public:
    LanguageServerPort() = default;
    virtual ~LanguageServerPort() = default;
    LanguageServerPort(const LanguageServerPort &) = delete;
    LanguageServerPort(LanguageServerPort &&) = delete;
    LanguageServerPort &operator=(const LanguageServerPort &) = delete;
    LanguageServerPort &operator=(LanguageServerPort &&) = delete;

    [[nodiscard]] virtual std::expected<void, ServerFailure> start(LanguageServerSlot slot,
                                                                   ServerLaunch launch) = 0;
    virtual void send(LanguageServerSlot slot, std::string body) = 0;
    [[nodiscard]] virtual std::vector<ServerEvent> stop(LanguageServerSlot slot) = 0;
    virtual void expire_retired() = 0;
    [[nodiscard]] virtual std::vector<LanguageServerEvent> collect() = 0;
    [[nodiscard]] virtual std::expected<std::string, AnswerWaitFailure>
    await_answer(LanguageServerSlot slot, std::int64_t id, std::chrono::milliseconds budget) = 0;
};
} // namespace nenenib::application
