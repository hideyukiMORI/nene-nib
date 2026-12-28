// fixture を窓の道でも再生する契約（#1326・ADR 0054 の追補）。fixture
// の再生（verify_vim_fixture）は 入口を通らない press_vim_keys で鍵を流すので、入口 apply
// の処理（map の入口・出口の寄せ keep_vim_character・合図の後始末）が本文やキャレットを Vim
// と変えても落ちない（PR #1323 の レビューの M1 と F2）。ここでは同じ fixture
// の鍵を、窓（src/ui/win32/EditorWindowKeys.cpp）が 送るのと同じ意図に写して 1 つずつ apply
// し、窓の描画と同じく 1 鍵ごとに frame を読む。 期待は engine
// の道の結果（本文・キャレット・無名レジスタと種類・窓の先頭と画面行・横位置・
// 半画面の行数・モード）。窓と比べるのはいつも打った鍵の道（press_vim_key）。それが
// :normal! の道（press_vim_keys）とも一致する fixture では、値を verify_vim_fixture が oracle と
// 突き合わせている。2 本が分かれるのは、失敗で残りを捨てる fixture（#230・窓では捨てない）と、
// `<C-o>c…<Esc>` の後に :normal! だけが INSERT を始め直す fixture（ADR 0182 の決定 4・#2488）。
// 窓が Vim の鍵として送らない鍵を含む fixture は飛ばす理由を持つが、今の fixture では 0 件
// であることを断言する（理由ごとの飛ばしは小さな反例で 1 件ずつ踏む）。件数は fixture の数との
// 関係で断言し、絶対の数を書かない（fixture を足しても古くならない・#1356 のレビュー M2）。
// 窓の鍵の振り分けの写しは src/ui/win32/EditorWindowKeys.cpp と VimSpecialKeys.hpp の複製で、
// 表を直接は読めない（unit_tests は core と application にだけ依存する・eng/architecture.json）。
// 代わりに写しの switch は VimSpecialKey の全部の値を default なしで並べ、値が増えたらここが
// コンパイルで落ちる（CPP-002）。
#include "CancelCommand.hpp"
#include "CommandEdit.hpp"
#include "CommandText.hpp"
#include "EditCommand.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorIntent.hpp"
#include "KeyChord.hpp"
#include "OperationBindings.hpp"
#include "OperationKey.hpp"
#include "PasteCommand.hpp"
#include "Scopes.hpp"
#include "SearchHop.hpp"
#include "SubmitCommand.hpp"
#include "TabKey.hpp"
#include "TabKeyTable.hpp"
#include "TestSupport.hpp"
#include "Utf8.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimSearchDirection.hpp"
#include "VimSpecialKey.hpp"
#include "VimTestSupport.hpp"

#include "../vim/VimFixture.hpp"
#include "../vim/VimWrapFixtures.hpp"
#include "VimFixtureTable.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

// 本文・行・桁・無名レジスタの本文と種類・窓の先頭・先頭の行の画面行・横位置・半画面の行数・
// モード。
using Outcome = std::tuple<std::string, std::size_t, std::size_t, std::string, std::string,
                           std::size_t, std::int64_t, float, std::size_t, core::VimMode>;
// 窓が送る意図。値なしは窓が何も送らない鍵。失敗は飛ばす理由の番号（skip_reasons の位置）。
using WindowSend = std::expected<std::optional<app::EditorIntent>, std::size_t>;
// 再生した件数・そのうち失敗で残りを捨てる件数・理由ごとの飛ばした件数・食い違った件数。
using Tally = std::tuple<std::size_t, std::size_t, std::array<std::size_t, 3>, std::size_t>;

