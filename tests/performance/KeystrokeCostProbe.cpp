#include "KeystrokeCostProbe.hpp"

#include "Column.hpp"
#include "CountedHeap.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FilePath.hpp"
#include "InsertText.hpp"
#include "KeystrokeAllocationBudgets.hpp"
#include "LineNumber.hpp"
#include "Milestone.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "ProbeWorkload.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerEvent.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TextPosition.hpp"
#include "VimCharacter.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests::performance
{
namespace
{
constexpr std::size_t document_lines = 1000;
constexpr std::size_t typed_line = 500;
constexpr std::size_t diagnostic_count = 100;
constexpr std::size_t shown_irregular = 8;
constexpr std::string_view text_path = "C:\\nib-probe\\keys.txt";
constexpr std::string_view other_path = "C:\\nib-probe\\other.txt";
constexpr std::string_view source_path = "C:\\nib-probe\\keys.cpp";
constexpr std::string_view source_uri = "file:///C:/nib-probe/keys.cpp";
constexpr std::string_view server_command = R"("C:\nib-probe\clangd.exe")";
constexpr std::string_view initialized =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"textDocumentSync":2}}})";

using KeyCounts = std::array<std::uint64_t, counted_keys>;

[[nodiscard]] std::string_view label_of(KeystrokeCostWorkload workload) noexcept
{
    switch (workload)
    {
    case KeystrokeCostWorkload::ordinary_empty:
        return "ordinary-empty";
    case KeystrokeCostWorkload::ordinary_middle:
        return "ordinary-1000-lines";
    case KeystrokeCostWorkload::vim_insert_middle:
        return "vim-insert-1000-lines";
    case KeystrokeCostWorkload::language_diagnostics:
        return "lsp-diagnostics-100";
    case KeystrokeCostWorkload::split_other_document:
        return "split-other-document";
    case KeystrokeCostWorkload::frame_after_key:
        return "frame-after-key";
    }
    std::unreachable();
}

[[nodiscard]] core::FilePath path_of(std::string_view path)
{
    return core::FilePath::parse(path).value();
}

// 1,000 行の C++ の形の本文（1 行 50 byte 前後・LF・最後に改行）。
[[nodiscard]] std::string lines_text()
{
    std::string text;
    for (std::size_t line = 0; line < document_lines; ++line)
    {
        text += std::format("    int value_{0} = {0} + other_{0}; // probe line\n", line);
    }
    return text;
}

// 10 行おきの 100 件の診断（error と warning を交互・SSO に収まらない 80 byte 前後の文）。
[[nodiscard]] std::string diagnostics_json()
{
    std::string json = "[";
    for (std::size_t index = 0; index < diagnostic_count; ++index)
    {
        json += std::format(
            R"({}{{"range":{{"start":{{"line":{},"character":8}},"end":{{"line":{},"character":13}}}},)"
            R"("severity":{},"message":"variable 'value_{}' is declared here but its value is never read afterwards"}})",
            index == 0 ? "" : ",", index * 10, index * 10, 1 + index % 2, index * 10);
    }
    return json + "]";
}

[[nodiscard]] SettingsReading settings_of(KeystrokeCostWorkload workload)
{
    if (workload != KeystrokeCostWorkload::language_diagnostics)
    {
        return SettingsReading{std::nullopt};
    }
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{server_command}}};
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

[[nodiscard]] bool opened_at_middle(Editing &editing, std::string_view path,
                                    const std::string &input)
{
    editing.files().hold_at(std::string{path}, Bytes{input});
    const auto opened = editing.controller().apply(application::OpenDocument{path_of(path)});
    if (opened.document.last_failure.has_value())
    {
        return false;
    }
    static_cast<void>(editing.controller().apply(application::PlaceCaret{
        core::TextPosition{core::LineNumber{typed_line}, core::Column{1}},
        core::SelectionAnchoring::collapse}));
    return editing.controller().frame().caret.position.line.value == typed_line;
}

void served(Editing &editing, application::ServerEvent event)
{
    editing.language_server().serve(std::move(event));
    static_cast<void>(editing.controller().apply(application::WorkCompleted{}));
}

