// よく知られた言語サーバーの表と、命令の行の書き方（LSP 段 S4・#1945）。
#include "KnownLanguageServers.hpp"

#include "JsonParse.hpp"
#include "JsonValue.hpp"
#include "KnownLanguageServer.hpp"
#include "Language.hpp"
#include "LanguageServerCandidate.hpp"
#include "LspJsonRead.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace nenenib::core
{
namespace
{
// 言語の束（行が書く言語）。
constexpr std::array c_family{Language::c, Language::cpp};
constexpr std::array python_only{Language::python};
constexpr std::array script_family{Language::typescript, Language::javascript};
constexpr std::array rust_only{Language::rust};
constexpr std::array go_only{Language::go};
constexpr std::array cs_only{Language::cs};
constexpr std::array lua_only{Language::lua};
constexpr std::array shell_only{Language::shell};
constexpr std::array json_only{Language::json};
constexpr std::array css_only{Language::css};
constexpr std::array html_only{Language::html};
constexpr std::array yaml_only{Language::yaml};
constexpr std::array dockerfile_only{Language::dockerfile};
constexpr std::array php_only{Language::php};
constexpr std::array markdown_only{Language::markdown};
constexpr std::array powershell_only{Language::powershell};

// 候補（探す順）。npm の物は包みの名前と bin の名前。
constexpr std::array clangd{LanguageServerCandidate{"clangd", "", ""}};
constexpr std::array python_servers{
    LanguageServerCandidate{"pyright-langserver", "pyright", "--stdio"},
    LanguageServerCandidate{"basedpyright-langserver", "", "--stdio"},
    LanguageServerCandidate{"basedpyright-langserver", "basedpyright", "--stdio"},
    LanguageServerCandidate{"pylsp", "", ""},
    LanguageServerCandidate{"jedi-language-server", "", ""}};
constexpr std::array typescript_server{
    LanguageServerCandidate{"typescript-language-server", "typescript-language-server", "--stdio"}};
constexpr std::array rust_analyzer{LanguageServerCandidate{"rust-analyzer", "", ""}};
constexpr std::array gopls{LanguageServerCandidate{"gopls", "", ""}};
constexpr std::array csharp_ls{LanguageServerCandidate{"csharp-ls", "", ""}};
constexpr std::array lua_server{LanguageServerCandidate{"lua-language-server", "", ""}};
constexpr std::array bash_server{
    LanguageServerCandidate{"bash-language-server", "bash-language-server", "start"}};
constexpr std::array json_server{LanguageServerCandidate{
    "vscode-json-language-server", "vscode-langservers-extracted", "--stdio"}};
constexpr std::array css_server{LanguageServerCandidate{"vscode-css-language-server",
                                                        "vscode-langservers-extracted", "--stdio"}};
constexpr std::array html_server{LanguageServerCandidate{
    "vscode-html-language-server", "vscode-langservers-extracted", "--stdio"}};
constexpr std::array yaml_server{
    LanguageServerCandidate{"yaml-language-server", "yaml-language-server", "--stdio"}};
constexpr std::array docker_server{
    LanguageServerCandidate{"docker-langserver", "dockerfile-language-server-nodejs", "--stdio"}};
constexpr std::array intelephense{
    LanguageServerCandidate{"intelephense", "intelephense", "--stdio"}};
constexpr std::array marksman{LanguageServerCandidate{"marksman", "", "server"}};
// PowerShell Editor Services は VS Code の PowerShell 拡張の modules の下のスクリプトを pwsh で
// 起こす（#2136）。`-NoProfile` は使う人の profile が標準出力に書いて流れを壊さないため、
// `-SessionDetailsPath NUL` は作業フォルダ（root）に session のファイルを書かせないため。
// Windows PowerShell 5.1 は `NUL` を書けずに起動で落ちるので候補にしない（probe の実測）。
constexpr std::array powershell_editor_services{LanguageServerCandidate{
    .program = "pwsh",
    .package = "",
    .arguments = "-HostName Nib -SessionDetailsPath NUL -Stdio -LanguageServiceOnly",
    .leading = "-NoLogo -NoProfile -NonInteractive -File",
    .extension = "ms-vscode.powershell",
    .script = "modules\\PowerShellEditorServices\\Start-EditorServices.ps1"}};

constexpr std::array table{
    KnownLanguageServer{"C / C++", c_family, clangd, "winget install LLVM.LLVM"},
    KnownLanguageServer{"Python", python_only, python_servers, "npm i -g pyright"},
    KnownLanguageServer{"TypeScript / JavaScript", script_family, typescript_server,
                        "npm i -g typescript-language-server typescript"},
    KnownLanguageServer{"Rust", rust_only, rust_analyzer, "rustup component add rust-analyzer"},
    KnownLanguageServer{"Go", go_only, gopls, "go install golang.org/x/tools/gopls@latest"},
    KnownLanguageServer{"C#", cs_only, csharp_ls, "dotnet tool install -g csharp-ls"},
    KnownLanguageServer{"Lua", lua_only, lua_server, ""},
    KnownLanguageServer{"Shell", shell_only, bash_server, "npm i -g bash-language-server"},
    KnownLanguageServer{"JSON", json_only, json_server, "npm i -g vscode-langservers-extracted"},
    KnownLanguageServer{"CSS", css_only, css_server, "npm i -g vscode-langservers-extracted"},
    KnownLanguageServer{"HTML", html_only, html_server, "npm i -g vscode-langservers-extracted"},
    KnownLanguageServer{"YAML", yaml_only, yaml_server, "npm i -g yaml-language-server"},
    KnownLanguageServer{"Dockerfile", dockerfile_only, docker_server,
                        "npm i -g dockerfile-language-server-nodejs"},
    KnownLanguageServer{"PHP", php_only, intelephense, "npm i -g intelephense"},
    KnownLanguageServer{"Markdown", markdown_only, marksman, ""},
    KnownLanguageServer{"PowerShell", powershell_only, powershell_editor_services,
                        "winget install Microsoft.PowerShell; code --install-extension "
                        "ms-vscode.powershell"}};

// 1 つの言語が 2 つの行に現れない（「使う」が同じ命令の行を 2 つの行から書き合わない）。
[[nodiscard]] consteval bool languages_listed_once()
{
    std::array<int, 64> seen{};
    for (const auto &row : table)
    {
        for (const Language language : row.languages)
        {
            ++seen.at(std::to_underlying(language));
        }
    }
    return std::ranges::all_of(seen, [](int count) { return count <= 1; }) &&
           std::ranges::none_of(table, [](const KnownLanguageServer &row)
                                { return row.languages.empty() || row.candidates.empty(); });
}
static_assert(languages_listed_once(), "every language appears in at most one row");
static_assert(known_language_servers_leading <= table.size(), "the leading rows are in the table");

// 空白（SP・HT）か。
[[nodiscard]] constexpr bool blank(char character) noexcept
{
    return character == ' ' || character == '\t';
}

[[nodiscard]] bool has_blank(std::string_view text) noexcept
{
    for (const char character : text)
    {
        if (blank(character))
        {
            return true;
        }
    }
    return false;
}

// 命令の行に書けない文字（`"` は語の囲み・改行は設定の行を割る・制御文字）。
[[nodiscard]] bool unwritable(std::string_view text) noexcept
{
    for (const char character : text)
    {
        if (character == '"' || static_cast<unsigned char>(character) < 0x20U)
        {
            return true;
        }
    }
    return false;
}

void append_word(std::string &line, std::string_view word)
{
    if (!line.empty())
    {
        line.push_back(' ');
    }
    if (has_blank(word))
    {
        line.push_back('"');
        line.append(word);
        line.push_back('"');
        return;
    }
    line.append(word);
}

// `@scope/name` の name の所。
[[nodiscard]] std::string_view unscoped(std::string_view package) noexcept
{
    if (package.empty() || package.front() != '@')
    {
        return package;
    }
    for (std::size_t at = 0; at < package.size(); ++at)
    {
        if (package.at(at) == '/')
        {
            return package.substr(at + 1);
        }
    }
    return package;
}

// 区切り（`/` か `\`）の前までの長さ。
[[nodiscard]] std::size_t segment_length(std::string_view rest) noexcept
{
    std::size_t end = 0;
    while (end < rest.size() && rest.at(end) != '/' && rest.at(end) != '\\')
    {
        ++end;
    }
    return end;
}

// 包みの外を指す段（`..`・ドライブの `:`）。
[[nodiscard]] bool escaping(std::string_view segment) noexcept
{
    return segment == ".." || std::ranges::find(segment, ':') != segment.end();
}

// 空か、区切りで始まる（絶対パスか UNC）。
[[nodiscard]] bool rooted(std::string_view path) noexcept
{
    return path.empty() || path.front() == '/' || path.front() == '\\';
}

// 段を `\` でつなぐ（空の段と `.` は落とす）。
void append_segment(std::string &joined, std::string_view segment)
{
    if (segment.empty() || segment == ".")
    {
        return;
    }
    joined += joined.empty() ? "" : "\\";
    joined.append(segment);
}

// 包みのフォルダからの相対パスを `\` の区切りに直す。段の `.` と空の段は落とし、`..`・先頭の
// 区切り・ドライブ・`"`・制御文字は断る。
[[nodiscard]] std::optional<std::string> contained_relative(std::string_view path)
{
    if (rooted(path) || unwritable(path))
    {
        return std::nullopt;
    }
    std::string joined;
    for (std::string_view rest = path; !rest.empty();)
    {
        const std::size_t end = segment_length(rest);
        const std::string_view segment = rest.substr(0, end);
        rest.remove_prefix(end == rest.size() ? end : end + 1);
        if (escaping(segment))
        {
            return std::nullopt;
        }
        append_segment(joined, segment);
    }
    return joined.empty() ? std::nullopt : std::optional{joined};
}

[[nodiscard]] constexpr bool digit(char character) noexcept
{
    return character >= '0' && character <= '9';
}

// 拡張のフォルダの名前 folder が `<extension>-<版>` の形なら版の所（数字の段を `.` でつないだ物・
// 段は 1 つ以上・空の段なし）。形が違えば値なし（`-preview-1.0` などの別の拡張も外れる）。
[[nodiscard]] std::optional<std::string_view> extension_version(std::string_view folder,
                                                                std::string_view extension) noexcept
{
    if (extension.empty() || folder.size() <= extension.size() + 1 ||
        !folder.starts_with(extension) || folder.at(extension.size()) != '-')
    {
        return std::nullopt;
    }
    const std::string_view version = folder.substr(extension.size() + 1);
    bool previous_dot = true;
    for (const char character : version)
    {
        if (character == '.' && previous_dot)
        {
            return std::nullopt;
        }
        if (character != '.' && !digit(character))
        {
            return std::nullopt;
        }
        previous_dot = character == '.';
    }
    return previous_dot ? std::nullopt : std::optional{version};
}

// 版の at から始まる段（数字の列）と、その次の段の始まり。
[[nodiscard]] std::pair<std::string_view, std::size_t> version_part(std::string_view version,
                                                                    std::size_t at) noexcept
{
    std::size_t end = at;
    while (end < version.size() && version.at(end) != '.')
    {
        ++end;
    }
    std::string_view part = version.substr(at, end - at);
    while (part.size() > 1 && part.front() == '0')
    {
        part.remove_prefix(1);
    }
    return {part, end + 1};
}

// 版 left が right より新しいか（段ごとに数として比べる・桁あふれしないよう先頭の 0 を落として
// 長さ → 文字の順で比べる・段の足りない方は 0 とみなす）。
[[nodiscard]] bool newer_version(std::string_view left, std::string_view right) noexcept
{
    std::size_t at_left = 0;
    std::size_t at_right = 0;
    while (at_left < left.size() || at_right < right.size())
    {
        const auto [part_left, next_left] = at_left < left.size()
                                                ? version_part(left, at_left)
                                                : std::pair{std::string_view{"0"}, left.size()};
        const auto [part_right, next_right] = at_right < right.size()
                                                  ? version_part(right, at_right)
                                                  : std::pair{std::string_view{"0"}, right.size()};
        if (part_left.size() != part_right.size())
        {
            return part_left.size() > part_right.size();
        }
        if (part_left != part_right)
        {
            return part_left > part_right;
        }
        at_left = next_left;
        at_right = next_right;
    }
    return false;
}
} // namespace

std::span<const KnownLanguageServer> known_language_servers() noexcept
{
    return table;
}

std::optional<std::string> npm_bin_script(std::string_view manifest, std::string_view package,
                                          std::string_view bin)
{
    const auto parsed = parse_json(manifest);
    if (!parsed.has_value())
    {
        return std::nullopt;
    }
    const JsonObject *object = json_object_of(parsed.value());
    if (object == nullptr)
    {
        return std::nullopt;
    }
    const auto entry = json_member(*object, "bin");
    if (!entry.has_value())
    {
        return std::nullopt;
    }
    const auto &value = entry.value().get().value;
    if (const auto *single = std::get_if<std::string>(&value))
    {
        return unscoped(package) == bin ? contained_relative(*single) : std::nullopt;
    }
    const auto *bins = std::get_if<JsonObject>(&value);
    const std::string *script = bins != nullptr ? json_text_member(*bins, bin) : nullptr;
    return script != nullptr ? contained_relative(*script) : std::nullopt;
}

bool extension_folder(std::string_view folder, std::string_view extension) noexcept
{
    return extension_version(folder, extension).has_value();
}

std::optional<std::size_t> newest_extension_folder(std::span<const std::string> folders,
                                                   std::string_view extension) noexcept
{
    std::optional<std::size_t> newest;
    std::string_view newest_version;
    for (std::size_t index = 0; index < folders.size(); ++index)
    {
        const auto version = extension_version(folders[index], extension);
        if (version.has_value() &&
            (!newest.has_value() || newer_version(version.value(), newest_version)))
        {
            newest = index;
            newest_version = version.value();
        }
    }
    return newest;
}

std::optional<std::string> language_server_command_text(std::string_view executable,
                                                        std::string_view leading,
                                                        std::string_view script,
                                                        std::string_view arguments)
{
    if (executable.empty() || unwritable(executable) || unwritable(leading) || unwritable(script) ||
        unwritable(arguments))
    {
        return std::nullopt;
    }
    std::string line;
    append_word(line, executable);
    if (!leading.empty())
    {
        line.push_back(' ');
        line.append(leading);
    }
    if (!script.empty())
    {
        append_word(line, script);
    }
    if (!arguments.empty())
    {
        line.push_back(' ');
        line.append(arguments);
    }
    return line;
}
} // namespace nenenib::core
