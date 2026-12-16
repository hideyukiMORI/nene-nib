#include "LanguageTable.hpp"

#include "AsciiCase.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
// 名前の表（決定 3）。i 行目が i 番目の値の Vim の filetype 名で、language_name と
// language_of_name の 2 本が同じこの配列を読む。
constexpr std::array<std::string_view, 43> language_names{
    "text",       "markdown",   "html",      "c",      "cpp",        "python", "json",
    "javascript", "typescript", "yaml",      "toml",   "xml",        "css",    "ps1",
    "sh",         "cmake",      "gdscript",  "dosini", "gdresource", "cs",     "rust",
    "go",         "php",        "sql",       "lua",    "dockerfile", "java",   "kotlin",
    "dart",       "zig",        "terraform", "make",   "dosbatch",   "ruby",   "swift",
    "scala",      "haskell",    "elixir",    "r",      "perl",       "vue",    "svelte",
    "vb"};

static_assert(language_names.size() == language_count(),
              "language_names has one row for every Language");

// 拡張子の表（決定 2）。拡張子は小文字で書き、照合は ASCII の大文字小文字を畳む。txt の行は
// 表に無い拡張子と同じ plain だが、初版の表の 1 行として書いておく。
using LanguageExtension = std::pair<std::string_view, Language>;

constexpr std::array<LanguageExtension, 107> language_extensions{{
    {"md", Language::markdown},
    {"markdown", Language::markdown},
    {"html", Language::html},
    {"htm", Language::html},
    {"c", Language::c},
    {"h", Language::c},
    {"cpp", Language::cpp},
    {"cc", Language::cpp},
    {"cxx", Language::cpp},
    {"hpp", Language::cpp},
    {"hh", Language::cpp},
    {"hxx", Language::cpp},
    {"ipp", Language::cpp},
    {"py", Language::python},
    {"pyi", Language::python},
    {"json", Language::json},
    {"js", Language::javascript},
    {"mjs", Language::javascript},
    {"cjs", Language::javascript},
    {"jsx", Language::javascript},
    {"ts", Language::typescript},
    {"mts", Language::typescript},
    {"cts", Language::typescript},
    {"tsx", Language::typescript},
    {"yml", Language::yaml},
    {"yaml", Language::yaml},
    {"toml", Language::toml},
    {"xml", Language::xml},
    {"css", Language::css},
    {"ps1", Language::powershell},
    {"psm1", Language::powershell},
    {"psd1", Language::powershell},
    {"pssc", Language::powershell},
    {"sh", Language::shell},
    {"bash", Language::shell},
    {"zsh", Language::shell},
    {"cmake", Language::cmake},
    {"gd", Language::gdscript},
    {"ini", Language::dosini},
    {"tscn", Language::gdresource},
    {"tres", Language::gdresource},
    {"godot", Language::gdresource},
    {"import", Language::gdresource},
    {"cs", Language::cs},
    {"csx", Language::cs},
    {"cake", Language::cs},
    {"rs", Language::rust},
    {"go", Language::go},
    {"php", Language::php},
    {"php0", Language::php},
    {"php1", Language::php},
    {"php2", Language::php},
    {"php3", Language::php},
    {"php4", Language::php},
    {"php5", Language::php},
    {"php6", Language::php},
    {"php7", Language::php},
    {"php8", Language::php},
    {"php9", Language::php},
    {"phtml", Language::php},
    {"ctp", Language::php},
    {"phpt", Language::php},
    {"theme", Language::php},
    {"sql", Language::sql},
    {"lua", Language::lua},
    {"rockspec", Language::lua},
    {"dockerfile", Language::dockerfile},
    {"java", Language::java},
    {"jav", Language::java},
    {"kt", Language::kotlin},
    {"ktm", Language::kotlin},
    {"kts", Language::kotlin},
    {"dart", Language::dart},
    {"drt", Language::dart},
    {"zig", Language::zig},
    {"zon", Language::zig},
    {"tf", Language::terraform},
    {"tfvars", Language::terraform},
    {"mk", Language::make},
    {"mak", Language::make},
    {"bat", Language::batch},
    {"cmd", Language::batch},
    {"rb", Language::ruby},
    {"rbw", Language::ruby},
    {"gemspec", Language::ruby},
    {"rake", Language::ruby},
    {"ru", Language::ruby},
    {"swift", Language::swift},
    {"scala", Language::scala},
    {"hs", Language::haskell},
    {"hsc", Language::haskell},
    {"hsig", Language::haskell},
    {"ex", Language::elixir},
    {"exs", Language::elixir},
    {"r", Language::r},
    {"pl", Language::perl},
    {"pm", Language::perl},
    {"plx", Language::perl},
    {"psgi", Language::perl},
    {"vue", Language::vue},
    {"svelte", Language::svelte},
    {"vb", Language::visual_basic},
    {"bas", Language::visual_basic},
    {"cls", Language::visual_basic},
    {"frm", Language::visual_basic},
    {"vbs", Language::visual_basic},
    {"txt", Language::plain},
}};