// 替え玉のサーバーを起こし、initialize に答えて、100 件の診断を届かせる。
[[nodiscard]] bool diagnosed(Editing &editing, const std::string &input)
{
    if (!opened_at_middle(editing, source_path, input) ||
        editing.language_server().launches().size() != 1)
    {
        return false;
    }
    served(editing, application::ServerStarted{});
    served(editing, application::ServerMessage{std::string{initialized}});
    editing.language_server().publish(source_uri, 0, diagnostics_json());
    static_cast<void>(editing.controller().apply(application::WorkCompleted{}));
    const auto counts = editing.controller().frame().diagnostic_counts;
    return counts.errors + counts.warnings == diagnostic_count;
}

// 1 枠目に keys.txt を開いて分け、操作中の枠で other.txt を開く（もう 1 つの枠は keys.txt）。
[[nodiscard]] bool split_apart(Editing &editing, const std::string &input)
{
    if (!opened_at_middle(editing, text_path, input))
    {
        return false;
    }
    static_cast<void>(
        editing.controller().apply(application::SplitPane{core::SplitLayout::vertical}));
    if (!opened_at_middle(editing, other_path, input))
    {
        return false;
    }
    const auto frame = editing.controller().frame();
    return frame.layout == core::SplitLayout::vertical && frame.other.has_value() &&
           frame.tabs.size() == 2;
}

[[nodiscard]] bool vim_inserting(Editing &editing, const std::string &input)
{
    static_cast<void>(editing.controller().apply(application::SelectEditMode{core::EditMode::vim}));
    if (!opened_at_middle(editing, text_path, input))
    {
        return false;
    }
    static_cast<void>(
        editing.controller().apply(application::VimKeyPress{core::VimCharacter{U'i'}}));
    return editing.controller().frame().vim_mode == core::VimMode::insert;
}

[[nodiscard]] bool prepared(Editing &editing, KeystrokeCostWorkload workload,
                            const std::string &input)
{
    static_cast<void>(editing.controller().apply(application::VisibleLines{30}));
    switch (workload)
    {
    case KeystrokeCostWorkload::ordinary_empty:
        return true;
    case KeystrokeCostWorkload::ordinary_middle:
    case KeystrokeCostWorkload::frame_after_key:
        return opened_at_middle(editing, text_path, input);
    case KeystrokeCostWorkload::vim_insert_middle:
        return vim_inserting(editing, input);
    case KeystrokeCostWorkload::language_diagnostics:
        return diagnosed(editing, input);
    case KeystrokeCostWorkload::split_other_document:
        return split_apart(editing, input);
    }
    std::unreachable();
}

void typed(Editing &editing, KeystrokeCostWorkload workload)
{
    if (workload == KeystrokeCostWorkload::vim_insert_middle)
    {
        static_cast<void>(
            editing.controller().apply(application::VimKeyPress{core::VimCharacter{U'a'}}));
        return;
    }
    static_cast<void>(editing.controller().apply(application::InsertText{"a"}));
}

// 数えない側の一歩（frame_after_key の打鍵）。
void uncounted_step(Editing &editing, KeystrokeCostWorkload workload)
{
    if (workload == KeystrokeCostWorkload::frame_after_key)
    {
        typed(editing, workload);
    }
}

// 数える側の一歩（frame_after_key は frame・ほかは打鍵）。frame の値もこの中で捨てる。
void counted_step(Editing &editing, KeystrokeCostWorkload workload)
{
    if (workload == KeystrokeCostWorkload::frame_after_key)
    {
        static_cast<void>(editing.controller().frame());
        return;
    }
    typed(editing, workload);
}

// 全部の打鍵が本文に入ったか（キャレットの行と桁・言語サーバーへの didChange の数）。
[[nodiscard]] bool typed_all(Editing &editing, KeystrokeCostWorkload workload)
{
    constexpr std::size_t keys = warmup_keys + counted_keys;
    const auto frame = editing.controller().frame();
    const std::size_t line =
        workload == KeystrokeCostWorkload::ordinary_empty ? std::size_t{1} : typed_line;
    if (frame.caret.position.line.value != line || frame.caret.position.column.value != keys + 1)
    {
        return false;
    }
    return workload != KeystrokeCostWorkload::language_diagnostics ||
           editing.language_server().notifications("textDocument/didChange").size() >= keys;
}