constexpr std::size_t untypable_control = 0;
constexpr std::size_t insert_ordinary_control = 1;
// 補完の鍵のうち窓が Vim の鍵として送らない形（#1845）。`Ctrl+N` は INSERT の外では送らず、
// `Ctrl+P` は補完の面が開いていなければファイルの一覧を開く（engine は Vim どおりに扱えるので、
// fixture は engine の道で全部の形を持つ）。この理由の飛ばしだけは 0 件でなくてよい。INSERT の外の
// `Ctrl+T`（窓は新しいタブ・#2194）と INSERT の `Ctrl+G`（窓は送らない・engine は `map` の右辺の
// 前置きとして受ける・#2313 のレビュー 1）も同じ理由に数える。
constexpr std::size_t completion_unsent = 2;
constexpr std::array<std::string_view, 3> skip_reasons{
    "a control character other than Tab (WM_CHAR drops it and no key sends it)",
    "INSERT Ctrl+V / A / X / E / Y (the window sends the OS paste, select all, cut or nothing)",
    "Ctrl+N or Ctrl+T outside INSERT, Ctrl+G in INSERT or Ctrl+P with the completion closed (the "
    "window sends no Vim key)"};

[[nodiscard]] bool control_character(char32_t code) noexcept
{
    return code < U' ' || code == U'\x7F';
}

// 入力行が開いているあいだの文字（type_text と press_command_key の Tab・Ctrl+J）。
[[nodiscard]] WindowSend command_line_character(char32_t code)
{
    if (code == U'\t')
    {
        return app::EditorIntent{app::EditCommand{core::CommandEdit::complete_next}};
    }
    // Vim の行の Ctrl+J は Enter（press_command_control_key・#1696）。fixture の入力行は Vim の行。
    if (code == U'\n')
    {
        return app::EditorIntent{app::SubmitCommand{}};
    }
    if (control_character(code))
    {
        return std::unexpected(untypable_control);
    }
    std::string utf8;
    core::append_utf8(utf8, code);
    return app::EditorIntent{app::CommandText{std::move(utf8)}};
}

// 入力行が開いているあいだ（EditorWindow::press_command_key と type_text）。入力行の Ctrl+T は
// incsearch の前の当たり（press_command_control_key・ADR 0043 の決定 4）。
[[nodiscard]] WindowSend command_line_send(const core::VimKey &key)
{
    if (const auto *const character = std::get_if<core::VimCharacter>(&key))
    {
        return command_line_character(character->code);
    }
    switch (std::get<core::VimSpecialKey>(key))
    {
    case core::VimSpecialKey::enter:
        return app::EditorIntent{app::SubmitCommand{}};
    case core::VimSpecialKey::escape:
        return app::EditorIntent{app::CancelCommand{}};
    case core::VimSpecialKey::backspace:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::backspace}};
    case core::VimSpecialKey::delete_key:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::erase}};
    case core::VimSpecialKey::arrow_left:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::left}};
    case core::VimSpecialKey::arrow_right:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::right}};
    case core::VimSpecialKey::home:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::home}};
    case core::VimSpecialKey::end:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::end}};
    case core::VimSpecialKey::arrow_up:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::history_previous}};
    case core::VimSpecialKey::arrow_down:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::history_next}};
    case core::VimSpecialKey::control_v:
        return app::EditorIntent{app::PasteCommand{}};
    // 窓の Ctrl+U / W / R / A / B / E / N は c_CTRL-U・c_CTRL-W（#1550）・c_CTRL-R・待ちの後の
    // WORD・行頭・行末・接頭辞で絞らない履歴の次（#2192・press_command_control_key）。
    case core::VimSpecialKey::control_u:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::erase_to_start}};
    case core::VimSpecialKey::control_w:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::erase_word}};
    case core::VimSpecialKey::control_r:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::register_paste}};
    case core::VimSpecialKey::control_a:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::cursor_big_word}};
    case core::VimSpecialKey::control_b:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::line_start}};
    case core::VimSpecialKey::control_e:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::line_end}};
    case core::VimSpecialKey::control_n:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::history_newer}};
    // Vim の行の Ctrl+P は面を開かず c_CTRL-P（press_command_control_p・D71・#2192）。
    case core::VimSpecialKey::control_p:
        return app::EditorIntent{app::EditCommand{core::CommandEdit::history_older}};
    case core::VimSpecialKey::control_t:
        return app::EditorIntent{app::SearchHop{core::VimSearchDirection::backward}};
    case core::VimSpecialKey::page_up:
    case core::VimSpecialKey::page_down:
    case core::VimSpecialKey::control_d:
    case core::VimSpecialKey::control_f:
    case core::VimSpecialKey::control_x:
    case core::VimSpecialKey::control_o:
    case core::VimSpecialKey::control_y:
        return std::optional<app::EditorIntent>{};
    }
    std::unreachable();
}

