// scope `--entry-names` の単体テスト（ADR 0204 の決定 4）。エクスプローラーで作る・名前を変える
// ときの新しい名前の検査は core の純関数 entry_name_problem の 1 本。装置の予約名の表はリンクの
// 宛先と共用（device_name）。ファイルには触れない（在るかは adapter の OS の答え）。
#include "DeviceName.hpp"
#include "EntryName.hpp"
#include "EntryNameProblem.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using core::EntryNameProblem;

[[nodiscard]] bool refused(std::string_view name, EntryNameProblem problem)
{
    return core::entry_name_problem(name) == std::optional{problem};
}

void verify_usable_names()
{
    for (const std::string_view name :
         {"a.txt", "README", ".gitignore", "日本語のメモ.md", "a b.txt", " leading.txt", "a..b",
          "console.log", "nullable.ts", "com10.txt", "COM.txt"})
    {
        expect(!core::entry_name_problem(name).has_value(), "an ordinary name is usable");
    }
}

void verify_forbidden_names()
{
    expect(refused("", EntryNameProblem::empty), "an empty name is refused");
    expect(refused(".", EntryNameProblem::dot_name) && refused("..", EntryNameProblem::dot_name),
           ". and .. are refused as dot names");
    for (const std::string_view name : {"a\\b", "a/b", "a:b", "a*", "a?", "a\"b", "<a>", "a|b"})
    {
        expect(refused(name, EntryNameProblem::forbidden_character),
               "the marks Windows cannot keep in a name are refused");
    }
    expect(refused(std::string_view("a\x01"
                                    "b"),
                   EntryNameProblem::forbidden_character) &&
               refused("a\tb", EntryNameProblem::forbidden_character),
           "control characters are refused");
    expect(refused("a.", EntryNameProblem::trailing_dot_or_space) &&
               refused("a ", EntryNameProblem::trailing_dot_or_space) &&
               refused(" ", EntryNameProblem::trailing_dot_or_space),
           "a trailing dot or space is refused");
    expect(refused("\xFF", EntryNameProblem::invalid_text), "unreadable UTF-8 is refused");
}

void verify_reserved_names()
{
    for (const std::string_view name :
         {"CON", "con", "nul.txt", "Aux.md", "PRN", "COM1", "lpt0", "lpt9.log", "COM\xC2\xB9",
          "CONIN$", "conout$.txt", "NUL .txt"})
    {
        expect(refused(name, EntryNameProblem::reserved), "a device name is refused");
        expect(core::device_name(name), "the shared device table knows the name");
    }
    expect(!core::device_name("console") && !core::device_name("COM10"),
           "longer names that start like a device are not devices");
}

void verify_length()
{
    const std::string longest(core::entry_name_limit, 'a');
    expect(!core::entry_name_problem(longest).has_value(), "255 UTF-16 units are usable");
    expect(refused(longest + "a", EntryNameProblem::too_long), "256 UTF-16 units are refused");
    // あ は UTF-8 で 3 バイト・UTF-16 で 1 単位。😀 は UTF-8 で 4 バイト・UTF-16 で 2 単位。
    std::string kana;
    for (std::size_t index = 0; index < core::entry_name_limit; ++index)
    {
        kana += "\xE3\x81\x82";
    }
    expect(!core::entry_name_problem(kana).has_value(), "the limit counts UTF-16 units, not bytes");
    std::string faces;
    for (std::size_t index = 0; index < 128; ++index)
    {
        faces += "\xF0\x9F\x98\x80";
    }
    expect(refused(faces, EntryNameProblem::too_long),
           "a character outside the BMP counts as 2 UTF-16 units");
}
} // namespace

void verify_entry_names_scope()
{
    verify_usable_names();
    verify_forbidden_names();
    verify_reserved_names();
    verify_length();
}
} // namespace nenenib::tests