// 名前の表にも拡張子の表にも無い呼び名（#1858・Markdown の囲みのコードの info string で
// よく書かれるもの）。language_of_label だけが読む。
constexpr std::array<LanguageExtension, 14> language_aliases{{
    {"c++", Language::cpp},
    {"shell", Language::shell},
    {"powershell", Language::powershell},
    {"pwsh", Language::powershell},
    {"golang", Language::go},
    {"csharp", Language::cs},
    {"c#", Language::cs},
    {"docker", Language::dockerfile},
    {"makefile", Language::make},
    {"batch", Language::batch},
    {"hcl", Language::terraform},
    {"visualbasic", Language::visual_basic},
    {"vba", Language::visual_basic},
    {"vbscript", Language::visual_basic},
}};

[[nodiscard]] consteval bool aliases_are_new() noexcept
{
    return std::ranges::none_of(
        language_aliases,
        [](const LanguageExtension &alias)
        {
            return std::ranges::find(language_names, alias.first) != language_names.end() ||
                   std::ranges::any_of(language_extensions, [&alias](const LanguageExtension &row)
                                       { return row.first == alias.first; });
        });
}

static_assert(aliases_are_new(), "language_aliases holds only names absent from the other tables");

// 拡張子の列だけを写した表（ADR 0154 の追補 2026-10-28・#849）。ダイアログの絞り込みが読む。
constexpr auto listed_extensions = []
{
    std::array<std::string_view, language_extensions.size()> listed{};
    std::ranges::transform(language_extensions, listed.begin(),
                           [](const LanguageExtension &row) { return row.first; });
    return listed;
}();

[[nodiscard]] consteval bool extensions_are_distinct() noexcept
{
    auto sorted = listed_extensions;
    std::ranges::sort(sorted);
    return std::ranges::adjacent_find(sorted) == sorted.end();
}

static_assert(extensions_are_distinct(), "language_extensions has no duplicate extension");
static_assert(std::ranges::find(listed_extensions, std::string_view{"txt"}) !=
                  listed_extensions.end(),
              "the dialog filter lists the plain txt extension");

// 拡張子ではなく名前で決まる行（決定 2）。照合は拡張子と同じく ASCII の大文字小文字を畳む。
// Dockerfile と Containerfile（#860）と `.luacheckrc` と shell の設定の 6 つ（#864）は Vim の
// filetype.vim の名前の行（Vim は `.bashrc` などを bash・`.zshrc` `.zprofile` を zsh にするが、
// Nib は `.zsh` と同じく shell の 1 つに畳む）。`Makefile` `GNUmakefile`、Ruby の `Gemfile` など 5
// つ、 Elixir の `mix.lock`、R の `.Rprofile` `Rprofile` も filetype.vim の名前の行（2026-11-20）。
using LanguageName = std::pair<std::string_view, Language>;

constexpr std::array<LanguageName, 20> language_file_names{{
    {"CMakeLists.txt", Language::cmake},
    {"Dockerfile", Language::dockerfile},
    {"Containerfile", Language::dockerfile},
    {".luacheckrc", Language::lua},
    {".bashrc", Language::shell},
    {".bash_profile", Language::shell},
    {".bash_logout", Language::shell},
    {".profile", Language::shell},
    {".zshrc", Language::shell},
    {".zprofile", Language::shell},
    {"Makefile", Language::make},
    {"GNUmakefile", Language::make},
    {"Gemfile", Language::ruby},
    {"Rakefile", Language::ruby},
    {"Vagrantfile", Language::ruby},
    {"Podfile", Language::ruby},
    {"Brewfile", Language::ruby},
    {"mix.lock", Language::elixir},
    {".Rprofile", Language::r},
    {"Rprofile", Language::r},
}};

// 名前の末尾で決まる行（#864）。Vim の filetype.vim の `*.cmake.in`。拡張子の表を 2 段にせず、
// 名前の行の次に 1 本だけ照合する（照合は ASCII の大文字小文字を畳む）。
constexpr std::string_view cmake_template_suffix = ".cmake.in";

// 拡張子の表に当たらなかった名前の頭（#860）。Vim の filetype.vim の最後の節
// `Dockerfile.*` `Containerfile.*`（StarSetf）と同じく、拡張子の表が先に勝つ。
constexpr std::array<std::string_view, 2> dockerfile_prefixes{"Dockerfile.", "Containerfile."};

[[nodiscard]] constexpr bool is_separator(char byte) noexcept
{
    return byte == '\\' || byte == '/';
}