// 入力行が閉じた Vim モード（press_vim_key・press_control_key の vim_control_key・send_vim_redo・
// type_text）。Ctrl+V / A / X / E / Y は INSERT でだけ通常モードの表へ落ちる（vim_block_key）。
// Delete は全部のモードで `<Del>`（vim_special_for・#1325）。Shift+Delete は窓が送らないが、
// fixture の記法に `<S-Del>` は無い。`{ } ( ) [ ]` は WM_CHAR の文字で、上の文字の道を通る。
// 補完の鍵（#1845・ui の vim_completion_key の写し。unit の試験は core と application にだけ
// 依存するので ui の関数は呼べない・eng/architecture.json。面の読みは窓と同じ
// completion_active）。`Ctrl+N` は INSERT でだけ、`Ctrl+P` は INSERT で補完の面が見えている間
// だけ Vim の鍵になる。ほかは窓が Vim の鍵を送らない。
[[nodiscard]] WindowSend completion_send(const core::VimKey &key, core::VimMode mode,
                                         bool face_shown)
{
    const bool next = std::get<core::VimSpecialKey>(key) == core::VimSpecialKey::control_n;
    if (mode == core::VimMode::insert && (next || face_shown))
    {
        return app::EditorIntent{app::VimKeyPress{key}};
    }
    return std::unexpected(completion_unsent);
}

// INSERT でだけ Vim の鍵になる Ctrl の鍵（ほかのモードは窓がタブの鍵へ流す）。
[[nodiscard]] WindowSend insert_send(const core::VimKey &key, core::VimMode mode)
{
    if (mode != core::VimMode::insert)
    {
        return std::unexpected(completion_unsent);
    }
    return app::EditorIntent{app::VimKeyPress{key}};
}

// 文字の鍵。Ctrl+G は INSERT の外で Vim の `Ctrl-G`（ui の vim_control_characters の写し・#2193 の
// 段 2）で、INSERT では窓が送らない。ほかの Tab でない制御文字は窓が送らない。
[[nodiscard]] WindowSend character_send(char32_t code, core::VimMode mode,
                                        const app::EditorIntent &press)
{
    if (code == U'\x07')
    {
        return mode == core::VimMode::insert ? WindowSend{std::unexpected(completion_unsent)}
                                             : WindowSend{press};
    }
    if (code != U'\t' && control_character(code))
    {
        return std::unexpected(untypable_control);
    }
    return press;
}

[[nodiscard]] WindowSend vim_send(const core::VimKey &key, core::VimMode mode, bool face_shown)
{
    const app::EditorIntent press{app::VimKeyPress{key}};
    if (const auto *const character = std::get_if<core::VimCharacter>(&key))
    {
        return character_send(character->code, mode, press);
    }
    switch (std::get<core::VimSpecialKey>(key))
    {
    case core::VimSpecialKey::control_n:
    case core::VimSpecialKey::control_p:
        return completion_send(key, mode, face_shown);
    // Ctrl+T は INSERT でだけ操作の表（新しいタブ）より先に Vim の鍵（#2194・ui の
    // vim_insert_key の写し）。
    case core::VimSpecialKey::control_t:
        return insert_send(key, mode);
    // INSERT の Ctrl+E / Ctrl+Y は補完の面が開いている間だけ Vim の鍵（#1845）。
    case core::VimSpecialKey::control_e:
    case core::VimSpecialKey::control_y:
        if (mode == core::VimMode::insert && !face_shown)
        {
            return std::unexpected(insert_ordinary_control);
        }
        return press;
    case core::VimSpecialKey::control_v:
    case core::VimSpecialKey::control_a:
    case core::VimSpecialKey::control_x:
        if (mode == core::VimMode::insert)
        {
            return std::unexpected(insert_ordinary_control);
        }
        return press;
    case core::VimSpecialKey::escape:
    case core::VimSpecialKey::enter:
    case core::VimSpecialKey::backspace:
    case core::VimSpecialKey::arrow_left:
    case core::VimSpecialKey::arrow_right:
    case core::VimSpecialKey::arrow_up:
    case core::VimSpecialKey::arrow_down:
    case core::VimSpecialKey::home:
    case core::VimSpecialKey::end:
    case core::VimSpecialKey::page_up:
    case core::VimSpecialKey::page_down:
    case core::VimSpecialKey::control_r:
    case core::VimSpecialKey::control_d:
    case core::VimSpecialKey::control_u:
    case core::VimSpecialKey::control_f:
    case core::VimSpecialKey::control_b:
    case core::VimSpecialKey::control_w:
    case core::VimSpecialKey::control_o:
    case core::VimSpecialKey::delete_key:
        return press;
    }
    std::unreachable();
}

