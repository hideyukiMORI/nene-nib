// 閉じる確認（ClosingConfirm.hpp・#2472）。替え玉の口で、どの問いを出し何を頼むかを縛る。箱は出さない。
#include "AutosaveId.hpp"
#include "ClosingConfirm.hpp"
#include "ClosingHooks.hpp"
#include "LostTabEnd.hpp"
#include "LostTabs.hpp"
#include "SaveAnswer.hpp"
#include "SaveQuestion.hpp"
#include "SessionEnd.hpp"
#include "WindowChecks.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::tests::ui
{
namespace
{
using nenenib::ui::win32::ClosingHooks;
using nenenib::ui::win32::confirm_closing_tab;
using nenenib::ui::win32::confirm_lost_rendering_tab;
using nenenib::ui::win32::LostTabEnd;
using nenenib::ui::win32::SaveAnswer;
using nenenib::ui::win32::SaveQuestion;

// 1 つのタブの替え玉。answers を順に答え、保存は saves_work のときだけ、別の名前で保存は
// elsewhere_works 回目に通る。calls に頼まれた順を積む。
struct ScriptedTab
{
    bool saved = false;
    bool refused = false;
    bool drafts = false;
    bool saves_work = true;
    std::size_t elsewhere_works = 1;
    std::vector<SaveAnswer> answers = {};
    std::vector<SaveQuestion> asked = {};
    std::vector<std::string> calls = {};
};

[[nodiscard]] ClosingHooks hooks_of(ScriptedTab &tab)
{
    return ClosingHooks{.saved = [&tab] { return tab.saved; },
                        .save_refused = [&tab] { return tab.refused; },
                        .keep_draft =
                            [&tab]
                        {
                            tab.calls.emplace_back("draft");
                            return tab.drafts;
                        },
                        .ask =
                            [&tab](SaveQuestion question)
                        {
                            tab.asked.push_back(question);
                            return tab.asked.size() <= tab.answers.size()
                                       ? tab.answers.at(tab.asked.size() - 1)
                                       : SaveAnswer::cancel;
                        },
                        .save =
                            [&tab]
                        {
                            tab.calls.emplace_back("save");
                            tab.saved = tab.saves_work;
                        },
                        .save_elsewhere =
                            [&tab]
                        {
                            tab.calls.emplace_back("elsewhere");
                            tab.saved = --tab.elsewhere_works == 0;
                        }};
}

// 普段の確認: 保存済みなら聞かない・誤りの無いタブは今までの問い・誤りが残った `.nibrc` は 2 択。
// 退避の口はどれでも呼ばない（普段の終わりの待ちを変えない）。
void verify_closing()
{
    ScriptedTab clean{.saved = true};
    expect(confirm_closing_tab(hooks_of(clean)) && clean.asked.empty(),
           "a saved tab closes without a question");
    ScriptedTab usual{.answers = {SaveAnswer::save}};
    expect(confirm_closing_tab(hooks_of(usual)) &&
               usual.asked == std::vector{SaveQuestion::unsaved} &&
               usual.calls == std::vector<std::string>{"save"},
           "an unsaved tab gets the usual question and saves");
    ScriptedTab failed{.saves_work = false, .answers = {SaveAnswer::save}};
    expect(!confirm_closing_tab(hooks_of(failed)), "a save that failed keeps the tab");
    ScriptedTab broken{.refused = true, .answers = {SaveAnswer::cancel}};
    expect(!confirm_closing_tab(hooks_of(broken)) &&
               broken.asked == std::vector{SaveQuestion::nibrc_errors} && broken.calls.empty(),
           "a .nibrc with errors gets the two-way question and going back keeps the tab");
    ScriptedTab dropped{.refused = true, .answers = {SaveAnswer::discard}};
    expect(confirm_closing_tab(hooks_of(dropped)) &&
               dropped.asked == std::vector{SaveQuestion::nibrc_errors} && dropped.calls.empty(),
           "discarding a .nibrc with errors closes it");
}

// 描画の喪失: 誤りが残った `.nibrc` は退避に残せたときだけ聞かずに閉じる。残せなければ別の名前で
// 保存するか捨てるまで聞き直す。
void verify_lost_nibrc()
{
    ScriptedTab drafted{.refused = true, .drafts = true};
    expect(confirm_lost_rendering_tab(hooks_of(drafted)) == LostTabEnd::kept &&
               drafted.asked.empty() && drafted.calls == std::vector<std::string>{"draft"},
           "a .nibrc with errors closes unasked only once its draft is kept");
    ScriptedTab elsewhere{.refused = true,
                          .elsewhere_works = 2,
                          .answers = {SaveAnswer::save_elsewhere, SaveAnswer::save_elsewhere}};
    expect(confirm_lost_rendering_tab(hooks_of(elsewhere)) == LostTabEnd::saved &&
               elsewhere.asked ==
                   std::vector{SaveQuestion::nibrc_errors_lost, SaveQuestion::nibrc_errors_lost},
           "without a draft it asks until the text is saved under another name");
    ScriptedTab dropped{.refused = true, .answers = {SaveAnswer::discard}};
    expect(confirm_lost_rendering_tab(hooks_of(dropped)) == LostTabEnd::discarded,
           "without a draft the text goes only by the user's answer");
}

// 描画の喪失: ほかのタブは今までの問いのままで、退避を先に頼まない。
void verify_lost_usual()
{
    ScriptedTab saved{.answers = {SaveAnswer::save}};
    expect(confirm_lost_rendering_tab(hooks_of(saved)) == LostTabEnd::saved &&
               saved.asked == std::vector{SaveQuestion::rendering_lost} &&
               saved.calls == std::vector<std::string>{"save"},
           "another tab gets the usual lost-rendering question");
    ScriptedTab discarded{.answers = {SaveAnswer::discard}};
    expect(confirm_lost_rendering_tab(hooks_of(discarded)) == LostTabEnd::discarded,
           "answering no discards that tab");
    ScriptedTab unshown{};
    expect(confirm_lost_rendering_tab(hooks_of(unshown)) == LostTabEnd::kept,
           "a question that could not be shown keeps the draft");
}

// 描画の喪失の答えの写し（#2475 の再レビュー L2）: 捨てると答えたタブだけを名指しし、残すタブが 1
// つ でもあれば未保存を捨てたことにしない。
void verify_lost_answers()
{
    using nenenib::application::AutosaveId;
    using nenenib::application::SessionEnd;
    using nenenib::ui::win32::leaving_session;
    using nenenib::ui::win32::LostTabs;
    using nenenib::ui::win32::note_lost_tab;
    LostTabs lost;
    note_lost_tab(lost, LostTabEnd::saved, AutosaveId{1});
    note_lost_tab(lost, LostTabEnd::discarded, AutosaveId{2});
    const auto dropped = leaving_session(SessionEnd::rendering_lost, lost, true, std::nullopt);
    expect(dropped.reason == SessionEnd::rendering_lost && dropped.unsaved_discarded &&
               dropped.discarded_tabs == std::vector{AutosaveId{2}},
           "only the tab answered with discard is named, and its text is given up");
    note_lost_tab(lost, LostTabEnd::kept, AutosaveId{3});
    const auto kept = leaving_session(SessionEnd::rendering_lost, lost, true, std::nullopt);
    expect(!kept.unsaved_discarded && kept.discarded_tabs == std::vector{AutosaveId{2}},
           "one kept tab keeps the drafts, except of the tab answered with discard");
    expect(!leaving_session(SessionEnd::window_closed, LostTabs{}, false, std::nullopt)
                .unsaved_discarded,
           "nothing unsaved is nothing discarded");
}

// 別の名前で保存の箱に初めから入れる名前は、断られた名前のままにしない（同 L1）。
void verify_elsewhere_name()
{
    using nenenib::ui::win32::elsewhere_file_name;
    expect(elsewhere_file_name(".nibrc") == "nibrc.txt" &&
               elsewhere_file_name("nibrc") == "nibrc.txt",
           "the name offered for a refused .nibrc is another name");
}
} // namespace

void verify_closing_confirm()
{
    verify_lost_answers();
    verify_elsewhere_name();
    verify_closing();
    verify_lost_nibrc();
    verify_lost_usual();
}
} // namespace nenenib::tests::ui