[[nodiscard]] constexpr bool is_dot(char byte) noexcept
{
    return byte == '.';
}

using BytePredicate = bool (*)(char) noexcept;

// text の中で最後に is_mark が真になるバイトの位置。標準の後ろからの検索（find_last_of・rfind）は
// MSVC STL の __std_find_last_* を core の外へ出すので、素の逆走査で書く（ARC-003）。
[[nodiscard]] constexpr std::optional<std::size_t> last_where(std::string_view text,
                                                              BytePredicate is_mark) noexcept
{
    for (std::size_t index = text.size(); index > 0; --index)
    {
        if (is_mark(text[index - 1]))
        {
            return index - 1;
        }
    }
    return std::nullopt;
}

[[nodiscard]] constexpr std::string_view file_name_of(std::string_view path) noexcept
{
    const auto separator = last_where(path, is_separator);
    return separator.has_value() ? path.substr(separator.value() + 1) : path;
}

// C と C++ のヘッダの拡張子（#1390・エクスプローラーの印の色がソースと分ける）。どれも拡張子の表で
// c か cpp の行にあることを下の static_assert が守る（表の外の拡張子をヘッダと呼ばない）。
constexpr std::array<std::string_view, 4> header_extensions{"h", "hh", "hpp", "hxx"};

[[nodiscard]] consteval bool headers_are_c_or_cpp() noexcept
{
    return std::ranges::all_of(header_extensions,
                               [](std::string_view header)
                               {
                                   return std::ranges::any_of(
                                       language_extensions,
                                       [header](const LanguageExtension &row)
                                       {
                                           return row.first == header &&
                                                  (row.second == Language::c ||
                                                   row.second == Language::cpp);
                                       });
                               });
}

static_assert(headers_are_c_or_cpp(), "every header extension is a C or C++ row of the table");
} // namespace

Language language_of_path(std::string_view path) noexcept
{
    const auto name = file_name_of(path);
    const auto named = std::ranges::find_if(language_file_names, [name](const LanguageName &row)
                                            { return ascii_equal_ignoring_case(name, row.first); });
    if (named != language_file_names.end())
    {
        return named->second;
    }
    if (name.size() >= cmake_template_suffix.size() &&
        ascii_equal_ignoring_case(name.substr(name.size() - cmake_template_suffix.size()),
                                  cmake_template_suffix))
    {
        return Language::cmake;
    }
    const auto dot = last_where(name, is_dot);
    const auto extension = dot.has_value() ? name.substr(dot.value() + 1) : std::string_view{};
    const auto found =
        std::ranges::find_if(language_extensions, [extension](const LanguageExtension &row)
                             { return ascii_equal_ignoring_case(extension, row.first); });
    if (dot.has_value() && found != language_extensions.end())
    {
        return found->second;
    }
    const bool dockerfile =
        std::ranges::any_of(dockerfile_prefixes, [name](std::string_view prefix)
                            { return ascii_prefix_ignoring_case(name, prefix); });
    return dockerfile ? Language::dockerfile : Language::plain;
}

bool header_of_path(std::string_view path) noexcept
{
    const auto name = file_name_of(path);
    const auto dot = last_where(name, is_dot);
    if (!dot.has_value())
    {
        return false;
    }
    const auto extension = name.substr(dot.value() + 1);
    return std::ranges::any_of(header_extensions, [extension](std::string_view header)
                               { return ascii_equal_ignoring_case(extension, header); });
}

std::string_view language_name(Language language) noexcept
{
    return language_names[std::to_underlying(language)];
}

std::optional<Language> language_of_name(std::string_view name) noexcept
{
    const auto found = std::ranges::find(language_names, name);
    if (found == language_names.end())
    {
        return std::nullopt;
    }
    return static_cast<Language>(std::distance(language_names.begin(), found));
}

std::optional<Language> language_of_label(std::string_view label) noexcept
{
    const auto named = language_of_name(label);
    if (named.has_value())
    {
        return named;
    }
    const auto row = [label](const LanguageExtension &entry) { return entry.first == label; };
    const auto extension = std::ranges::find_if(language_extensions, row);
    if (extension != language_extensions.end())
    {
        return extension->second;
    }
    const auto alias = std::ranges::find_if(language_aliases, row);
    if (alias != language_aliases.end())
    {
        return alias->second;
    }
    return std::nullopt;
}

std::span<const std::string_view> all_language_names() noexcept
{
    return language_names;
}

std::span<const std::string_view> listed_language_extensions() noexcept
{
    return listed_extensions;
}

std::string file_dialog_pattern()
{
    std::string pattern;
    for (const auto extension : listed_extensions)
    {
        if (!pattern.empty())
        {
            pattern += ';';
        }
        pattern += "*.";
        pattern += extension;
    }
    return pattern;
}
} // namespace nenenib::core