// 窓は Vim の鍵の前に操作の表・ブックマーク・タブの鍵を引く（press_key）。fixture の鍵に当たる
// 和音が Vim モードで表に無いことを確かめ、上の写しが窓の順と同じであることを機械で守る。
// Ctrl+A / X / B / U と Delete・Esc・Enter・矢印は OperationKey に値が無く、表に行を置けない
// （値を足すと OperationKey の switch が落ちる）。値を持つ鍵だけをここで引く。R は Ctrl+Shift+R の
// ルートを選ぶ操作のために値を持つ（#1495）ので、Shift なしの Ctrl+R（redo・レジスタの挿入）が
// Vim の鍵へ流れることもここで守る。
void verify_window_tables_pass_vim_keys()
{
    using core::OperationKey;
    constexpr std::array<OperationKey, 8> controlled{
        OperationKey::d, OperationKey::w, OperationKey::y, OperationKey::f,
        OperationKey::o, OperationKey::e, OperationKey::v, OperationKey::r};
    bool passes =
        !core::operation_for(core::KeyChord{false, false, OperationKey::tab}, core::EditMode::vim)
             .has_value() &&
        !core::operation_for(core::KeyChord{false, false, OperationKey::space}, core::EditMode::vim)
             .has_value() &&
        !core::tab_command_for(core::TabKey::control_w, core::EditMode::vim).has_value();
    for (const OperationKey key : controlled)
    {
        passes =
            passes &&
            !core::operation_for(core::KeyChord{true, false, key}, core::EditMode::vim).has_value();
    }
    expect(passes, "the operation, bookmark and tab tables let the fixture keys through to the "
                   "Vim keys in Vim mode (#1326)");
}

[[nodiscard]] Outcome outcome_of(EditorController &controller)
{
    const auto frame = controller.frame();
    const auto &state = controller.vim_state();
    const auto &unnamed = state.unnamed_register.value();
    const std::size_t scroll =
        state.scroll_lines.has_value() ? state.scroll_lines.value().value : 0U;
    const std::int64_t row = frame.lines.empty() ? 0 : frame.lines.front().screen_row;
    Outcome result{std::string{},
                   frame.caret.position.line.value,
                   frame.caret.position.column.value,
                   unnamed.text,
                   vim_register_kind(unnamed),
                   frame.first_visible.value,
                   row,
                   frame.horizontal,
                   scroll,
                   state.mode};
    std::get<0>(result) = whole_vim_body(controller);
    return result;
}

void prepare(Editing &editing, const VimFixture &fixture)
{
    open_vim_document(editing, std::string(fixture.text));
    arrange_vim_viewport(editing.controller(), fixture);
    apply_vim_fixture_settings(editing.controller(), fixture);
    store_vim_fixture_macro(editing.controller(), fixture);
}

[[nodiscard]] Outcome engine_outcome(const VimFixture &fixture, bool typed)
{
    Editing editing{vim_fixture_reading()};
    prepare(editing, fixture);
    if (typed)
    {
        vim_replay(editing.controller(), fixture.keys);
    }
    else
    {
        vim_normal(editing.controller(), fixture.keys);
    }
    return outcome_of(editing.controller());
}

// 窓と同じに鍵を 1 つずつ意図にして送り、1 鍵ごとに描く（WM_PAINT の frame）。
[[nodiscard]] std::expected<Outcome, std::size_t> window_outcome(const VimFixture &fixture)
{
    Editing editing{vim_fixture_reading()};
    prepare(editing, fixture);
    EditorController &controller = editing.controller();
    for (const core::VimKey &key : vim_keys_of(fixture.keys))
    {
        const WindowSend send =
            controller.command_line_active()
                ? command_line_send(key)
                : vim_send(key, controller.vim_state().mode, controller.completion_active());
        if (!send.has_value())
        {
            return std::unexpected(send.error());
        }
        const std::optional<app::EditorIntent> &intent = send.value();
        if (intent.has_value())
        {
            static_cast<void>(controller.apply(intent.value()));
            static_cast<void>(controller.frame());
        }
    }
    return outcome_of(controller);
}