// 並べた列で最も多く現れる値。
[[nodiscard]] std::uint64_t modal_of(const std::vector<std::uint64_t> &sorted)
{
    std::uint64_t modal = sorted.front();
    std::size_t best = 0;
    for (std::size_t at = 0; at < sorted.size();)
    {
        std::size_t end = at;
        while (end < sorted.size() && sorted.at(end) == sorted.at(at))
        {
            ++end;
        }
        if (end - at > best)
        {
            best = end - at;
            modal = sorted.at(at);
        }
        at = end;
    }
    return modal;
}

// 打鍵ごとの回数で、最も多い値と違う打鍵（揺れ）を shown_irregular 件まで書く。
void report_irregular(const KeyCounts &counts)
{
    std::vector<std::uint64_t> sorted(counts.begin(), counts.end());
    std::ranges::sort(sorted);
    const std::uint64_t modal = modal_of(sorted);
    std::cerr << " perKeyMin=" << sorted.front() << " perKeyMax=" << sorted.back()
              << " perKeyModal=" << modal << " irregularKeys="
              << static_cast<std::size_t>(std::ranges::count_if(
                     counts, [modal](std::uint64_t value) { return value != modal; }));
    std::size_t shown = 0;
    for (std::size_t key = 0; key < counts.size() && shown < shown_irregular; ++key)
    {
        if (counts.at(key) != modal)
        {
            std::cerr << (shown == 0 ? " at=" : ",") << key << ':' << counts.at(key);
            ++shown;
        }
    }
}

// 数えた値と上限を書き、上限を越えたかを返す（判定しない構成は越えても false）。
[[nodiscard]] bool reported_over(KeystrokeCostWorkload workload, const KeyCounts &counts,
                                 std::uint64_t bytes)
{
    std::uint64_t allocations = 0;
    for (const std::uint64_t count : counts)
    {
        allocations += count;
    }
    const auto budget = allocation_budget(workload);
    const auto byte_budget = allocated_bytes_budget(workload);
    const bool over = allocations > budget || bytes > byte_budget;
    const bool below = allocations < budget || bytes < byte_budget;
    std::cerr << "keystroke-cost " << label_of(workload) << ": keys=" << counted_keys
              << " allocations=" << allocations << " (budget " << budget << ") bytes=" << bytes
              << " (budget " << byte_budget << ")";
    report_irregular(counts);
    std::cerr << (!allocation_budgets_judged ? " not judged in this configuration"
                  : over                     ? " OVER BUDGET"
                  : below                    ? " below budget: lower the table"
                                             : "")
              << '\n';
    return allocation_budgets_judged && over;
}
} // namespace

std::string keystroke_cost_input(KeystrokeCostWorkload workload)
{
    return workload == KeystrokeCostWorkload::ordinary_empty ? std::string{} : lines_text();
}

std::expected<std::uint64_t, ProbeFailure> keystroke_cost(KeystrokeCostWorkload workload,
                                                          const std::string &input,
                                                          application::TimingPort &timing)
{
    Editing editing(settings_of(workload));
    if (input != keystroke_cost_input(workload) || !prepared(editing, workload, input))
    {
        return std::unexpected(ProbeFailure::wrong_result);
    }
    for (std::size_t key = 0; key < warmup_keys; ++key)
    {
        uncounted_step(editing, workload);
        counted_step(editing, workload);
    }
    KeyCounts counts{};
    std::uint64_t bytes = 0;
    timing.mark(core::Milestone::probe_started);
    for (std::size_t key = 0; key < counted_keys; ++key)
    {
        uncounted_step(editing, workload);
        start_heap_count();
        counted_step(editing, workload);
        counts.at(key) = counted_heap_allocations();
        bytes += counted_heap_allocated_bytes();
        stop_heap_count();
    }
    timing.mark(core::Milestone::probe_finished);
    if (!typed_all(editing, workload))
    {
        return std::unexpected(ProbeFailure::wrong_result);
    }
    if (reported_over(workload, counts, bytes))
    {
        return std::unexpected(ProbeFailure::over_budget);
    }
    return checksum_of(input) ^ (warmup_keys + counted_keys);
}
} // namespace nenenib::tests::performance