void report_difference(const VimFixture &fixture, const Outcome &window, const Outcome &engine)
{
    std::fprintf(stderr,
                 "  window path %.*s\n    window: \"%s\" %zu:%zu reg \"%s\" top %zu mode %d\n"
                 "    engine: \"%s\" %zu:%zu reg \"%s\" top %zu mode %d\n",
                 static_cast<int>(fixture.name.size()), fixture.name.data(),
                 std::get<0>(window).c_str(), std::get<1>(window), std::get<2>(window),
                 std::get<3>(window).c_str(), std::get<5>(window),
                 static_cast<int>(std::get<9>(window)), std::get<0>(engine).c_str(),
                 std::get<1>(engine), std::get<2>(engine), std::get<3>(engine).c_str(),
                 std::get<5>(engine), static_cast<int>(std::get<9>(engine)));
}

void replay_on_window(const VimFixture &fixture, Tally &tally)
{
    const auto window = window_outcome(fixture);
    if (!window.has_value())
    {
        ++std::get<2>(tally).at(window.error());
        return;
    }
    ++std::get<0>(tally);
    const Outcome typed = engine_outcome(fixture, true);
    if (typed != engine_outcome(fixture, false))
    {
        ++std::get<1>(tally);
    }
    if (window.value() != typed)
    {
        ++std::get<3>(tally);
        report_difference(fixture, window.value(), typed);
    }
}

// 既定実行で必ず再生する fixture の接頭辞。窓の道の変異（#1323 の最初の形）で落ちる fixture は
// この名前で足し、並びの位置に頼らずに抽出へ入れる（#1356 のレビュー L4）。
constexpr std::string_view always_sampled = "window-path-";

// stride 件に 1 件（先頭から・決定的）と、接頭辞 always_sampled の全部。stride 1 は全件。
[[nodiscard]] bool sampled(const VimFixture &fixture, std::size_t index, std::size_t stride)
{
    return index % stride == 0U || fixture.name.starts_with(always_sampled);
}

// 再生した件数と、選んだ件数・選んだうちの always_sampled の件数を返す。
[[nodiscard]] std::tuple<Tally, std::size_t, std::size_t>
replayed_fixtures(std::span<const VimFixture> fixtures, std::size_t stride)
{
    Tally tally{};
    std::size_t chosen = 0;
    std::size_t pinned = 0;
    for (std::size_t index = 0; index < fixtures.size(); ++index)
    {
        if (!sampled(fixtures[index], index, stride))
        {
            continue;
        }
        ++chosen;
        pinned += fixtures[index].name.starts_with(always_sampled) ? 1U : 0U;
        replay_on_window(fixtures[index], tally);
    }
    return {tally, chosen, pinned};
}

// 件数は fixture の数との関係で断言する: 選んだ fixture は全部再生し（飛ばし 0）、食い違いは 0。
// 失敗で残りを捨てて engine の 2 本が分かれた件数は数えて出すだけ（その fixture も窓の道は打った鍵
// の道と件ごとに比べている）。
void verify_tally(const Tally &tally, std::size_t chosen, const char *label)
{
    const auto &[replayed, truncated, skipped, differing] = tally;
    std::size_t skipped_total = 0;
    for (const std::size_t count : skipped)
    {
        skipped_total += count;
    }
    std::fprintf(stderr,
                 "  %s: chose %zu, replayed %zu (truncated %zu), skipped %zu, differing %zu\n",
                 label, chosen, replayed, truncated, skipped_total, differing);
    for (std::size_t reason = 0; reason < skip_reasons.size(); ++reason)
    {
        if (skipped.at(reason) != 0U)
        {
            std::fprintf(stderr, "    skipped %zu: %.*s\n", skipped.at(reason),
                         static_cast<int>(skip_reasons.at(reason).size()),
                         skip_reasons.at(reason).data());
        }
    }
    expect(differing == 0U, "every replayed fixture reaches the engine path's text, caret, "
                            "register, viewport and mode on the window path (#1326)");
    // 補完の鍵を窓が送らない形（#1845）だけは飛ばしてよい。ほかの理由は 0 件。
    expect(replayed + skipped.at(completion_unsent) == chosen &&
               skipped_total == skipped.at(completion_unsent),
           "the window path replays every chosen fixture and skips only the completion keys "
           "the window does not send (#1326, #1845)");
}

// 飛ばす道を 1 件ずつ踏む小さな反例（#1356 のレビュー L3）。`<NL>` は WM_CHAR が捨てる制御文字、
// INSERT の `<C-a>` は窓が通常モードの表へ落とす鍵。どちらも窓の道では再生しない。補完の鍵
// （#1845）は、面が閉じている INSERT の `<C-e>` が通常モードの表へ落ち、面が閉じている `<C-p>` と
// NORMAL の `<C-n>` は窓が Vim の鍵を送らない。面が開いている間の `<C-p>` `<C-e>` は再生する。
void verify_skip_reasons()
{
    constexpr std::array<VimFixture, 6> skipping{
        {{"window-path-skip-control", "ab", "<NL>", "ab", 1, 1, "", "", std::nullopt},
         {"window-path-skip-insert-control", "ab", "i<C-a><Esc>", "ab", 1, 1, "", "", std::nullopt},
         {"window-path-skip-closed-ctrl-e", "ab", "i<C-e><Esc>", "ab", 1, 1, "", "", std::nullopt},
         {"window-path-skip-closed-ctrl-p", "ab a", "A<C-p><Esc>", "ab ab", 1, 5, "", "",
          std::nullopt},
         {"window-path-skip-normal-ctrl-n", "ab\ncd", "<C-n>", "ab\ncd", 2, 1, "", "",
          std::nullopt},
         {"window-path-open-ctrl-p", "ab ac a", "A<C-n><C-p><C-n><C-e><Esc>", "ab ac a", 1, 7, "",
          "", std::nullopt}}};
    Tally tally{};
    for (const VimFixture &fixture : skipping)
    {
        replay_on_window(fixture, tally);
    }
    expect(std::get<0>(tally) == 1U && std::get<3>(tally) == 0U &&
               std::get<2>(tally).at(untypable_control) == 1U &&
               std::get<2>(tally).at(insert_ordinary_control) == 2U &&
               std::get<2>(tally).at(completion_unsent) == 2U,
           "the window path skips a control character, an INSERT Ctrl key and a completion key "
           "the window does not send, each for its own reason, and replays the completion keys "
           "while the face is open (#1326, #1845)");
}

void verify_fixture_window_path(std::size_t stride)
{
    verify_window_tables_pass_vim_keys();
    verify_skip_reasons();
    const auto [main, chosen, pinned] = replayed_fixtures(vim_fixture_table(), stride);
    verify_tally(main, chosen, "fixtures");
    expect(pinned != 0U, "the window path always replays the fixtures named window-path- (#1326)");
    expect(stride != 1U || chosen == vim_fixture_table().size(),
           "the whole run chooses every fixture (#1326)");
    const auto [wrapped, wrapped_chosen, wrapped_pinned] =
        replayed_fixtures(vim_wrap_fixtures, stride);
    static_cast<void>(wrapped_pinned);
    verify_tally(wrapped, wrapped_chosen, "wrap fixtures");
    expect(stride != 1U || wrapped_chosen == vim_wrap_fixtures.size(),
           "the whole run chooses every wrap fixture (#1326)");
}
} // namespace

// 既定実行は並びの 40 件に 1 件（先頭から 0, 40, 80, …）と window-path- の全部。全件は
// nib_unit_scopes が `--vim-window-path-all` で回すので、守りは減らない。
void verify_vim_fixture_window_path_sample()
{
    verify_fixture_window_path(40U);
}

// 全件（名指しの scope `--vim-window-path-all`・nib_unit_scopes が回す）。
void verify_vim_fixture_window_path_all()
{
    verify_fixture_window_path(1U);
}
} // namespace nenenib::tests
