// core の単体テスト（ADR 0042 決定 3）。本文・キャレット・履歴・表示値・テーマ・配置。
#include "Appearance.hpp"
#include "BodyLayout.hpp"
#include "BuiltinTheme.hpp"
#include "BuiltinThemes.hpp"
#include "CaretMotion.hpp"
#include "CaretMove.hpp"
#include "Column.hpp"
#include "DevicePixels.hpp"
#include "DisplayText.hpp"
#include "DisplayWidthRange.hpp"
#include "Document.hpp"
#include "Edit.hpp"
#include "EditBoundary.hpp"
#include "EditHistory.hpp"
#include "EditMode.hpp"
#include "EncodingFailure.hpp"
#include "FilePath.hpp"
#include "FontSize.hpp"
#include "HistoryFailure.hpp"
#include "Language.hpp"
#include "LayoutRect.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "Milestone.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Palette.hpp"
#include "RgbColor.hpp"
#include "RgbaColor.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScrollBounds.hpp"
#include "ScrollExtent.hpp"
#include "ScrollFollow.hpp"
#include "Selection.hpp"
#include "SelectionPresence.hpp"
#include "SelectionSpan.hpp"
#include "StatusBarHit.hpp"
#include "StatusBarLayout.hpp"
#include "StatusItems.hpp"
#include "SyntaxPalette.hpp"
#include "TabTitle.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "TextFailure.hpp"
#include "TextPosition.hpp"
#include "Theme.hpp"
#include "ThemeDerivation.hpp"
#include "ThemeExpectations.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarInput.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarTarget.hpp"
#include "Utf16.hpp"
#include "Utf8.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::Document;
using nenenib::application::save_state_of;
using nenenib::core::absorbed;
using nenenib::core::Appearance;
using nenenib::core::body_layout;
using nenenib::core::body_line_rect;
using nenenib::core::builtin_themes;
using nenenib::core::BuiltinTheme;
using nenenib::core::byte_order_mark;
using nenenib::core::CaretMotion;
using nenenib::core::CaretMoveRequest;
using nenenib::core::CaretUnit;
using nenenib::core::code_point_at;
using nenenib::core::code_point_count;
using nenenib::core::collapsed_at;
using nenenib::core::Column;
using nenenib::core::contains;
using nenenib::core::derive_ui;
using nenenib::core::detect_encoding;
using nenenib::core::detect_line_ending;
using nenenib::core::DisplayText;
using nenenib::core::Edit;
using nenenib::core::EditBoundary;
using nenenib::core::EditHistory;
using nenenib::core::EditMode;
using nenenib::core::encoding_label;
using nenenib::core::EncodingFailure;
using nenenib::core::FilePath;
using nenenib::core::first_visible_for_caret;
using nenenib::core::first_visible_with_margin;
using nenenib::core::first_visible_within;
using nenenib::core::has_control_character;
using nenenib::core::has_selection;
using nenenib::core::height_of;
using nenenib::core::HistoryFailure;
using nenenib::core::is_boundary;
using nenenib::core::is_empty;
using nenenib::core::LayoutRect;
using nenenib::core::line_ending_label;
using nenenib::core::LineEnding;
using nenenib::core::LineNumber;
using nenenib::core::Milestone;
using nenenib::core::milestone_name;
using nenenib::core::moved_caret;
using nenenib::core::newline_of;
using nenenib::core::next_code_point;
using nenenib::core::Offset;
using nenenib::core::OffsetRange;
using nenenib::core::Palette;
using nenenib::core::palette_for;
using nenenib::core::previous_code_point;
using nenenib::core::RgbaColor;
using nenenib::core::RgbColor;
using nenenib::core::SaveState;
using nenenib::core::Selection;
using nenenib::core::selection_range;
using nenenib::core::SelectionPresence;
using nenenib::core::status_bar_hit;
using nenenib::core::status_bar_layout;
using nenenib::core::status_items_for;
using nenenib::core::StatusBarHit;
using nenenib::core::SyntaxPalette;
using nenenib::core::tab_close_rect;
using nenenib::core::tab_rect;
using nenenib::core::tab_title_for;
using nenenib::core::tab_visible;
using nenenib::core::tabs_scrolled_by;
using nenenib::core::tabs_scrolled_into_view;
using nenenib::core::TextBuffer;
using nenenib::core::TextEncoding;
using nenenib::core::TextFailure;
using nenenib::core::TextPosition;
using nenenib::core::Theme;
using nenenib::core::theme_for;
using nenenib::core::theme_named;
using nenenib::core::theme_of;
using nenenib::core::title_bar_layout;
using nenenib::core::title_bar_target;
using nenenib::core::TitleBarHit;
using nenenib::core::TitleBarInput;
using nenenib::core::TitleBarLayout;
using nenenib::core::TitleBarTarget;
using nenenib::core::to_pixels;
using nenenib::core::to_utf16;
using nenenib::core::to_utf8;
using nenenib::core::toggled;
using nenenib::core::validate_utf8;
using nenenib::core::width_of;
using nenenib::core::without_byte_order_mark;

void expect_rejected(std::string_view text, TextFailure reason, const char *description)
{
    const auto parsed = DisplayText::parse(text);
    expect(!parsed.has_value() && parsed.error() == reason, description);
}

void expect_accepted(std::string_view text, std::size_t code_points, const char *description)
{
    const auto parsed = DisplayText::parse(text);
    expect(parsed.has_value() && parsed.value().text() == text &&
               parsed.value().code_point_count() == code_points,
           description);
}

void verify_display_text_accepts_multibyte()
{
    // 2 バイト: U+00A9 / 3 バイト: 日本語 / 3 バイト: U+E000（サロゲート上限の直後） /
    // 4 バイト: U+1F58B（万年筆の絵文字）。
    expect_accepted("\xC2\xA9", 1, "two-byte sequence is accepted");
    expect_accepted("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", 3, "Japanese is accepted");
    expect_accepted("\xEE\x80\x80", 1, "code point just above the surrogate range is accepted");
    expect_accepted("\xF0\x9F\x96\x8B", 1, "four-byte emoji is accepted");
    expect_accepted("\xF4\x8F\xBF\xBF", 1, "U+10FFFF is accepted");
}

void verify_display_text_lengths()
{
    const std::string longest(DisplayText::maximum_bytes, 'a');
    expect_accepted(longest, DisplayText::maximum_bytes, "256 bytes exactly is accepted");
    const std::string overlong(DisplayText::maximum_bytes + 1, 'a');
    expect_rejected(overlong, TextFailure::too_long, "257 bytes is rejected");
    const auto mixed = fixed_text("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"
                                  "ab");
    expect(mixed.text().size() == 11 && mixed.code_point_count() == 5,
           "code points are counted, not bytes");
}

void verify_display_text_rejects()
{
    expect_rejected("", TextFailure::empty, "the empty string is rejected");
    expect_rejected("\x01", TextFailure::control_character, "C0 control is rejected");
    expect_rejected("\x7F", TextFailure::control_character, "DEL is rejected");
    expect_rejected("\x80", TextFailure::invalid_utf8, "a lone continuation byte is rejected");
    expect_rejected("\xFF", TextFailure::invalid_utf8, "0xFF is never a lead byte");
    expect_rejected("\xC0\x80", TextFailure::invalid_utf8, "overlong encoding is rejected");
    expect_rejected("\xE6\x97", TextFailure::invalid_utf8, "a truncated sequence is rejected");
    expect_rejected("\xE6\x28\xA5", TextFailure::invalid_utf8,
                    "a broken continuation byte is rejected");
    expect_rejected("\xED\xA0\x80", TextFailure::invalid_utf8, "surrogates are rejected");
    expect_rejected("\xF5\x80\x80\x80", TextFailure::invalid_utf8, "above U+10FFFF is rejected");
}

// ---------------------------------------------------------------- Utf8

void verify_utf8_validation()
{
    expect(validate_utf8("").value() == 0, "the empty string has no code points");
    expect(validate_utf8("ab\xE6\x97\xA5").value() == 3, "mixed widths are counted once each");
    expect(validate_utf8("\n\t\r").value() == 3, "the buffer accepts the control bytes it needs");
    expect(!validate_utf8("\xC0\x80").has_value(), "overlong encoding is rejected");
    expect(validate_utf8("\xF0\x28\x8C\xBC").error() == TextFailure::invalid_utf8,
           "a broken four-byte sequence is rejected");
}

void verify_utf8_ascii_byte_tails(char byte)
{
    for (std::size_t offset = 0; offset < 16; ++offset)
    {
        for (std::size_t length = 0; length <= 33; ++length)
        {
            const std::string storage =
                std::string(offset, 'x') + std::string(length, byte) + "\xFF";
            const std::string_view input = std::string_view(storage).substr(offset, length);
            const auto result = validate_utf8(input);
            expect(result.has_value() && result.value() == length,
                   "ASCII subviews count NUL and tails without reading the next invalid byte");
        }
    }
}

void verify_utf8_ascii_tails()
{
    constexpr std::array<char, 3> bytes{'a', '\0', '\x7F'};
    for (const char byte : bytes)
    {
        verify_utf8_ascii_byte_tails(byte);
    }
}

void verify_utf8_ascii_to_multibyte()
{
    constexpr std::array<std::string_view, 8> scalars{
        "\x7F",         "\xC2\x80",     "\xDF\xBF",         "\xE0\xA0\x80",
        "\xED\x9F\xBF", "\xEE\x80\x80", "\xF0\x90\x80\x80", "\xF4\x8F\xBF\xBF"};
    for (std::size_t prefix = 0; prefix <= 24; ++prefix)
    {
        for (const std::string_view scalar : scalars)
        {
            const std::string input = std::string(prefix, 'a') + std::string(scalar) +
                                      std::string(17, 'b') + std::string(scalar);
            const auto result = validate_utf8(input);
            expect(result.has_value() && result.value() == prefix + 19,
                   "valid scalar ranges retain their count at every ASCII word boundary");
        }
    }
}

void verify_utf8_ascii_to_invalid()
{
    constexpr std::array<std::string_view, 15> invalid{"\x80",
                                                       "\xBF",
                                                       "\xC0\x80",
                                                       "\xC1\xBF",
                                                       "\xC2",
                                                       "\xE0\x80\x80",
                                                       "\xE6\x97",
                                                       "\xE6\x28\xA5",
                                                       "\xED\xA0\x80",
                                                       "\xF0\x80\x80\x80",
                                                       "\xF0\x9F\x96",
                                                       "\xF4\x90\x80\x80",
                                                       "\xF5\x80\x80\x80",
                                                       "\xF8",
                                                       "\xFF"};
    for (std::size_t prefix = 0; prefix <= 24; ++prefix)
    {
        for (const std::string_view tail : invalid)
        {
            const std::string input = std::string(prefix, 'a') + std::string(tail);
            const auto at_end = validate_utf8(input);
            const auto followed = validate_utf8(input + std::string(17, 'b'));
            expect(!at_end.has_value() && at_end.error() == TextFailure::invalid_utf8,
                   "invalid UTF-8 at every ASCII word boundary is rejected at the end");
            expect(!followed.has_value() && followed.error() == TextFailure::invalid_utf8,
                   "ASCII after an invalid sequence never makes it valid");
        }
    }
}

void verify_utf8_counting()
{
    expect(code_point_count("") == 0, "no bytes, no code points");
    expect(code_point_count("a\xC2\xA9\xF0\x9F\x96\x8B") == 3, "continuation bytes do not count");
    expect(!has_control_character("abc"), "plain text has no control characters");
    expect(has_control_character("a\nb"), "a newline is a control character for DisplayText");
    expect(has_control_character("a\x7F"), "DEL is a control character");
    expect(!has_control_character("\xE6\x97\xA5"), "multibyte bytes are never control characters");
}

void verify_utf8_walking()
{
    const std::string text = "a\xE6\x97\xA5\xF0\x9F\x96\x8B";
    expect(is_boundary(text, Offset{0}), "the start is a boundary");
    expect(is_boundary(text, Offset{1}), "after the ASCII byte is a boundary");
    expect(!is_boundary(text, Offset{2}), "the middle of a three-byte sequence is not");
    expect(is_boundary(text, Offset{text.size()}), "the end is a boundary");
    expect(next_code_point(text, Offset{0}) == Offset{1}, "one ASCII byte");
    expect(next_code_point(text, Offset{1}) == Offset{4}, "three bytes for the Japanese glyph");
    expect(next_code_point(text, Offset{4}) == Offset{8}, "four bytes for the emoji");
    expect(next_code_point(text, Offset{8}) == Offset{8}, "the end does not move");
    expect(next_code_point(text, Offset{99}) == Offset{8}, "an offset past the end is clamped");
    expect(previous_code_point(text, Offset{8}) == Offset{4}, "back over the emoji");
    expect(previous_code_point(text, Offset{4}) == Offset{1}, "back over the Japanese glyph");
    expect(previous_code_point(text, Offset{1}) == Offset{0}, "back over the ASCII byte");
    expect(previous_code_point(text, Offset{0}) == Offset{0}, "the start does not move");
}

// ---------------------------------------------------------------- Utf16

// UTF-16 の期待値はソースの文字コードに頼らず、単位の値から組み立てる（Issue #13）。
[[nodiscard]] std::wstring wide_of(std::initializer_list<unsigned int> units)
{
    std::wstring wide;
    for (const unsigned int unit : units)
    {
        wide.push_back(static_cast<wchar_t>(unit));
    }
    return wide;
}

void verify_utf16_encoding()
{
    expect(to_utf16("").value().empty(), "the empty string has no units");
    expect(to_utf16("ab").value() == wide_of({0x61U, 0x62U}), "ASCII is one unit per byte");
    expect(to_utf16("\xC2\xA9").value() == wide_of({0xA9U}), "two UTF-8 bytes are one BMP unit");
    expect(to_utf16("\xE6\x97\xA5").value() == wide_of({0x65E5U}),
           "three UTF-8 bytes are one BMP unit");
    expect(to_utf16("\xF0\x9F\x98\x80").value() == wide_of({0xD83DU, 0xDE00U}),
           "the emoji becomes a surrogate pair");
    expect(to_utf16("a\xF0\x9F\x98\x80\xE6\x97\xA5").value() ==
               wide_of({0x61U, 0xD83DU, 0xDE00U, 0x65E5U}),
           "widths mix inside one string");
}

void verify_utf16_rejects()
{
    expect(to_utf16("\x80").error() == TextFailure::invalid_utf8,
           "a lone continuation byte does not convert");
    expect(to_utf16("\xE6\x97").error() == TextFailure::invalid_utf8,
           "a truncated sequence does not convert");
    expect(to_utf16("\xED\xA0\x80").error() == TextFailure::invalid_utf8,
           "a surrogate spelled in UTF-8 does not convert");
    expect(to_utf8(wide_of({0xD83DU})).error() == TextFailure::invalid_utf16,
           "a high surrogate at the end is rejected");
    expect(to_utf8(wide_of({0xDE00U})).error() == TextFailure::invalid_utf16,
           "a low surrogate on its own is rejected");
    expect(to_utf8(wide_of({0xD83DU, 0x61U})).error() == TextFailure::invalid_utf16,
           "a high surrogate followed by a letter is rejected");
    expect(to_utf8(wide_of({0xD83DU, 0xD83DU})).error() == TextFailure::invalid_utf16,
           "two high surrogates are rejected");
}

void verify_utf16_round_trip()
{
    expect(to_utf8(std::wstring{}).value().empty(), "nothing converts back to nothing");
    const std::string mixed = "a\xC2\xA9\xE6\x97\xA5\xEF\xBC\xA1\xF0\x9F\x98\x80";
    expect(to_utf8(to_utf16(mixed).value()).value() == mixed, "UTF-8 survives the round trip");
    // 0xFF21 はサロゲートの範囲より上の BMP。合成にも分解にもならない側を通す。
    const std::wstring units = wide_of({0x61U, 0xA9U, 0x65E5U, 0xFF21U, 0xD83DU, 0xDE00U});
    expect(to_utf16(to_utf8(units).value()).value() == units, "UTF-16 survives the round trip");
    expect(code_point_at(mixed, Offset{0}) == U'a', "the ASCII code point is read back");
    expect(code_point_at(mixed, Offset{1}) == 0xA9U, "the two-byte code point is read back");
    expect(code_point_at(mixed, Offset{3}) == 0x65E5U, "the three-byte code point is read back");
    expect(code_point_at(mixed, Offset{9}) == 0x1F600U, "the four-byte code point is read back");
    expect(code_point_at(mixed, Offset{mixed.size()}) == 0U, "past the end there is no code point");
}

// ---------------------------------------------------------------- TextBuffer

void verify_buffer_creation()
{
    const auto nothing = TextBuffer::empty();
    expect(nothing.size_bytes() == 0 && nothing.line_count() == 1, "an empty buffer is one line");
    expect(nothing.piece_count() == 0, "an empty buffer holds no pieces");
    expect(nothing.text().empty(), "an empty buffer reads back empty");
    expect(nothing.line_text(LineNumber{1}).empty(), "the only line is empty");
    const auto broken = TextBuffer::from_utf8("\xC0\x80");
    expect(!broken.has_value() && broken.error() == TextFailure::invalid_utf8,
           "from_utf8 rejects broken UTF-8");
    const auto blank = TextBuffer::from_utf8("");
    expect(blank.has_value() && blank.value().piece_count() == 0,
           "from_utf8 of nothing holds no pieces");
    const auto one = buffer_of("abc");
    expect(one.piece_count() == 1 && one.text() == "abc", "one original piece holds the text");
}

void verify_buffer_insertion()
{
    const auto start = buffer_of("bc");
    expect(start.insert(Offset{0}, "a").text() == "abc", "insert at the head");
    expect(start.insert(Offset{2}, "d").text() == "bcd", "insert at the tail");
    expect(start.insert(Offset{1}, "-").text() == "b-c", "insert in the middle splits a piece");
    expect(start.insert(Offset{99}, "z").text() == "bcz", "an offset past the end is clamped");
    expect(start.insert(Offset{1}, "").text() == "bc", "inserting nothing changes nothing");
    expect(start.text() == "bc", "the source buffer is unchanged");
    const auto grown = start.insert(Offset{2}, "d").insert(Offset{3}, "e");
    expect(grown.text() == "bcde", "two appends read back in order");
    expect(grown.piece_count() == 2, "a continued append extends the last piece");
    const auto split = start.insert(Offset{1}, "x").insert(Offset{1}, "y");
    expect(split.text() == "byxc", "an insert before the last add piece starts a new piece");
}

void verify_buffer_erasure()
{
    const auto text = buffer_of("abcdef");
    expect(text.erase(Offset{0}, Offset{2}).text() == "cdef", "erase from the head");
    expect(text.erase(Offset{4}, Offset{6}).text() == "abcd", "erase to the tail");
    expect(text.erase(Offset{2}, Offset{4}).text() == "abef", "erase from the middle");
    expect(text.erase(Offset{2}, Offset{2}).text() == "abcdef", "an empty range changes nothing");
    expect(text.erase(Offset{4}, Offset{2}).text() == "abcdef", "a reversed range is clamped away");
    expect(text.erase(Offset{0}, Offset{99}).text().empty(), "erasing past the end empties it");
    expect(text.erase(Offset{99}, Offset{99}).text() == "abcdef", "erasing past the end is a copy");
    const auto mixed = text.insert(Offset{3}, "XY");
    expect(mixed.text() == "abcXYdef", "the fixture spans three pieces");
    expect(mixed.erase(Offset{2}, Offset{6}).text() == "abef", "erase across piece boundaries");
    expect(mixed.erase(Offset{3}, Offset{5}).text() == "abcdef", "erase exactly one whole piece");
}

void verify_buffer_replacement_bounds()
{
    const auto original = buffer_of("ab\r\ncd\r\nef");
    const auto split =
        original.replaced(Offset{2}, Offset{3}, "\r").replaced(Offset{6}, Offset{7}, "\r");
    expect(split.replaced(Offset{0}, Offset{2}, "x").text() == "x\r\ncd\r\nef",
           "a head replacement keeps every following piece");
    expect(split.replaced(Offset{8}, Offset{99}, "x").text() == "ab\r\ncd\r\nx",
           "a tail replacement clamps its end and keeps the preceding pieces");
    expect(split.replaced(Offset{3}, Offset{7}, "x\n").text() == "ab\rx\n\nef",
           "a replacement across newline pieces preserves the unclipped sides");
    expect(split.replaced(Offset{6}, Offset{2}, "x").text() == "ab\r\ncdx\r\nef",
           "a reversed replacement is an insertion at its begin");
    expect(split.replaced(Offset{99}, Offset{99}, "x").text() == "ab\r\ncd\r\nefx",
           "a replacement beyond the buffer appends at the clamped begin");
    const auto erased = split.replaced(Offset{0}, Offset{99}, "");
    expect(erased.text().empty() && erased.piece_count() == 0 && erased.line_count() == 1,
           "deleting all fragmented text leaves no pieces and one empty line");
    expect(original.text() == "ab\r\ncd\r\nef" && split.text() == original.text() &&
               split.line_text(LineNumber{2}) == "cd",
           "replacement branches preserve the original and fragmented snapshots");
}

void verify_buffer_lines()
{
    const auto text = buffer_of("one\r\ntwo\r\nthree");
    expect(text.line_count() == 3, "two CRLF newlines make three lines");
    expect(text.line_text(LineNumber{1}) == "one", "the carriage return is not part of the line");
    expect(text.line_text(LineNumber{2}) == "two", "the middle line");
    expect(text.line_text(LineNumber{3}) == "three", "the last line has no terminator");
    expect(text.line_text(LineNumber{9}).empty(), "a line past the end reads back empty");
    expect(text.line_start(LineNumber{1}) == Offset{0}, "the first line starts at zero");
    expect(text.line_start(LineNumber{2}) == Offset{5}, "the second line starts after the CRLF");
    expect(text.line_end(LineNumber{1}) == Offset{3}, "the first line ends before the CR");
    expect(text.line_terminator_end(LineNumber{1}) == Offset{5},
           "the terminator ends after the LF");
    expect(text.line_terminator_end(LineNumber{3}) == Offset{15}, "the last line ends at the end");
    const auto feeds = buffer_of("one\ntwo\n");
    expect(feeds.line_count() == 3, "a trailing LF opens an empty last line");
    expect(feeds.line_text(LineNumber{1}) == "one", "a bare LF needs no stripping");
    expect(feeds.line_text(LineNumber{3}).empty(), "the line after the last LF is empty");
    expect(feeds.line_end(LineNumber{3}) == Offset{8}, "the empty last line ends at the end");
}

void verify_buffer_crlf_split()
{
    // CRLF の途中への挿入。'\n' だけを数えるので行数は動かず、'\r' は前の行の内容になる。
    const auto text = buffer_of("a\r\nb");
    expect(text.line_count() == 2, "the fixture has two lines");
    const auto broken = text.insert(Offset{2}, "X");
    expect(broken.text() == "a\rX\nb", "the insert lands between CR and LF");
    expect(broken.line_count() == 2, "the line count does not change");
    expect(broken.line_text(LineNumber{1}) == "a\rX", "the orphaned CR stays in the line");
    expect(broken.line_text(LineNumber{2}) == "b", "the second line is unchanged");
    const auto joined = text.erase(Offset{1}, Offset{2});
    expect(joined.text() == "a\nb" && joined.line_count() == 2, "erasing the CR keeps the LF");
}

void verify_buffer_positions()
{
    const auto text = buffer_of("ab\r\n\xE6\x97\xA5\xF0\x9F\x96\x8B"
                                "c\r\n");
    expect(text.line_count() == 3, "the fixture has three lines");
    expect(text.position_of(Offset{0}) == TextPosition{LineNumber{1}, Column{1}}, "the origin");
    expect(text.position_of(Offset{2}) == TextPosition{LineNumber{1}, Column{3}},
           "columns count code points on the first line");
    expect(text.position_of(Offset{4}) == TextPosition{LineNumber{2}, Column{1}},
           "after the CRLF comes the second line");
    expect(text.position_of(Offset{7}) == TextPosition{LineNumber{2}, Column{2}},
           "a three-byte glyph is one column");
    expect(text.position_of(Offset{11}) == TextPosition{LineNumber{2}, Column{3}},
           "a four-byte glyph is one column");
    expect(text.position_of(Offset{99}) == TextPosition{LineNumber{3}, Column{1}},
           "an offset past the end clamps to the last position");
    expect(text.offset_of(TextPosition{LineNumber{2}, Column{3}}) == Offset{11},
           "offset_of is the inverse of position_of");
    expect(text.offset_of(TextPosition{LineNumber{2}, Column{99}}) == Offset{12},
           "a column past the line end clamps to the line end");
    expect(text.offset_of(TextPosition{LineNumber{1}, Column{1}}) == Offset{0}, "the origin again");
}

void verify_buffer_round_trip()
{
    const auto text = buffer_of("alpha\r\nbeta\r\n\xE6\x97\xA5\xE6\x9C\xAC\r\nomega");
    for (std::size_t line = 1; line <= text.line_count(); ++line)
    {
        const LineNumber number{line};
        const auto position = text.position_of(text.line_start(number));
        expect(position == TextPosition{number, Column{1}}, "every line starts at column one");
        expect(text.offset_of(position) == text.line_start(number), "the round trip closes");
    }
    expect(text.text_range(Offset{7}, Offset{11}) == "beta", "text_range reads a slice");
    expect(text.text_range(Offset{5}, Offset{5}).empty(), "an empty range reads nothing");
}

void verify_buffer_range_bounds()
{
    constexpr auto largest = std::numeric_limits<std::size_t>::max();
    constexpr std::array<std::pair<OffsetRange, std::string_view>, 15> cases{{
        {{Offset{0}, Offset{0}}, ""},
        {{Offset{3}, Offset{3}}, ""},
        {{Offset{5}, Offset{2}}, ""},
        {{Offset{6}, Offset{6}}, ""},
        {{Offset{6}, Offset{9}}, ""},
        {{Offset{9}, Offset{10}}, ""},
        {{Offset{0}, Offset{99}}, "abcdef"},
        {{Offset{2}, Offset{99}}, "cdef"},
        {{Offset{99}, Offset{largest}}, ""},
        {{Offset{largest}, Offset{largest}}, ""},
        {{Offset{largest}, Offset{0}}, ""},
        {{Offset{0}, Offset{largest}}, "abcdef"},
        {{Offset{2}, Offset{largest}}, "cdef"},
        {{Offset{0}, Offset{1}}, "a"},
        {{Offset{5}, Offset{6}}, "f"},
    }};
    const auto text = buffer_of("abcdef");
    const auto empty = TextBuffer::empty();
    for (const auto &[range, expected] : cases)
    {
        expect(text.text_range(range.begin, range.end) == expected,
               "range bounds keep their existing clamp and empty semantics");
        expect(empty.text_range(range.begin, range.end).empty(),
               "every range of an empty buffer is empty");
    }
}

void verify_buffer_range_pieces()
{
    const auto original = buffer_of("ab\r\ncd\r\nef\r\n");
    const auto split = original.replaced(Offset{2}, Offset{3}, "\r")
                           .replaced(Offset{6}, Offset{7}, "\r")
                           .replaced(Offset{10}, Offset{11}, "\r");
    expect(split.piece_count() == 7, "each CR is in an add piece before an original LF");
    constexpr std::array<std::pair<OffsetRange, std::string_view>, 6> cases{{
        {{Offset{0}, Offset{2}}, "ab"},
        {{Offset{1}, Offset{5}}, "b\r\nc"},
        {{Offset{2}, Offset{4}}, "\r\n"},
        {{Offset{4}, Offset{9}}, "cd\r\ne"},
        {{Offset{9}, Offset{12}}, "f\r\n"},
        {{Offset{6}, Offset{11}}, "\r\nef\r"},
    }};
    for (const auto &[range, expected] : cases)
    {
        expect(split.text_range(range.begin, range.end) == expected,
               "ranges read the head, middle and tail across separate CR and LF pieces");
    }
    constexpr std::array<std::string_view, 4> lines{"ab", "cd", "ef", ""};
    for (std::size_t index = 0; index < lines.size(); ++index)
    {
        const LineNumber line{index + 1};
        expect(split.line_text(line) == lines[index], "a split CRLF still ends its content");
        expect(split.line_end(line).value == std::min(index * 4 + 2, std::size_t{12}),
               "content ends and the trailing empty line keep their known offsets");
    }
    expect(original.text() == "ab\r\ncd\r\nef\r\n" && original.piece_count() == 1,
           "the old snapshot is unchanged by fragmentation");
    const auto lf = buffer_of("ab\ncd\r\nef").replaced(Offset{5}, Offset{6}, "\r");
    expect(lf.line_text(LineNumber{2}) == "cd\r" && lf.line_end(LineNumber{2}) == Offset{6},
           "an LF document keeps an isolated CR in a separate piece");
    expect(lf.position_of(Offset{6}) == TextPosition{LineNumber{2}, Column{4}},
           "the isolated CR adds a column before the LF");
    const auto terminal = buffer_of("a\r\nb\r").replaced(Offset{4}, Offset{5}, "\r");
    expect(terminal.line_text(LineNumber{2}) == "b" &&
               terminal.line_end(LineNumber{2}) == Offset{4},
           "the existing CRLF model also strips a terminal CR without a following LF");
    expect(buffer_of("\r\n").line_text(LineNumber{1}).empty(),
           "a line containing only its CRLF has no content");
}

void verify_buffer_range_positions()
{
    constexpr std::string_view raw = "a日本🖋\r\nz";
    const auto original = buffer_of(raw);
    const auto split = original.replaced(Offset{2}, Offset{3}, raw.substr(2, 1))
                           .replaced(Offset{9}, Offset{10}, raw.substr(9, 1));
    expect(split.piece_count() == 5 && split.text() == raw,
           "same-byte replacements split a BMP scalar and a supplementary scalar");
    constexpr std::array<TextPosition, 15> positions{{
        {LineNumber{1}, Column{1}},
        {LineNumber{1}, Column{2}},
        {LineNumber{1}, Column{3}},
        {LineNumber{1}, Column{3}},
        {LineNumber{1}, Column{3}},
        {LineNumber{1}, Column{4}},
        {LineNumber{1}, Column{4}},
        {LineNumber{1}, Column{4}},
        {LineNumber{1}, Column{5}},
        {LineNumber{1}, Column{5}},
        {LineNumber{1}, Column{5}},
        {LineNumber{1}, Column{5}},
        {LineNumber{1}, Column{6}},
        {LineNumber{2}, Column{1}},
        {LineNumber{2}, Column{2}},
    }};
    for (std::size_t byte = 0; byte < positions.size(); ++byte)
    {
        expect(original.position_of(Offset{byte}) == positions[byte],
               "known positions retain the current byte-prefix meaning inside UTF-8 and CRLF");
        expect(split.position_of(Offset{byte}) == positions[byte],
               "fragmented scalars count the same non-continuation bytes");
    }
    expect(split.position_of(Offset{std::numeric_limits<std::size_t>::max()}) == positions.back(),
           "the largest offset clamps to the known last position");
    expect(original.piece_count() == 1 && original.text() == raw,
           "partial-scalar fragmentation leaves the old snapshot unchanged");
}

void verify_buffer_offset_pieces()
{
    constexpr std::string_view raw = "xé日🖋y";
    const auto original = buffer_of(raw);
    auto split = original;
    for (std::size_t byte = raw.size() - 1; byte > 1; --byte)
    {
        split = split.replaced(Offset{byte - 1}, Offset{byte}, raw.substr(byte - 1, 1));
    }
    expect(split.piece_count() == 11 && split.text() == raw,
           "reverse same-byte edits divide two, three and four-byte scalars into separate pieces");
    constexpr std::array<std::size_t, 8> offsets{0, 0, 1, 3, 6, 10, 11, 11};
    for (std::size_t column = 0; column < offsets.size(); ++column)
    {
        const TextPosition position{LineNumber{1}, Column{column}};
        expect(original.offset_of(position) == Offset{offsets[column]},
               "columns retain the known contiguous scalar boundaries and clamp");
        expect(split.offset_of(position) == Offset{offsets[column]},
               "columns cross every continuation piece before returning a scalar boundary");
    }
    expect(split.offset_of(TextPosition{
               LineNumber{1}, Column{std::numeric_limits<std::size_t>::max()}}) == Offset{11},
           "the largest column stops at the fragmented line end");
    expect(original.piece_count() == 1 && original.text() == raw,
           "fragmented offset queries leave the original snapshot unchanged");
}

void verify_buffer_offset_lines()
{
    const auto original = buffer_of("a\r\n\r\nb\r");
    const auto split = original.replaced(Offset{6}, Offset{7}, "\r")
                           .replaced(Offset{3}, Offset{4}, "\r")
                           .replaced(Offset{1}, Offset{2}, "\r");
    constexpr std::array<std::pair<TextPosition, Offset>, 9> cases{{
        {{LineNumber{1}, Column{0}}, Offset{0}},
        {{LineNumber{1}, Column{99}}, Offset{1}},
        {{LineNumber{2}, Column{0}}, Offset{3}},
        {{LineNumber{2}, Column{1}}, Offset{3}},
        {{LineNumber{2}, Column{99}}, Offset{3}},
        {{LineNumber{3}, Column{0}}, Offset{5}},
        {{LineNumber{3}, Column{99}}, Offset{6}},
        {{LineNumber{99}, Column{0}}, Offset{7}},
        {{LineNumber{99}, Column{99}}, Offset{7}},
    }};
    for (const auto &[position, expected] : cases)
    {
        expect(split.offset_of(position) == expected,
               "CRLF, empty lines, a terminal CR and out-of-range lines retain their bounds");
    }
    const auto lf = buffer_of("a\nb\rc\n").replaced(Offset{3}, Offset{4}, "\r");
    expect(lf.offset_of(TextPosition{LineNumber{2}, Column{4}}) == Offset{5},
           "an isolated CR in an LF line remains a column");
    expect(lf.offset_of(TextPosition{LineNumber{3}, Column{99}}) == Offset{6},
           "a trailing empty LF line keeps its end");
    expect(original.text() == "a\r\n\r\nb\r" && original.piece_count() == 1,
           "offset queries keep the prior line snapshot unchanged");
}

void verify_buffer_offset_leading_continuation()
{
    constexpr std::string_view raw = "a🖋b";
    const auto original = buffer_of(raw);
    const auto partial = original.erase(Offset{0}, Offset{2});
    const auto split = partial.replaced(Offset{2}, Offset{3}, raw.substr(4, 1))
                           .replaced(Offset{1}, Offset{2}, raw.substr(3, 1));
    expect(split.piece_count() == 4 && split.text() == raw.substr(2),
           "raw erasure leaves three leading continuation bytes across separate pieces");
    constexpr std::array<std::size_t, 5> offsets{0, 0, 3, 4, 4};
    for (std::size_t column = 0; column < offsets.size(); ++column)
    {
        const TextPosition position{LineNumber{1}, Column{column}};
        expect(partial.offset_of(position) == Offset{offsets[column]},
               "the first continuation group still counts as one step in the raw byte model");
        expect(split.offset_of(position) == Offset{offsets[column]},
               "splitting the leading continuation group does not add columns");
    }
    expect(original.text() == raw && original.piece_count() == 1,
           "raw byte erasure and offset queries leave the valid original snapshot unchanged");
}

void verify_buffer_scale()
{
    // QLT-014 は planned のまま。ここは「終わること」だけを見る（時間は out/ の使い捨てで測る）。
    const std::string block(1024U * 1024U, 'x');
    const auto big = TextBuffer::empty().insert(Offset{0}, block);
    expect(big.size_bytes() == block.size(), "a 1 MB insert completes");
    expect(big.line_count() == 1, "1 MB without newlines is one line");
    expect(big.position_of(Offset{block.size()}).column.value == block.size() + 1,
           "the caret can reach the end of 1 MB");
    std::string many;
    for (std::size_t line = 0; line < 10000; ++line)
    {
        many += "line\r\n";
    }
    const auto wide = buffer_of(many);
    expect(wide.line_count() == 10001, "ten thousand lines are indexed");
    std::size_t bytes = 0;
    for (std::size_t line = 1; line <= wide.line_count(); ++line)
    {
        bytes += wide.line_text(LineNumber{line}).size();
    }
    expect(bytes == 40000, "every one of the ten thousand lines reads back");
    expect(wide.position_of(Offset{many.size()}).line == LineNumber{10001},
           "the last line is found");
}

// ADR 0044 の決定 2: 同じ値から 2 回分岐して挿入しても、互いの本文が壊れない。
void verify_buffer_add_branches()
{
    const auto base = TextBuffer::empty().insert(Offset{0}, "base");
    const auto first = base.insert(Offset{0}, "x");
    const auto second = base.insert(Offset{0}, "y");
    expect(first.text() == "xbase", "the first branch reads its own insert");
    expect(second.text() == "ybase", "the second branch does not overwrite the first");
    expect(base.text() == "base", "the common source is unchanged");
    const auto tip = TextBuffer::empty().insert(Offset{0}, "tip");
    const auto grown = tip.insert(Offset{3}, "1");
    const auto forked = tip.insert(Offset{3}, "2");
    expect(grown.text() == "tip1" && grown.piece_count() == 1,
           "the value that knows the tip extends the chunk in place");
    expect(forked.text() == "tip2" && forked.piece_count() == 2,
           "a value behind the tip starts a new chunk instead of overwriting");
    expect(grown.insert(Offset{4}, "!").text() == "tip1!" && tip.text() == "tip",
           "the grown branch keeps growing and the source still reads its own length");
}

// 64 KiB の chunk を跨ぐ連続の 1 文字入力（ADR 0044 の決定 2 / 3）。
void verify_buffer_chunk_growth()
{
    constexpr std::size_t typed = 70000;
    auto text = TextBuffer::empty();
    std::string expected;
    for (std::size_t index = 0; index < typed; ++index)
    {
        const std::string_view key = index % 1000 == 999 ? "\n" : "a";
        text = text.insert(Offset{text.size_bytes()}, key);
        expected += key;
    }
    expect(text.text() == expected, "seventy thousand keys read back across the chunk boundary");
    expect(text.line_count() == 71, "the newlines typed across the boundary are all indexed");
    expect(text.piece_count() == 2, "crossing one chunk boundary adds exactly one piece");
    expect(text.line_text(LineNumber{66}) == std::string(999, 'a'),
           "a line that straddles the chunk boundary reads back whole");
}

// chunk より大きい 1 回の挿入と、erase から insert で戻した本文（ADR 0044 の決定 2 / 5）。
void verify_buffer_oversized_and_restored()
{
    const std::string block(200U * 1024U, 'b');
    const auto big = buffer_of("ac").insert(Offset{1}, block);
    expect(big.text() == "a" + block + "c" && big.piece_count() == 3,
           "an insert larger than a chunk is one piece of its own chunk");
    const auto after = big.insert(Offset{1 + block.size()}, "d");
    expect(after.text() == "a" + block + "dc" && after.piece_count() == 4,
           "the oversized chunk is never extended");
    const auto typed = TextBuffer::empty().insert(Offset{0}, "hello world");
    const auto erased = typed.erase(Offset{5}, Offset{11});
    const auto restored = erased.insert(Offset{5}, " world");
    expect(erased.text() == "hello" && restored.text() == typed.text(),
           "erase then insert restores the text");
    expect(typed.text() == "hello world", "the value before the erase still reads its text");
}

// 素朴な行の先頭の列。本文の '\n' を 1 つずつ数える（ADR 0047 の契約の比較相手）。
std::vector<std::size_t> naive_line_starts(std::string_view text)
{
    std::vector<std::size_t> starts{0};
    for (std::size_t at = 0; at < text.size(); ++at)
    {
        if (text[at] == '\n')
        {
            starts.push_back(at + 1);
        }
    }
    return starts;
}

// index 番目の行の先頭・行番号（行の両端の位置から）・行の文字列が素朴な計算と一致するか。
bool line_agrees(const TextBuffer &buffer, std::string_view text,
                 const std::vector<std::size_t> &starts, std::size_t index)
{
    const LineNumber line{index + 1};
    const std::size_t start = starts.at(index);
    const std::size_t stop = index + 1 < starts.size() ? starts.at(index + 1) - 1 : text.size();
    return buffer.line_start(line) == Offset{start} && buffer.line_end(line) == Offset{stop} &&
           buffer.position_of(Offset{start}).line == line &&
           buffer.position_of(Offset{stop}).line == line &&
           buffer.line_text(line) == text.substr(start, stop - start);
}

// 行数と、stride 行ごと（最終行は必ず）の行の問いが素朴な計算と一致するか。
bool lines_agree(const TextBuffer &buffer, std::string_view text, std::size_t stride)
{
    const auto starts = naive_line_starts(text);
    if (buffer.line_count() != starts.size())
    {
        return false;
    }
    for (std::size_t index = 0; index < starts.size(); index += stride)
    {
        if (!line_agrees(buffer, text, starts, index))
        {
            return false;
        }
    }
    return line_agrees(buffer, text, starts, starts.size() - 1);
}

// at を含む行が、本文の at の前後の '\n' から求めた行と一致するか（全体を数えずに見られる範囲）。
bool line_around_agrees(const TextBuffer &buffer, std::string_view text, std::size_t at)
{
    const std::size_t before = at == 0 ? std::string_view::npos : text.rfind('\n', at - 1);
    const std::size_t start = before == std::string_view::npos ? 0 : before + 1;
    const std::size_t found = text.find('\n', at);
    const std::size_t stop = found == std::string_view::npos ? text.size() : found;
    const LineNumber line = buffer.position_of(Offset{at}).line;
    return buffer.line_start(line) == Offset{start} && buffer.line_end(line) == Offset{stop} &&
           buffer.line_text(line) == text.substr(start, stop - start);
}

// edited の後の行数（素朴な計算）。3 回に 1 回は入れた "x\n" と続く 1 文字を消す。
std::size_t lines_after(std::size_t lines, std::string_view text, std::size_t at, std::size_t round)
{
    if (round % 3 != 2)
    {
        return lines + 1;
    }
    const bool newline_erased = at < text.size() && text[at] == '\n';
    return newline_erased ? lines - 1 : lines;
}

// 本文と素朴な文字列に同じ編集をする。1 文字と改行を入れ（2 回目は直前の add piece を伸ばす）、
// 3 回に 1 回はそれと続く 1 文字を消す（piece を切る）。
TextBuffer edited(const TextBuffer &buffer, std::string &text, std::size_t at, std::size_t round)
{
    auto next = buffer.insert(Offset{at}, "x").insert(Offset{at + 1}, "\n");
    text.insert(at, "x\n");
    if (round % 3 == 2)
    {
        const std::size_t end = std::min(at + 3, text.size());
        next = next.erase(Offset{at}, Offset{end});
        text.erase(at, end - at);
    }
    return next;
}

// ADR 0047 の契約: 200,000 行を開いてから先頭・中央・末尾に 200 回ずつ 1 文字と改行を入れては
// 消しても、行数・行の先頭・行番号・行の文字列が素朴な計算と一致する（窓の索引が狂わない）。
void verify_buffer_shared_index_edits()
{
    std::string text;
    for (std::size_t line = 0; line < 200000; ++line)
    {
        text += "line " + std::to_string(line) + "\n";
    }
    auto buffer = TextBuffer::from_utf8(text).value();
    std::size_t lines = 200001;
    bool counts = buffer.line_count() == lines;
    bool around = true;
    bool sampled = true;
    for (std::size_t round = 0; round < 200; ++round)
    {
        for (std::size_t place = 0; place < 3; ++place)
        {
            const std::size_t at = place * text.size() / 2;
            lines = lines_after(lines, text, at, round);
            buffer = edited(buffer, text, at, round);
            counts = counts && buffer.line_count() == lines;
            around = around && line_around_agrees(buffer, text, at);
        }
        sampled = sampled && (round % 40 != 39 || lines_agree(buffer, text, 1009));
    }
    expect(counts, "the line count follows 600 edits on 200,000 lines");
    expect(around, "the edited line reads back at the head, the middle and the tail");
    expect(sampled, "every 1009th line keeps its start, number and text");
    expect(buffer.text() == text, "the text after 600 edits matches the naive string");
}

// ADR 0047 の決定 1 / 4: chunk を跨いで打った改行の行番号と、境界を跨いで消した・入れた後の行。
void verify_buffer_chunk_line_numbers()
{
    auto text = TextBuffer::empty();
    std::string naive;
    for (std::size_t index = 0; index < 70000; ++index)
    {
        const std::string_view key = index % 100 == 99 ? "\n" : "a";
        text = text.insert(Offset{text.size_bytes()}, key);
        naive += key;
    }
    expect(lines_agree(text, naive, 1), "every line typed across the chunk boundary is numbered");
    const auto erased = text.erase(Offset{65000}, Offset{66000});
    naive.erase(65000, 1000);
    expect(lines_agree(erased, naive, 1), "erasing across the chunk boundary keeps the numbers");
    const auto inserted = erased.insert(Offset{64990}, "p\nq\n");
    naive.insert(64990, "p\nq\n");
    expect(lines_agree(inserted, naive, 1), "inserting inside the first chunk keeps the numbers");
}

// ADR 0047 の決定 1: 同じ値から分岐して改行を足しても互いの行番号が壊れない（索引は先端でだけ伸び、
// 古い値は自分の窓の端までしか読まない）。
void verify_buffer_index_branches()
{
    const auto tip = buffer_of("a\nb").insert(Offset{3}, "\nc\n");
    const auto grown = tip.insert(Offset{6}, "d\ne\n");
    const auto forked = tip.insert(Offset{6}, "\n\nf");
    const auto split = tip.insert(Offset{4}, "x\n");
    expect(lines_agree(tip, "a\nb\nc\n", 1), "the source keeps its lines after its branches grow");
    expect(lines_agree(grown, "a\nb\nc\nd\ne\n", 1), "the branch at the tip indexes its lines");
    expect(lines_agree(forked, "a\nb\nc\n\n\nf", 1),
           "the branch behind the tip does not see the other branch's newlines");
    expect(lines_agree(split, "a\nb\nx\nc\n", 1), "a branch that splits the source's piece");
    expect(lines_agree(grown.erase(Offset{4}, Offset{8}), "a\nb\ne\n", 1),
           "clipping the grown piece keeps its window");
    expect(lines_agree(forked.erase(Offset{3}, Offset{5}), "a\nb\n\n\nf", 1),
           "clipping the shared piece ignores the newlines another branch appended");
}

// ---------------------------------------------------------------- 位置と選択

void verify_offset_types()
{
    expect(Offset{3} == Offset{3} && !(Offset{3} == Offset{4}), "offsets compare by value");
    expect(Offset{3} < Offset{4} && !(Offset{4} < Offset{3}), "offsets order by value");
    expect(LineNumber{2} == LineNumber{2} && LineNumber{1} < LineNumber{2}, "line numbers compare");
    expect(!(LineNumber{2} < LineNumber{1}), "line numbers order one way");
    expect(Column{2} == Column{2} && Column{1} < Column{2}, "columns compare");
    expect(!(Column{2} < Column{1}), "columns order one way");
    expect(TextPosition{LineNumber{1}, Column{2}} == TextPosition{LineNumber{1}, Column{2}},
           "positions compare on both parts");
    expect(!(TextPosition{LineNumber{1}, Column{2}} == TextPosition{LineNumber{2}, Column{2}}),
           "a different line compares unequal");
    expect(OffsetRange{Offset{1}, Offset{2}} == OffsetRange{Offset{1}, Offset{2}},
           "ranges compare on both ends");
    expect(!(OffsetRange{Offset{1}, Offset{2}} == OffsetRange{Offset{1}, Offset{3}}),
           "a different end compares unequal");
    expect(is_empty(OffsetRange{Offset{2}, Offset{2}}), "an empty range is empty");
    expect(!is_empty(OffsetRange{Offset{1}, Offset{2}}), "a one-byte range is not empty");
}

void verify_selection()
{
    const Selection forward{Offset{2}, Offset{5}};
    const Selection backward{Offset{5}, Offset{2}};
    expect(selection_range(forward) == OffsetRange{Offset{2}, Offset{5}}, "a forward selection");
    expect(selection_range(backward) == OffsetRange{Offset{2}, Offset{5}},
           "a backward selection normalises");
    expect(has_selection(forward), "anchor and caret differ");
    expect(!has_selection(collapsed_at(Offset{4})), "a collapsed selection has nothing selected");
    expect(collapsed_at(Offset{4}) == Selection{Offset{4}, Offset{4}}, "collapsed_at builds both");
    expect(!(forward == backward), "selections compare on both positions");
    const auto span = nenenib::core::no_selection_span();
    expect(span.presence == SelectionPresence::absent, "the empty span is absent");
    expect(span == nenenib::core::no_selection_span(), "spans compare on all three parts");
    expect(
        !(span == nenenib::core::SelectionSpan{SelectionPresence::present, Column{1}, Column{1}}),
        "presence is part of the comparison");
}

void verify_line_endings()
{
    expect(newline_of(LineEnding::crlf) == "\r\n", "CRLF writes both bytes");
    expect(newline_of(LineEnding::lf) == "\n", "LF writes one byte");
    expect(line_ending_label(LineEnding::crlf) == "CRLF", "the CRLF label");
    expect(line_ending_label(LineEnding::lf) == "LF", "the LF label");
}

// ---------------------------------------------------------------- キャレットの移動

void verify_caret_characters()
{
    const auto text = buffer_of("a\xE6\x97\xA5\r\nbc");
    expect(moved_caret(text, Offset{0},
                       CaretMoveRequest{CaretMotion::next_character, 1, CaretUnit::code_point}) ==
               Offset{1},
           "right over one ASCII byte");
    expect(moved_caret(text, Offset{1},
                       CaretMoveRequest{CaretMotion::next_character, 1, CaretUnit::code_point}) ==
               Offset{4},
           "right over a three-byte glyph");
    expect(moved_caret(text, Offset{4},
                       CaretMoveRequest{CaretMotion::next_character, 1, CaretUnit::code_point}) ==
               Offset{6},
           "right at the line end jumps over the whole CRLF");
    expect(moved_caret(text, Offset{8},
                       CaretMoveRequest{CaretMotion::next_character, 1, CaretUnit::code_point}) ==
               Offset{8},
           "right at the end of the buffer does not move");
    expect(moved_caret(text, Offset{4},
                       CaretMoveRequest{CaretMotion::previous_character, 1,
                                        CaretUnit::code_point}) == Offset{1},
           "left over a three-byte glyph");
    expect(moved_caret(text, Offset{6},
                       CaretMoveRequest{CaretMotion::previous_character, 1,
                                        CaretUnit::code_point}) == Offset{4},
           "left at a line start goes to the end of the line above");
    expect(moved_caret(text, Offset{0},
                       CaretMoveRequest{CaretMotion::previous_character, 1,
                                        CaretUnit::code_point}) == Offset{0},
           "left at the start of the buffer does not move");
}

void verify_caret_lines()
{
    const auto text = buffer_of("alpha\r\nxy\r\nomega");
    expect(moved_caret(text, Offset{3},
                       CaretMoveRequest{CaretMotion::next_line, 1, CaretUnit::code_point}) ==
               Offset{9},
           "down keeps the column when the next line is shorter");
    expect(moved_caret(text, Offset{3},
                       CaretMoveRequest{CaretMotion::next_line, 1, CaretUnit::code_point}) ==
               text.offset_of(TextPosition{LineNumber{2}, Column{4}}),
           "down clamps the column to the line end");
    expect(moved_caret(text, Offset{13},
                       CaretMoveRequest{CaretMotion::previous_line, 1, CaretUnit::code_point}) ==
               Offset{9},
           "up keeps the column");
    expect(moved_caret(text, Offset{2},
                       CaretMoveRequest{CaretMotion::previous_line, 1, CaretUnit::code_point}) ==
               Offset{2},
           "up on the first line stays on the first line");
    expect(moved_caret(text, Offset{13},
                       CaretMoveRequest{CaretMotion::next_line, 1, CaretUnit::code_point}) ==
               Offset{13},
           "down on the last line stays on the last line");
    expect(moved_caret(text, Offset{3},
                       CaretMoveRequest{CaretMotion::line_start, 1, CaretUnit::code_point}) ==
               Offset{0},
           "Home");
    expect(moved_caret(text, Offset{3},
                       CaretMoveRequest{CaretMotion::line_end, 1, CaretUnit::code_point}) ==
               Offset{5},
           "End stops before the CRLF");
    expect(moved_caret(text, Offset{3},
                       CaretMoveRequest{CaretMotion::document_start, 1, CaretUnit::code_point}) ==
               Offset{0},
           "Ctrl+Home");
    expect(moved_caret(text, Offset{3},
                       CaretMoveRequest{CaretMotion::document_end, 1, CaretUnit::code_point}) ==
               Offset{16},
           "Ctrl+End");
    expect(moved_caret(text, Offset{13},
                       CaretMoveRequest{CaretMotion::page_up, 1, CaretUnit::code_point}) ==
               Offset{9},
           "PgUp of one line keeps the column and clamps it to the shorter line");
    expect(moved_caret(text, Offset{13},
                       CaretMoveRequest{CaretMotion::page_up, 9, CaretUnit::code_point}) ==
               Offset{2},
           "a page larger than the buffer stops at the first line");
    expect(moved_caret(text, Offset{0},
                       CaretMoveRequest{CaretMotion::page_down, 2, CaretUnit::code_point}) ==
               Offset{11},
           "PgDn moves a page");
    expect(moved_caret(text, Offset{0},
                       CaretMoveRequest{CaretMotion::page_down, 9, CaretUnit::code_point}) ==
               Offset{11},
           "a page larger than the buffer stops at the last line");
}

void verify_caret_words()
{
    const auto text = buffer_of("one two  three\r\nnext");
    expect(moved_caret(text, Offset{0},
                       CaretMoveRequest{CaretMotion::next_word, 1, CaretUnit::code_point}) ==
               Offset{4},
           "Ctrl+Right skips the word and the space after it");
    expect(moved_caret(text, Offset{4},
                       CaretMoveRequest{CaretMotion::next_word, 1, CaretUnit::code_point}) ==
               Offset{9},
           "Ctrl+Right skips two spaces");
    expect(moved_caret(text, Offset{9},
                       CaretMoveRequest{CaretMotion::next_word, 1, CaretUnit::code_point}) ==
               Offset{14},
           "Ctrl+Right stops at the line end");
    expect(moved_caret(text, Offset{14},
                       CaretMoveRequest{CaretMotion::next_word, 1, CaretUnit::code_point}) ==
               Offset{16},
           "Ctrl+Right at the line end moves to the next line");
    expect(moved_caret(text, Offset{14},
                       CaretMoveRequest{CaretMotion::previous_word, 1, CaretUnit::code_point}) ==
               Offset{9},
           "Ctrl+Left goes to the start of the current word");
    expect(moved_caret(text, Offset{9},
                       CaretMoveRequest{CaretMotion::previous_word, 1, CaretUnit::code_point}) ==
               Offset{4},
           "Ctrl+Left skips the spaces before the word");
    expect(moved_caret(text, Offset{16},
                       CaretMoveRequest{CaretMotion::previous_word, 1, CaretUnit::code_point}) ==
               Offset{14},
           "Ctrl+Left at a line start goes to the line above");
    expect(moved_caret(text, Offset{0},
                       CaretMoveRequest{CaretMotion::previous_word, 1, CaretUnit::code_point}) ==
               Offset{0},
           "Ctrl+Left at the start of the buffer does not move");
}

void verify_history_travel()
{
    const auto history = EditHistory::empty()
                             .pushed(Edit{Offset{0}, "", "a", Offset{0}}, EditBoundary::separate)
                             .pushed(Edit{Offset{1}, "", "b", Offset{1}}, EditBoundary::separate);
    expect(history.undo().value() == Edit{Offset{1}, "", "b", Offset{1}},
           "undo names the last edit");
    expect(history.redo().error() == HistoryFailure::nothing_to_redo, "nothing to redo at the tip");
    const auto once = history.undone();
    expect(once.position() == 1 && once.size() == 2, "undone moves the position, not the list");
    expect(once.redo().value() == Edit{Offset{1}, "", "b", Offset{1}},
           "redo names the edit just undone");
    const auto twice = once.undone();
    expect(twice.position() == 0, "two undos reach the start");
    expect(twice.undo().error() == HistoryFailure::nothing_to_undo, "nothing to undo at the start");
    expect(twice.undone().position() == 0, "undone at the start stays at the start");
    expect(history.redone().position() == 2, "redone at the tip stays at the tip");
    expect(twice.redone().position() == 1, "redone moves forward");
    const auto rewritten =
        twice.pushed(Edit{Offset{0}, "", "z", Offset{0}}, EditBoundary::separate);
    expect(rewritten.size() == 1, "a new edit after undo drops the redo tail");
    expect(EditHistory::empty().size() == 0, "a new history is empty");
}

void verify_history_input_ownership()
{
    const Edit expected{Offset{5}, std::string(96, 'r'), std::string(96, 'i'), Offset{3}};
    Edit input = expected;
    char *removed_alias = input.removed.data();
    char *inserted_alias = input.inserted.data();
    const auto history = EditHistory::empty().pushed(input, EditBoundary::separate);
    removed_alias[17] = 'x';
    inserted_alias[29] = 'y';
    input.at = Offset{99};
    input.restore = Offset{98};
    expect(history.undo().value() == expected,
           "push owns a defensive copy of external text and fields, including old data aliases");
    auto returned = history.undo().value();
    returned.removed[0] = 'z';
    returned.inserted[0] = 'z';
    returned.restore = Offset{97};
    expect(history.undo().value() == expected, "mutating an undo result cannot alter its entry");
    auto redone = history.undone().redo().value();
    redone.removed[0] = 'q';
    redone.inserted[0] = 'q';
    expect(history.undone().redo().value() == expected,
           "redo also returns an independent owning edit");
    auto applied = history.applied(0);
    expect(applied.has_value(), "an applied entry exists before the current position");
    if (!applied.has_value())
    {
        return;
    }
    applied.value().removed[0] = 'p';
    applied.value().inserted[0] = 'p';
    const auto unchanged = history.applied(0);
    expect(unchanged.has_value() && unchanged.value() == expected,
           "applied returns ownership rather than a shared mutable entry");
    expect(!history.applied(1).has_value() && !history.undone().applied(0).has_value(),
           "applied only exposes edits before the current position");
}

void verify_history_coalesced_branches()
{
    const Edit deleted{Offset{0}, std::string(96, 'r'), "", Offset{8}};
    const Edit typed{Offset{0}, "", std::string(96, 'a'), Offset{7}};
    const auto prefix = EditHistory::empty().pushed(deleted, EditBoundary::separate);
    const auto original = prefix.pushed(typed, EditBoundary::coalesce);
    const auto left =
        original.pushed(Edit{Offset{96}, "", "x", Offset{96}}, EditBoundary::coalesce);
    const auto right =
        original.pushed(Edit{Offset{96}, "", "y", Offset{95}}, EditBoundary::coalesce);
    const Edit left_edit{Offset{0}, "", typed.inserted + "x", Offset{7}};
    const Edit right_edit{Offset{0}, "", typed.inserted + "y", Offset{7}};
    expect(left.undo().value() == left_edit && right.undo().value() == right_edit,
           "two coalesced branches own their different tails and retain the first restore");
    expect(original.undo().value() == typed && prefix.undo().value() == deleted,
           "coalescing never mutates either old snapshot");
    const Edit replacement{Offset{0}, "", "z", Offset{4}};
    const auto rewritten = left.undone().pushed(replacement, EditBoundary::coalesce);
    expect(rewritten.size() == 2 && rewritten.position() == 2 &&
               rewritten.undo().value() == replacement &&
               rewritten.redo().error() == HistoryFailure::nothing_to_redo,
           "a push after undo drops only that branch's redo tail and opens a closed unit");
    expect(left.undone().redo().value() == left_edit && right.undo().value() == right_edit &&
               original.undo().value() == typed,
           "redo truncation leaves the sibling and all earlier snapshots unchanged");
    expect(rewritten.undone().undo().value() == deleted &&
               original.undone().undo().value() == deleted,
           "the completed deletion survives travel and branching unchanged");
}

void verify_history_absorbed_branches()
{
    const Edit first{Offset{5}, std::string(96, 'r'), "abcd", Offset{2}};
    const auto original = EditHistory::empty().pushed(first, EditBoundary::absorb);
    const Edit inside{Offset{6}, "b", "XY", Offset{6}};
    const auto left = original.pushed(inside, EditBoundary::absorb);
    const auto right = original.pushed(Edit{Offset{4}, "x", "", Offset{4}}, EditBoundary::absorb);
    expect(left.undo().value() == Edit{Offset{5}, first.removed, "aXYcd", Offset{2}},
           "an absorbed replacement only changes its new branch and keeps the first restore");
    expect(right.undo().value() == Edit{Offset{4}, "x" + first.removed, "abcd", Offset{2}},
           "a preceding deletion owns the expanded removed text in its own branch");
    const auto saved = original.sealed();
    const auto after_save = saved.pushed(inside, EditBoundary::absorb);
    expect(saved.size() == 1 && saved.position() == 1 && after_save.size() == 2 &&
               after_save.undo().value() == inside,
           "save closes an absorb unit without altering its entry or saved position");
    expect(after_save.undone().undo().value() == first && original.undo().value() == first &&
               saved.undo().value() == first,
           "saved and old snapshots retain their complete original edit");
}

void verify_history_empty_entries()
{
    const auto empty = EditHistory::empty();
    expect(empty.undo().error() == HistoryFailure::nothing_to_undo &&
               empty.redo().error() == HistoryFailure::nothing_to_redo &&
               !empty.applied(0).has_value(),
           "an empty history has typed absence rather than a null entry");
    expect(empty.sealed().size() == 0 && empty.undone().position() == 0 &&
               empty.redone().position() == 0,
           "empty travel and sealing never manufacture an entry");
}

// ---------------------------------------------------------------- スクロール

void verify_scroll_margin()
{
    // scrolloff の余白（#1041）: 余白の中のキャレットは余白の端まで寄せ、文書の先頭では 1 で
    // 止まり、画面の半分を超える余白は (行数 - 1) / 2 に切り詰める。
    expect(first_visible_with_margin(LineNumber{5}, LineNumber{7},
                                     nenenib::core::ViewportRows{10, 3},
                                     nenenib::core::ScrollFollow::minimal) == LineNumber{4},
           "a caret inside the upper margin pulls the window up to keep the margin");
    expect(first_visible_with_margin(LineNumber{5}, LineNumber{12},
                                     nenenib::core::ViewportRows{10, 3},
                                     nenenib::core::ScrollFollow::minimal) == LineNumber{6},
           "a caret inside the lower margin pulls the window down to keep the margin");
    expect(first_visible_with_margin(LineNumber{5}, LineNumber{8},
                                     nenenib::core::ViewportRows{10, 3},
                                     nenenib::core::ScrollFollow::minimal) == LineNumber{5},
           "a caret between the margins does not scroll");
    expect(first_visible_with_margin(LineNumber{5}, LineNumber{2},
                                     nenenib::core::ViewportRows{10, 3},
                                     nenenib::core::ScrollFollow::minimal) == LineNumber{1},
           "the margin stops at the first line");
    expect(first_visible_with_margin(LineNumber{1}, LineNumber{30},
                                     nenenib::core::ViewportRows{10, 999},
                                     nenenib::core::ScrollFollow::minimal) == LineNumber{25},
           "a margin beyond half the window keeps the caret in the middle");
    expect(first_visible_with_margin(LineNumber{25}, LineNumber{31},
                                     nenenib::core::ViewportRows{10, 999},
                                     nenenib::core::ScrollFollow::minimal) == LineNumber{26},
           "a caret one line below the middle scrolls by one line");
    expect(first_visible_with_margin(LineNumber{20}, LineNumber{50},
                                     nenenib::core::ViewportRows{10, 3},
                                     nenenib::core::ScrollFollow::vim) == LineNumber{45},
           "Vim still centers a far caret with a margin");
}

void verify_scroll_bounds()
{
    expect(first_visible_within(LineNumber{1}, 100, 10,
                                nenenib::core::ScrollExtent::filled_viewport) == LineNumber{1},
           "the top is allowed");
    expect(first_visible_within(LineNumber{0}, 100, 10,
                                nenenib::core::ScrollExtent::filled_viewport) == LineNumber{1},
           "line zero clamps up");
    expect(first_visible_within(LineNumber{91}, 100, 10,
                                nenenib::core::ScrollExtent::filled_viewport) == LineNumber{91},
           "the last page");
    expect(first_visible_within(LineNumber{99}, 100, 10,
                                nenenib::core::ScrollExtent::filled_viewport) == LineNumber{91},
           "past the last page");
    expect(first_visible_within(LineNumber{5}, 4, 10,
                                nenenib::core::ScrollExtent::filled_viewport) == LineNumber{1},
           "a buffer shorter than the window cannot scroll");
    expect(first_visible_within(LineNumber{5}, 100, 0,
                                nenenib::core::ScrollExtent::filled_viewport) == LineNumber{5},
           "a window with no room still needs one line");
    expect(first_visible_within(LineNumber{99}, 100, 10, nenenib::core::ScrollExtent::last_line) ==
               LineNumber{99},
           "Vim can put the last document lines at the top");
    expect(first_visible_within(LineNumber{101}, 100, 10, nenenib::core::ScrollExtent::last_line) ==
               LineNumber{100},
           "Vim still clamps beyond the last line");
    expect(first_visible_for_caret(LineNumber{5}, LineNumber{7}, 10,
                                   nenenib::core::ScrollFollow::minimal) == LineNumber{5},
           "a visible caret does not scroll");
    expect(first_visible_for_caret(LineNumber{5}, LineNumber{2}, 10,
                                   nenenib::core::ScrollFollow::minimal) == LineNumber{2},
           "a caret above the window pulls it up");
    expect(first_visible_for_caret(LineNumber{5}, LineNumber{20}, 10,
                                   nenenib::core::ScrollFollow::minimal) == LineNumber{11},
           "a caret below the window pulls it down");
    expect(first_visible_for_caret(LineNumber{5}, LineNumber{5}, 0,
                                   nenenib::core::ScrollFollow::minimal) == LineNumber{5},
           "a window with no room keeps the caret line");
    expect(first_visible_for_caret(LineNumber{11}, LineNumber{8}, 10,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{8},
           "Vim follows minimally just before the upper threshold");
    expect(first_visible_for_caret(LineNumber{11}, LineNumber{7}, 10,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{3},
           "Vim centers at the upper threshold");
    expect(first_visible_for_caret(LineNumber{6}, LineNumber{20}, 10,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{11},
           "Vim follows minimally just before the lower threshold");
    expect(first_visible_for_caret(LineNumber{6}, LineNumber{21}, 10,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{16},
           "Vim centers at the lower threshold");
    expect(first_visible_for_caret(LineNumber{6}, LineNumber{10}, 10,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{6},
           "Vim preserves an explicit scroll while the caret remains visible");
    verify_scroll_margin();
}

void verify_vim_scroll_follow_thresholds()
{
    expect(first_visible_for_caret(LineNumber{10}, LineNumber{8}, 9,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{8},
           "height 9 follows minimally before its upper threshold");
    expect(first_visible_for_caret(LineNumber{10}, LineNumber{7}, 9,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{3},
           "height 9 centers at its upper threshold");
    expect(first_visible_for_caret(LineNumber{6}, LineNumber{19}, 9,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{11},
           "height 9 follows minimally before its lower threshold");
    expect(first_visible_for_caret(LineNumber{6}, LineNumber{20}, 9,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{16},
           "height 9 centers at its lower threshold");
    expect(first_visible_for_caret(LineNumber{12}, LineNumber{9}, 11,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{9},
           "height 11 follows minimally before its upper threshold");
    expect(first_visible_for_caret(LineNumber{12}, LineNumber{8}, 11,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{3},
           "height 11 centers at its upper threshold");
    expect(first_visible_for_caret(LineNumber{6}, LineNumber{22}, 11,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{12},
           "height 11 follows minimally before its lower threshold");
    expect(first_visible_for_caret(LineNumber{6}, LineNumber{23}, 11,
                                   nenenib::core::ScrollFollow::vim) == LineNumber{18},
           "height 11 centers at its lower threshold");
}

void verify_body_layout()
{
    using nenenib::core::FontSize;
    const auto layout = body_layout(640, 360, 96, nenenib::core::default_font_size());
    expect(layout.band == LayoutRect{0, 40, 640, 332}, "the body sits between the two bands");
    expect(layout.gutter == LayoutRect{0, 52, 56, 332}, "the gutter is 56 DIP wide");
    expect(layout.content == LayoutRect{64, 52, 640, 332},
           "the content starts eight DIP after the gutter");
    expect(layout.line_height == 29 && layout.caret_width == 2, "13.5 pt makes a 29 DIP row");
    expect(layout.visible_lines == 9, "280 pixels hold nine 29 DIP lines");
    expect(body_line_rect(layout, 0) == LayoutRect{0, 52, 640, 81}, "the first row");
    expect(body_line_rect(layout, 2) == LayoutRect{0, 110, 640, 139}, "the third row");
    const auto scaled = body_layout(800, 450, 120, nenenib::core::default_font_size());
    expect(scaled.content.left - scaled.gutter.right == 10, "the body padding scales with the DPI");
    expect(scaled.line_height == 36, "29 DIP rounds to 36 pixels at 125 percent");
    expect(scaled.visible_lines == 9, "the taller window holds the same nine lines");
    const auto tiny = body_layout(640, 40, 96, nenenib::core::default_font_size());
    expect(tiny.visible_lines == 0, "a window with no body holds no lines");
    const auto small = body_layout(640, 360, 96, FontSize::from_points(8).value());
    const auto large = body_layout(1280, 720, 192, FontSize::from_points(40).value());
    expect(small.content.left - small.gutter.right == 5 &&
               large.content.left - large.gutter.right == 48,
           "body padding follows the minimum and maximum font sizes and DPI");
    const auto narrow = body_layout(60, 360, 96, nenenib::core::default_font_size());
    const auto gutter_only = body_layout(50, 360, 96, nenenib::core::default_font_size());
    expect(narrow.content.left == narrow.content.right &&
               gutter_only.content.left == gutter_only.content.right,
           "padding and gutter leave an empty rather than inverted narrow content area");
}

// 採用案の配色表（docs/design/2026-09-15-look.md 第 3 節と編集の採用案 第 2 節）の全トークン。
void verify_dark_palette_tokens()
{
    const auto dark = theme_of(BuiltinTheme::ubuntu_aubergine).ui;
    expect(dark.muted == RgbColor{0xB8, 0xA9, 0xB3}, "dark muted");
    expect(dark.gutter == RgbColor{0x8B, 0x79, 0x86}, "dark gutter");
    expect(dark.current_line == RgbColor{0x3E, 0x1A, 0x32}, "dark current line");
    expect(dark.title_bar == RgbColor{0x1E, 0x05, 0x16},
           "dark title bar band is the deep aubergine (D16)");
    expect(dark.tab_active == RgbColor{0x30, 0x0A, 0x24}, "dark active tab");
    expect(dark.tab_active == dark.background, "the dark active tab carries the body ground (D16)");
    expect(dark.status == RgbColor{0x26, 0x07, 0x1D}, "dark status band");
    expect(dark.selection == RgbaColor{RgbColor{0xE9, 0x54, 0x20}, 71},
           "dark selection is orange at 28 percent");
    expect(dark.toggle == RgbColor{0x4A, 0x1E, 0x3D}, "dark toggle ground");
    expect(dark.on_accent == RgbColor{0xFF, 0xFF, 0xFF}, "text on the accent is white");
    expect(dark.panel == RgbColor{0x3B, 0x14, 0x30}, "dark panel");
    expect(dark.panel_border == RgbColor{0x5A, 0x2A, 0x4C}, "dark panel border");
    expect(dark.search == RgbaColor{RgbColor{0xF0, 0xA4, 0x7A}, 89},
           "dark search hit is pale orange at 35 percent");
    expect(dark.ime == RgbColor{0xD7, 0xC4, 0xE5}, "dark IME underline is the pale violet");
}

// OS が暗いモードのときの既定は alloy-core（D208・#2569）。UI の値は導出（derive_ui）なので、
// eng/verify-window.py が照らす値をここでも名指しで見る。
void verify_default_dark_palette_tokens()
{
    expect(theme_for(Appearance::dark) == BuiltinTheme::alloy_core, "dark maps to alloy-core");
    expect(theme_for(Appearance::light) == BuiltinTheme::neutral_light, "light stays neutral");
    const auto dark = palette_for(Appearance::dark);
    expect(dark.background == RgbColor{0x19, 0x15, 0x1B}, "default dark background");
    expect(dark.tab_active == dark.background, "default dark active tab carries the body ground");
    expect(dark.title_bar == RgbColor{0x10, 0x0E, 0x11}, "default dark title bar band");
    expect(dark.accent == RgbColor{0xE4, 0xAF, 0x55}, "default dark accent");
    expect(dark.toggle == RgbColor{0x37, 0x32, 0x36}, "default dark toggle ground");
    expect(dark.current_line == RgbColor{0x28, 0x23, 0x28}, "default dark current line");
    expect(dark.status == RgbColor{0x14, 0x11, 0x16}, "default dark status band");
    expect(dark.ime == RgbColor{0xF0, 0xDB, 0xBB}, "default dark IME underline");
    expect(dark.panel_border == RgbColor{0x48, 0x43, 0x45}, "default dark panel border");
}

// マウスを載せたタブの面は帯とアクティブなタブの各成分の平均（切り捨て・ADR 0056 の決定 12）。
void verify_tab_hover_tokens()
{
    expect(theme_of(BuiltinTheme::ubuntu_aubergine).ui.tab_hover == RgbColor{0x27, 0x07, 0x1D},
           "the dark hovered tab is #27071D");
    expect(theme_of(BuiltinTheme::neutral_light).ui.tab_hover == RgbColor{0xEA, 0xEC, 0xF0},
           "the light hovered tab is #EAECF0");
    const auto half = [](std::uint8_t left, std::uint8_t right)
    { return static_cast<std::uint8_t>((static_cast<int>(left) + static_cast<int>(right)) / 2); };
    for (const Theme &theme : builtin_themes)
    {
        const Palette &ui = theme.ui;
        const RgbColor expected{half(ui.title_bar.red, ui.tab_active.red),
                                half(ui.title_bar.green, ui.tab_active.green),
                                half(ui.title_bar.blue, ui.tab_active.blue)};
        expect(ui.tab_hover == expected,
               (std::string{theme.name} + ": the hovered tab averages the band and the active tab")
                   .c_str());
    }
}

void verify_light_palette_tokens()
{
    const auto light = theme_of(BuiltinTheme::neutral_light).ui;
    expect(palette_for(Appearance::light).background == light.background,
           "light maps to the neutral theme");
    expect(light.muted == RgbColor{0x5C, 0x65, 0x70}, "light muted");
    expect(light.gutter == RgbColor{0x63, 0x69, 0x6F}, "light gutter");
    expect(light.current_line == RgbColor{0xE6, 0xE8, 0xEC}, "light current line");
    expect(light.title_bar == RgbColor{0xE1, 0xE4, 0xE9},
           "light title bar band is one step deeper than the body (D16)");
    expect(light.tab_active == RgbColor{0xF4, 0xF5, 0xF7}, "light active tab");
    expect(light.tab_active == light.background,
           "the light active tab carries the body ground (D16)");
    expect(light.status == RgbColor{0xE9, 0xEB, 0xEF}, "light status band");
    expect(light.selection == RgbaColor{RgbColor{0xE9, 0x54, 0x20}, 56},
           "light selection is orange at 22 percent");
    expect(light.toggle == RgbColor{0xDF, 0xE3, 0xE8}, "light toggle ground");
    expect(light.on_accent == RgbColor{0xFF, 0xFF, 0xFF}, "text on the accent is white");
    expect(light.panel == RgbColor{0xFF, 0xFF, 0xFF}, "light panel");
    expect(light.panel_border == RgbColor{0xD5, 0xD9, 0xE0}, "light panel border");
    expect(light.search == RgbaColor{RgbColor{0xF0, 0xA4, 0x7A}, 77},
           "light search hit is pale orange at 30 percent");
    expect(light.ime == RgbColor{0x5E, 0x27, 0x50}, "light IME underline is the deep aubergine");
}

// ---------------------------------------------------------------- テーマ（ADR 0017）

// WCAG 2.x の相対輝度。浮動小数と std::pow は tests 側にだけ置く（core は整数だけ・決定 7）。
double channel_luminance(std::uint8_t value)
{
    const double level = static_cast<double>(value) / 255.0;
    return level <= 0.03928 ? level / 12.92 : std::pow((level + 0.055) / 1.055, 2.4);
}

double relative_luminance(RgbColor color)
{
    return 0.2126 * channel_luminance(color.red) + 0.7152 * channel_luminance(color.green) +
           0.0722 * channel_luminance(color.blue);
}

double contrast_ratio(RgbColor first, RgbColor second)
{
    const double one = relative_luminance(first) + 0.05;
    const double other = relative_luminance(second) + 0.05;
    return one > other ? one / other : other / one;
}

bool channel_within(std::uint8_t left, std::uint8_t right, int tolerance)
{
    const int difference = static_cast<int>(left) - static_cast<int>(right);
    return difference <= tolerance && -difference <= tolerance;
}

bool within(RgbColor left, RgbColor right, int tolerance)
{
    return channel_within(left.red, right.red, tolerance) &&
           channel_within(left.green, right.green, tolerance) &&
           channel_within(left.blue, right.blue, tolerance);
}

// 背景そのものを除いた本文トークン 15 個。どれかが背景と同じなら埋め忘れである。
std::array<RgbColor, 15> body_filled_tokens(const SyntaxPalette &body)
{
    return {body.foreground, body.cursor,   body.selection, body.current_line, body.line_number,
            body.comment,    body.keyword,  body.string,    body.number,       body.type,
            body.function,   body.constant, body.operators, body.error,        body.warning};
}

// 背景そのものと、背景と同じであることが決まっている tab_active（D16）を除いた UI トークン
// 11 個。on_accent は accent 上で検査する。黒/白の面は本文と同色でも有効（ADR 0117）。
// giant_mark は巨大な行の印（ADR 0139 の決定 2）。
std::array<RgbColor, 11> ui_filled_tokens(const Palette &ui)
{
    return {ui.text,         ui.muted,  ui.gutter,          ui.current_line,
            ui.accent,       ui.toggle, ui.selection.color, ui.panel_border,
            ui.search.color, ui.ime,    ui.giant_mark};
}

// 透ける色 top を不透明な base に重ねた色（Direct2D の source-over・各成分を四捨五入）。
RgbColor laid_over(RgbaColor top, RgbColor base)
{
    const auto mixed = [&top](std::uint8_t over, std::uint8_t under)
    {
        const double alpha = static_cast<double>(top.alpha) / 255.0;
        return static_cast<std::uint8_t>(std::lround((static_cast<double>(over) * alpha) +
                                                     (static_cast<double>(under) * (1.0 - alpha))));
    };
    return RgbColor{mixed(top.color.red, base.red), mixed(top.color.green, base.green),
                    mixed(top.color.blue, base.blue)};
}

// ADR 0017 / 0117: 全テーマで本文・UI・行番号の前景／背景が 4.5:1 以上。
void verify_theme_contrast()
{
    for (const Theme &theme : builtin_themes)
    {
        const std::string name{theme.name};
        expect(contrast_ratio(theme.body.foreground, theme.body.background) >= 4.5,
               (name + ": the body foreground clears 4.5:1 over its background").c_str());
        expect(contrast_ratio(theme.ui.text, theme.ui.background) >= 4.5,
               (name + ": the UI text clears 4.5:1 over its background").c_str());
        expect(contrast_ratio(theme.ui.gutter, theme.ui.gutter_background) >= 4.5,
               (name + ": normal line numbers clear 4.5:1").c_str());
        expect(contrast_ratio(theme.ui.text, theme.ui.gutter_background) >= 4.5,
               (name + ": current line numbers clear 4.5:1").c_str());
        expect(!(theme.ui.gutter_background == theme.ui.background),
               (name + ": the gutter has its own background").c_str());
        expect(!(theme.ui.on_accent == theme.ui.accent),
               (name + ": text on an accent differs from that accent").c_str());
        // #1929: 焦点の行（設定の行・補完の選んだ行）は current_line の面に text の 1 DIP の枠。
        // 枠は panel と current_line の境に乗るので、両方に非テキストの UI の目安 3:1（WCAG
        // 1.4.11）を縛る（current_line と panel の差は色では見分けられないので枠で伝える）。
        expect(contrast_ratio(theme.ui.text, theme.ui.panel) >= 3.0 &&
                   contrast_ratio(theme.ui.text, theme.ui.current_line) >= 3.0,
               (name + ": the focus frame clears 3:1 over the panel and the current line").c_str());
        // #1926: 選ぶ欄の一覧の選ぼうとしている行は selection を一覧の地（background）に重ねた面に
        // text の字と 1 DIP の枠。面の上に重ねた場合（panel）も同じ目安 3:1 を縛る（レビュー R4
        // b）。
        expect(contrast_ratio(theme.ui.text, laid_over(theme.ui.selection, theme.ui.background)) >=
                       3.0 &&
                   contrast_ratio(theme.ui.text, laid_over(theme.ui.selection, theme.ui.panel)) >=
                       3.0,
               (name + ": text clears 3:1 over the selection face of the choice list").c_str());
    }
}

// #1953: アクセントの上の字は、黒と白のうちコントラスト比が大きい方。比は tests の浮動小数の
// 式で測り、core の表としきいとは独立に確かめる。手で書いた on_accent を持つのは採用案の
// 2 テーマだけ（白・ADR 0017 の決定 5）で、ほかは導出の値と一致する。
bool on_accent_is_the_better(RgbColor accent)
{
    const RgbColor chosen = on_accent_for(accent);
    const RgbColor other = chosen == RgbColor{0x00, 0x00, 0x00} ? RgbColor{0xFF, 0xFF, 0xFF}
                                                                : RgbColor{0x00, 0x00, 0x00};
    // 黒と白の比がほぼ等しい色（差 10^-4 未満・core の表の丸めで約 2×10^-5
    // ずれる）はどちらでもよい。
    return contrast_ratio(chosen, accent) + 1e-4 >= contrast_ratio(other, accent);
}

// 全色の格子（各成分 0, 5, 10, …, 255 の 52 段・52³ 点）の index 番目の色。
RgbColor on_accent_grid_color(std::size_t index)
{
    constexpr std::size_t steps = 52;
    const auto level = [](std::size_t step) { return static_cast<std::uint8_t>(step * 5); };
    return RgbColor{level(index / (steps * steps)), level(index / steps % steps),
                    level(index % steps)};
}

void verify_on_accent_contrast()
{
    for (const Theme &theme : builtin_themes)
    {
        const std::string name{theme.name};
        expect(on_accent_is_the_better(theme.ui.accent),
               (name + ": the accent label takes the better of black and white").c_str());
        const bool adopted = theme.name == "ubuntu-aubergine" || theme.name == "neutral-light";
        expect(adopted || theme.ui.on_accent == on_accent_for(theme.ui.accent),
               (name + ": only the adopted palettes write their own accent label").c_str());
    }
    std::size_t worse = 0;
    for (std::size_t index = 0; index < std::size_t{52 * 52 * 52}; ++index)
    {
        worse += on_accent_is_the_better(on_accent_grid_color(index)) ? 0U : 1U;
    }
    expect(worse == 0, "every colour on the grid takes the better of black and white");
    expect(on_accent_for(RgbColor{0xE9, 0x54, 0x20}) == RgbColor{0x00, 0x00, 0x00} &&
               on_accent_for(RgbColor{0x30, 0x0A, 0x24}) == RgbColor{0xFF, 0xFF, 0xFF},
           "black sits on the orange and white on the aubergine");
}

// #713: 明暗の印と本文の地の明るさが食い違わない（相対輝度 0.5 で切る）。取り込みの誤りで
// light の名前の表が暗い既定値を持った（vscode-high-contrast-light）のを機械で止める。
void verify_theme_appearance_matches_background()
{
    for (const Theme &theme : builtin_themes)
    {
        const bool bright = relative_luminance(theme.body.background) >= 0.5;
        expect(bright == (theme.appearance == Appearance::light),
               (std::string{theme.name} + ": the appearance matches the background luminance")
                   .c_str());
    }
    expect(theme_of(BuiltinTheme::vscode_high_contrast_light).appearance == Appearance::light,
           "vscode-high-contrast-light is a light theme");
}

void verify_added_syntax_contrast()
{
    // 既存9件の本文色は保持する。ADR 0117で足した色の10役割だけを対象にする。
    for (std::size_t index = static_cast<std::size_t>(BuiltinTheme::blue);
         index < builtin_themes.size(); ++index)
    {
        const auto &theme = builtin_themes.at(index);
        const auto &body = theme.body;
        const std::array tokens{body.comment, body.keyword,  body.string,   body.number,
                                body.type,    body.function, body.constant, body.operators,
                                body.error,   body.warning};
        for (const auto token : tokens)
        {
            expect(contrast_ratio(token, body.background) >= 4.5,
                   (std::string{theme.name} + ": added syntax roles clear 4.5:1").c_str());
        }
    }
}

void verify_theme_tokens_filled()
{
    for (const Theme &theme : builtin_themes)
    {
        const std::string name{theme.name};
        expect(!theme.source.author.empty() && !theme.source.license.empty() &&
                   !theme.source.url.empty(),
               (name + ": the source names an author, a licence and a URL").c_str());
        for (const RgbColor token : body_filled_tokens(theme.body))
        {
            expect(!(token == theme.body.background),
                   (name + ": every body token differs from the background").c_str());
        }
        for (const RgbColor token : ui_filled_tokens(theme.ui))
        {
            expect(!(token == theme.ui.background),
                   (name + ": every UI token differs from the background").c_str());
        }
    }
}

// 名前の表と enum は同じ添字で引く（決定 6）。最初に一致した行が自分の行なら重複は無い。
void verify_theme_names()
{
    for (std::size_t index = 0; index < builtin_themes.size(); ++index)
    {
        const auto theme = static_cast<BuiltinTheme>(index);
        const auto found = theme_named(theme_of(theme).name);
        const std::string name{theme_of(theme).name};
        expect(found.has_value() && static_cast<std::size_t>(found.value()) == index,
               (name + ": the name round-trips to its own row").c_str());
    }
    expect(builtin_themes.size() == expected_theme_names.size(), "ADR 0117 inventory size");
    for (std::size_t index = 0; index < expected_theme_names.size(); ++index)
    {
        expect(builtin_themes.at(index).name == expected_theme_names.at(index),
               "every accepted theme is present in the specified order");
    }
}

void verify_theme_name_spellings()
{
    expect(theme_named("solarized_dark") == std::optional{BuiltinTheme::solarized_dark},
           "an underscore spells the same name as a hyphen");
    expect(theme_named("night_owl_light") == std::optional{BuiltinTheme::night_owl_light},
           "every underscore is normalised, not just the first");
    expect(theme_named("ubuntu-aubergine") == std::optional{BuiltinTheme::ubuntu_aubergine},
           "the hyphen spelling is the name itself");
    expect(!theme_named("missing-theme").has_value(), "an unknown name selects no theme");
    expect(!theme_named("").has_value(), "the empty name selects no theme");
    expect(!theme_named("Dracula").has_value(), "the names are lowercase only");
    expect(!theme_named("dracula-dark").has_value(), "a longer name does not match a prefix");
}

// derive_ui は constexpr に評価でき、採用案のダークを掛けると地・文字・アクセント・タブが
// 一致する。title_bar は表の近似なのでチャンネルあたり 8 まで（決定 4 の「値ではなく規則」）。
void verify_theme_derivation()
{
    constexpr Palette derived = derive_ui(RgbColor{0x30, 0x0A, 0x24}, RgbColor{0xEE, 0xEE, 0xEC},
                                          RgbColor{0xE9, 0x54, 0x20}, Appearance::dark);
    static_assert(derived.background == RgbColor{0x30, 0x0A, 0x24}, "the ground is the ground");
    static_assert(derived.text == RgbColor{0xEE, 0xEE, 0xEC}, "the text is the foreground");
    static_assert(derived.accent == RgbColor{0xE9, 0x54, 0x20}, "the accent passes through");
    static_assert(derived.tab_active == derived.background, "the active tab carries the ground");
    // 橙 #E95420 の上は黒 5.75:1・白 3.65:1 なので黒（#1953）。採用案の 2 テーマは白を手で
    // 書いた上書きのまま（ADR 0017 の決定 5・値は変えない）。
    static_assert(derived.on_accent == RgbColor{0x00, 0x00, 0x00}, "black sits on the orange");
    static_assert(derived.gutter_background == derived.background,
                  "unspecified gutter background preserves the old surface");
    const Palette adopted = theme_of(BuiltinTheme::ubuntu_aubergine).ui;
    expect(derived.background == adopted.background && derived.text == adopted.text &&
               derived.accent == adopted.accent && derived.tab_active == adopted.tab_active,
           "the rule reproduces the adopted ground, text, accent and active tab");
    expect(derived.selection == adopted.selection,
           "the rule reproduces the adopted selection opacity");
    expect(within(derived.title_bar, adopted.title_bar, 8),
           "the derived title bar stays within eight per channel of the adopted band");
}

void verify_rgba_equality()
{
    constexpr RgbaColor reference{RgbColor{0xE9, 0x54, 0x20}, 71};
    expect(reference == RgbaColor{RgbColor{0xE9, 0x54, 0x20}, 71}, "identical RGBA compares equal");
    expect(!(reference == RgbaColor{RgbColor{0xE9, 0x54, 0x21}, 71}),
           "a different channel compares unequal");
    expect(!(reference == RgbaColor{RgbColor{0xE9, 0x54, 0x20}, 70}),
           "a different alpha compares unequal");
}

void verify_color_equality()
{
    constexpr RgbColor reference{0x30, 0x0A, 0x24};
    expect(reference == RgbColor{0x30, 0x0A, 0x24}, "identical channels compare equal");
    expect(!(reference == RgbColor{0x31, 0x0A, 0x24}), "a different red compares unequal");
    expect(!(reference == RgbColor{0x30, 0x0B, 0x24}), "a different green compares unequal");
    expect(!(reference == RgbColor{0x30, 0x0A, 0x25}), "a different blue compares unequal");
}

void verify_edit_mode()
{
    expect(toggled(EditMode::ordinary) == EditMode::vim, "ordinary toggles to vim");
    expect(toggled(EditMode::vim) == EditMode::ordinary, "vim toggles back to ordinary");
    expect(toggled(toggled(EditMode::ordinary)) == EditMode::ordinary, "two toggles return");
}

// 節目の名前は計測スクリプトの区間名でもあるので、重なったら内訳が読めなくなる。
[[nodiscard]] bool repeats_earlier_name(std::span<const std::string_view> names, std::size_t index)
{
    for (std::size_t earlier = 0; earlier < index; ++earlier)
    {
        if (names[earlier] == names[index])
        {
            return true;
        }
    }
    return false;
}

// 節目は閉じた選択肢で、名前は計測 JSON の正本である（ADR 0011 の決定 1・Issue #19）。
// 並びの前の 15 は起動の経路の正典順で、eng/measure-speed.py の STARTUP_MILESTONES と同じ。後ろの
// 10 は正典順の外（調べの道具・単打の段 #844・面の書式 #2370 の 2 本目）。
constexpr std::array<Milestone, 25> ordered_milestones{Milestone::document_opened,
                                                       Milestone::window_created,
                                                       Milestone::backdrop_applied,
                                                       Milestone::window_shown,
                                                       Milestone::device_created,
                                                       Milestone::swap_chain_created,
                                                       Milestone::composition_bound,
                                                       Milestone::context_created,
                                                       Milestone::text_formats_created,
                                                       Milestone::input_received,
                                                       Milestone::frame_presented,
                                                       Milestone::body_presented,
                                                       Milestone::device_adopted,
                                                       Milestone::question_shown,
                                                       Milestone::question_answered,
                                                       Milestone::probe_started,
                                                       Milestone::probe_finished,
                                                       Milestone::frame_built,
                                                       Milestone::frame_drawn,
                                                       Milestone::panel_formats_started,
                                                       Milestone::project_search_formats_created,
                                                       Milestone::preview_formats_created,
                                                       Milestone::tip_formats_created,
                                                       Milestone::zen_formats_created,
                                                       Milestone::tree_formats_created};
constexpr std::array<std::string_view, 25> milestone_names{"document_opened",
                                                           "window_created",
                                                           "backdrop_applied",
                                                           "window_shown",
                                                           "device_created",
                                                           "swap_chain_created",
                                                           "composition_bound",
                                                           "context_created",
                                                           "text_formats_created",
                                                           "input_received",
                                                           "frame_presented",
                                                           "body_presented",
                                                           "device_adopted",
                                                           "question_shown",
                                                           "question_answered",
                                                           "probe_started",
                                                           "probe_finished",
                                                           "frame_built",
                                                           "frame_drawn",
                                                           "panel_formats_started",
                                                           "project_search_formats_created",
                                                           "preview_formats_created",
                                                           "tip_formats_created",
                                                           "zen_formats_created",
                                                           "tree_formats_created"};

void verify_milestone()
{
    const auto &ordered = ordered_milestones;
    const auto &expected_names = milestone_names;
    std::array<std::string_view, 25> seen{};
    for (std::size_t index = 0; index < ordered.size(); ++index)
    {
        seen[index] = milestone_name(ordered[index]);
        expect(seen[index] == expected_names[index],
               "each milestone names itself for the measurement file");
        expect(!repeats_earlier_name(std::span<const std::string_view>(seen), index),
               "no two milestones share a name");
    }
}

void verify_status_position_boundary(const TextPosition &caret, std::string_view expected,
                                     std::size_t bytes, std::size_t code_points)
{
    const auto held = status_items_for(
        nenenib::core::caret_status_item(caret, nenenib::core::DisplayLanguage::japanese),
        TextEncoding::utf8, LineEnding::crlf, nenenib::core::Language::plain);
    const auto view = held.at(0).text();
    static_cast<void>(status_items_for(
        nenenib::core::caret_status_item(TextPosition{LineNumber{123456}, Column{654321}},
                                         nenenib::core::DisplayLanguage::japanese),
        TextEncoding::utf8_bom, LineEnding::lf, nenenib::core::Language::plain));
    expect(held.at(0).text() == expected, "a later call preserves the owned caret label");
    expect(view == expected, "a later call preserves the borrowed caret label view");
    expect(view.size() == bytes, "the caret label contains exactly the expected bytes");
    expect(held.at(0).code_point_count() == code_points,
           "the caret label counts the expected code points");
}

void verify_status_position_boundaries()
{
    verify_status_position_boundary(TextPosition{LineNumber{0}, Column{0}}, "行 0, 桁 0", 12U, 8U);
    verify_status_position_boundary(TextPosition{LineNumber{10}, Column{100}}, "行 10, 桁 100", 15U,
                                    11U);
    verify_status_position_boundary(TextPosition{LineNumber{99}, Column{999}}, "行 99, 桁 999", 15U,
                                    11U);
    verify_status_position_boundary(TextPosition{LineNumber{100}, Column{999}}, "行 100, 桁 999",
                                    16U, 12U);
}

void verify_status_items()
{
    const auto items =
        status_items_for(nenenib::core::caret_status_item(TextPosition{LineNumber{1}, Column{1}},
                                                          nenenib::core::DisplayLanguage::japanese),
                         TextEncoding::utf8, LineEnding::crlf, nenenib::core::Language::plain);
    expect(items.at(0).text() == "行 1, 桁 1", "the caret position is the first item");
    expect(items.at(1).text() == "UTF-8", "the encoding follows the document");
    expect(items.at(2).text() == "CRLF", "the line ending follows the buffer");
    const auto moved =
        status_items_for(nenenib::core::caret_status_item(TextPosition{LineNumber{9}, Column{24}},
                                                          nenenib::core::DisplayLanguage::japanese),
                         TextEncoding::utf8_bom, LineEnding::lf, nenenib::core::Language::plain);
    expect(moved.at(0).text() == "行 9, 桁 24", "the caret position is formatted from the numbers");
    expect(moved.at(0).code_point_count() == 9, "the formatted position counts code points");
    expect(moved.at(1).text() == "UTF-8 BOM", "a file with a BOM says so");
    expect(moved.at(2).text() == "LF", "an LF buffer says LF");
    const auto japanese =
        status_items_for(nenenib::core::caret_status_item(TextPosition{LineNumber{1}, Column{1}},
                                                          nenenib::core::DisplayLanguage::japanese),
                         TextEncoding::shift_jis, LineEnding::crlf, nenenib::core::Language::plain);
    expect(japanese.at(1).text() == "Shift_JIS", "an old Japanese file says Shift_JIS");
}

// ADR 0161 の決定 4: 右端（言語の右）の 5 つ目の項目「E2 W1」。E だけ・W だけ・両方・打ち切りの
// `+`・0 件は値なし。配置は件数が無ければ右端の幅 0 で間の余白も取らず、あれば言語の右の 96 DIP。
void verify_diagnostic_status_items()
{
    using nenenib::core::DiagnosticCounts;
    using nenenib::core::DiagnosticsCount;
    const auto label = [](DiagnosticCounts counts)
    {
        const auto item = nenenib::core::diagnostic_count_item(counts);
        return item.has_value() ? std::string{item.value().text()} : std::string{"<none>"};
    };
    expect(label(DiagnosticCounts{2, 0, DiagnosticsCount::complete}) == "E2",
           "errors only show E and the count");
    expect(label(DiagnosticCounts{0, 1, DiagnosticsCount::complete}) == "W1",
           "warnings only show W and the count");
    expect(label(DiagnosticCounts{2, 1, DiagnosticsCount::complete}) == "E2 W1",
           "errors and warnings show both");
    expect(label(DiagnosticCounts{600, 400, DiagnosticsCount::truncated}) == "E600 W400+",
           "a truncated list ends with +");
    expect(label(DiagnosticCounts{0, 0, DiagnosticsCount::complete}) == "<none>" &&
               label(DiagnosticCounts{0, 0, DiagnosticsCount::truncated}) == "<none>",
           "no errors and no warnings show no item");
    const auto none = status_bar_layout(960, 360, 96);
    const auto zero =
        status_bar_layout(960, 360, 96, DiagnosticCounts{0, 0, DiagnosticsCount::complete});
    expect(none.items == zero.items && none.diagnostics == zero.diagnostics,
           "zero counts lay out the same as no counts");
    expect(none.diagnostics == LayoutRect{948, 332, 948, 360} && none.items.at(3).right == 948,
           "without counts the count item has no width and takes no gap");
    const auto shown =
        status_bar_layout(960, 360, 96, DiagnosticCounts{1, 0, DiagnosticsCount::complete});
    expect(shown.diagnostics == LayoutRect{852, 332, 948, 360} &&
               shown.items.at(3) == LayoutRect{764, 332, 836, 360},
           "the count is the rightmost item, 96 DIP, right of the language");
    // 360 DIP の窓（R3-1）: 言語を畳み、それでも `:` の入力欄が届かないので件数も幅 0 にする。
    const auto narrow =
        status_bar_layout(360, 360, 96, DiagnosticCounts{1, 0, DiagnosticsCount::complete});
    expect(narrow.items.front().left - 16 >= 96 &&
               narrow.items.front().left >= narrow.toggle.right &&
               width_of(narrow.diagnostics) == 0,
           "a 360 DIP window with counts keeps the input's minimum width and the toggle clear");
    expect(status_bar_hit(shown, 730, 346) == StatusBarHit::line_ending &&
               status_bar_hit(none, 730, 346) == StatusBarHit::none,
           "the hit test follows the items moved by the count");
}

void verify_device_pixels()
{
    expect(to_pixels(40, 96) == 40, "96 DPI is one to one");
    expect(to_pixels(40, 120) == 50, "125 percent scales exactly");
    expect(to_pixels(46, 120) == 58, "a half pixel rounds away from zero");
    expect(to_pixels(40, 144) == 60, "150 percent scales exactly");
    expect(to_pixels(0, 144) == 0, "zero stays zero");
}

void verify_rect_geometry()
{
    constexpr LayoutRect rectangle{10, 20, 30, 40};
    expect(width_of(rectangle) == 20, "width is right minus left");
    expect(height_of(rectangle) == 20, "height is bottom minus top");
    expect(rectangle == LayoutRect{10, 20, 30, 40}, "identical rectangles compare equal");
    expect(!(rectangle == LayoutRect{11, 20, 30, 40}), "a different left compares unequal");
    expect(!(rectangle == LayoutRect{10, 21, 30, 40}), "a different top compares unequal");
    expect(!(rectangle == LayoutRect{10, 20, 31, 40}), "a different right compares unequal");
    expect(!(rectangle == LayoutRect{10, 20, 30, 41}), "a different bottom compares unequal");
    expect(contains(rectangle, 10, 20), "the top left corner is inside");
    expect(!contains(rectangle, 9, 25), "one pixel left of the rectangle is outside");
    expect(!contains(rectangle, 30, 25), "the right edge is a half-open bound");
    expect(!contains(rectangle, 15, 19), "one pixel above the rectangle is outside");
    expect(!contains(rectangle, 15, 40), "the bottom edge is a half-open bound");
}

// 帯の配置の入力（ADR 0056 の決定 8）。送り量 0・マウスなし・アクティブは先頭。
[[nodiscard]] TitleBarLayout bar(std::int32_t width, std::uint32_t dpi, std::size_t tabs)
{
    return title_bar_layout(TitleBarInput{width, dpi, tabs, 0, 0, std::nullopt});
}

[[nodiscard]] TitleBarHit hit_at(const TitleBarLayout &layout, std::int32_t x, std::int32_t y)
{
    return title_bar_target(layout, x, y).hit;
}

void verify_title_bar_rectangles()
{
    const auto layout = bar(640, 96, 1);
    expect(layout.band == LayoutRect{0, 0, 640, 40}, "the band is 40 DIP high");
    expect(layout.close == LayoutRect{594, 0, 640, 40}, "close is the rightmost 46 DIP button");
    expect(layout.maximize == LayoutRect{548, 0, 594, 40}, "maximize sits left of close");
    expect(layout.minimize == LayoutRect{502, 0, 548, 40}, "minimize sits left of maximize");
    expect(layout.tabs == LayoutRect{8, 8, 208, 40}, "one tab is capped at 200 DIP");
    expect(layout.add_tab == LayoutRect{210, 8, 242, 40}, "the plus is 32 DIP after the tabs");
    expect(layout.underline == 2 && layout.corner_radius == 6, "the tab underline and radius");
    expect(layout.tab_count == 1, "an empty tab count is treated as one tab");
    expect(tab_rect(layout, 0) == layout.tabs, "a single tab fills the strip");
}

void verify_title_bar_scaling()
{
    const auto at_125 = bar(800, 120, 1);
    expect(at_125.band == LayoutRect{0, 0, 800, 50}, "the band scales to 125 percent");
    expect(at_125.close == LayoutRect{742, 0, 800, 50}, "the buttons scale to 125 percent");
    expect(at_125.tabs == LayoutRect{10, 10, 260, 50}, "the tab scales to 125 percent");
    const auto at_150 = bar(960, 144, 1);
    expect(at_150.band == LayoutRect{0, 0, 960, 60}, "the band scales to 150 percent");
    expect(at_150.close == LayoutRect{891, 0, 960, 60}, "the buttons scale to 150 percent");
    expect(at_150.tabs == LayoutRect{12, 12, 312, 60}, "the tab scales to 150 percent");
    const auto maximised = bar(2560, 96, 1);
    expect(maximised.close == LayoutRect{2514, 0, 2560, 40}, "close follows the right edge");
    expect(maximised.tabs == LayoutRect{8, 8, 208, 40}, "a wide window does not widen the tab");
}

void verify_title_bar_tab_counts()
{
    const auto two = bar(1280, 96, 2);
    expect(two.tabs == LayoutRect{8, 8, 410, 40}, "two tabs share the strip with a 2 DIP gap");
    expect(tab_rect(two, 0) == LayoutRect{8, 8, 208, 40}, "the first tab starts at the left");
    expect(tab_rect(two, 1) == LayoutRect{210, 8, 410, 40}, "the second tab follows the gap");
    expect(two.add_tab == LayoutRect{412, 8, 444, 40}, "the plus follows the last tab");
    const auto narrow = bar(300, 96, 1);
    expect(narrow.tab_width == 120, "a narrow window clamps the tab to 120 DIP");
    expect(hit_at(narrow, 260, 20) == TitleBarHit::close,
           "the window buttons win over an overlapping tab strip");
}

void verify_title_bar_hits()
{
    const auto layout = bar(640, 96, 1);
    expect(hit_at(layout, 617, 20) == TitleBarHit::close, "the close button centre");
    expect(hit_at(layout, 571, 20) == TitleBarHit::maximize, "the maximize button centre");
    expect(hit_at(layout, 525, 20) == TitleBarHit::minimize, "the minimize button centre");
    expect(hit_at(layout, 226, 20) == TitleBarHit::add_tab, "the plus centre");
    expect(hit_at(layout, 108, 20) == TitleBarHit::tab, "the tab centre");
    expect(hit_at(layout, 300, 20) == TitleBarHit::caption, "the empty strip is the caption");
    expect(hit_at(layout, 4, 2) == TitleBarHit::caption, "above the tab is the caption");
    expect(hit_at(layout, 108, 39) == TitleBarHit::tab,
           "the tab reaches the bottom edge of the band");
    expect(hit_at(layout, 300, 40) == TitleBarHit::none, "below the band is not the caption");
    expect(hit_at(layout, 640, 20) == TitleBarHit::none, "right of the band is nothing");
}

// ---------------------------------------------------------------- 帯の配置（ADR 0056 の決定 8・9）

[[nodiscard]] TitleBarLayout scrolled_bar(std::int32_t width, std::size_t tabs, std::size_t active,
                                          std::int32_t scroll)
{
    return title_bar_layout(TitleBarInput{width, 96, tabs, active, scroll, std::nullopt});
}

// 空きは 帯の幅 − 46 × 3 − 掴む余白 40 −「＋」32 − 間 2 − 左余白 8（1200 なら 980）。
void verify_title_bar_tab_widths()
{
    const auto three = bar(1200, 96, 3);
    expect(three.tab_width == 200 && three.tabs == LayoutRect{8, 8, 612, 40} &&
               three.viewport == three.tabs && !three.overflowing,
           "three tabs fit at 200 DIP and the strip is the viewport");
    expect(three.add_tab == LayoutRect{614, 8, 646, 40} && core::width_of(three.tab_list) == 0,
           "without overflow the plus follows the last tab and there is no list button");
    const auto five = bar(1200, 96, 5);
    expect(five.tab_width == 194 && five.tabs == LayoutRect{8, 8, 986, 40} && !five.overflowing,
           "five tabs share the free width");
    const auto eight = bar(1200, 96, 8);
    expect(eight.tab_width == 120 && !eight.overflowing,
           "eight tabs fit exactly at the 120 DIP minimum");
    const auto nine = bar(1200, 96, 9);
    expect(nine.overflowing && nine.tab_width == 120, "the ninth tab overflows at 120 DIP (D20)");
    expect(nine.viewport == LayoutRect{8, 8, 954, 40} &&
               nine.tab_list == LayoutRect{956, 8, 988, 40} &&
               nine.add_tab == LayoutRect{990, 8, 1022, 40},
           "overflow lays out [viewport][list][plus] before the grab margin");
    expect(nine.tabs == LayoutRect{8, 8, 1104, 40}, "the strip runs past the viewport");
    const auto medium = bar(800, 96, 4);
    expect(medium.tab_width == 143 && !medium.overflowing, "four tabs fit an 800 DIP band");
    const auto crowded = bar(800, 96, 5);
    expect(crowded.overflowing && crowded.viewport == LayoutRect{8, 8, 554, 40} &&
               crowded.tab_list == LayoutRect{556, 8, 588, 40} &&
               crowded.add_tab == LayoutRect{590, 8, 622, 40},
           "five tabs overflow an 800 DIP band");
    const auto small = bar(400, 96, 2);
    expect(small.overflowing && small.viewport == LayoutRect{8, 8, 154, 40} &&
               small.tab_list == LayoutRect{156, 8, 188, 40},
           "a narrow band keeps the list button and the plus");
}

void verify_title_bar_overflow_scaling()
{
    const auto at_125 = bar(1500, 120, 3);
    expect(at_125.tab_width == 250 && at_125.tabs == LayoutRect{10, 10, 766, 50},
           "three tabs at 125 percent keep the 200 DIP cap");
    const auto at_150 = bar(1200, 144, 5);
    expect(at_150.overflowing && at_150.viewport == LayoutRect{12, 12, 831, 60} &&
               at_150.tab_list == LayoutRect{834, 12, 882, 60} &&
               at_150.add_tab == LayoutRect{885, 12, 933, 60},
           "overflow at 150 percent scales the list button and the plus");
    const auto scrolled = title_bar_layout(TitleBarInput{1200, 144, 5, 0, 40, std::nullopt});
    expect(scrolled.scroll == 60 && scrolled.tabs.left == 12 - 60,
           "the DIP scroll becomes physical pixels");
}

void verify_title_bar_scroll_clamp()
{
    expect(scrolled_bar(1200, 9, 0, -50).scroll == 0, "a negative scroll is clamped to 0");
    expect(scrolled_bar(1200, 9, 0, 1000).scroll == 150,
           "the scroll stops where the last tab meets the viewport end");
    const auto shifted = scrolled_bar(1200, 9, 0, 100);
    expect(shifted.tabs.left == -92 && tab_rect(shifted, 1) == LayoutRect{30, 8, 150, 40},
           "tab rectangles are shifted by the scroll");
    expect(scrolled_bar(1200, 3, 0, 50).scroll == 0, "a band without overflow never scrolls");
    const auto start = bar(1200, 96, 9);
    expect(tab_visible(start, 0) && tab_visible(start, 7) && !tab_visible(start, 8),
           "a tab partly inside the viewport is visible and one past it is not");
    const auto far = scrolled_bar(1200, 9, 0, 150);
    expect(!tab_visible(far, 0) && tab_visible(far, 8) && !tab_visible(far, 9),
           "scrolling hides the leftmost tab and shows the last one");
}

void verify_title_bar_scroll_into_view()
{
    const auto input = [](std::size_t active, std::int32_t scroll)
    { return TitleBarInput{1200, 96, 9, active, scroll, std::nullopt}; };
    expect(tabs_scrolled_into_view(input(8, 0)) == 150,
           "an active tab hidden on the right is scrolled in by its right edge");
    expect(tabs_scrolled_into_view(input(0, 150)) == 0,
           "an active tab hidden on the left is scrolled in by its left edge");
    expect(tabs_scrolled_into_view(input(4, 100)) == 100, "a visible active tab keeps the scroll");
    expect(tabs_scrolled_into_view(input(7, 0)) == 28,
           "a partly hidden active tab moves the least to show all of it");
    expect(tabs_scrolled_into_view(TitleBarInput{1200, 96, 3, 2, 50, std::nullopt}) == 0,
           "without overflow the scroll is 0");
}

void verify_title_bar_wheel()
{
    const auto input = [](std::int32_t scroll)
    { return TitleBarInput{1200, 96, 9, 0, scroll, std::nullopt}; };
    expect(tabs_scrolled_by(input(0), -1) == 122, "one notch toward the user shows the next tab");
    expect(tabs_scrolled_by(input(0), -2) == 150, "the wheel stops at the right end");
    expect(tabs_scrolled_by(input(150), 1) == 28, "one notch away scrolls back one tab");
    expect(tabs_scrolled_by(input(150), 5) == 0, "the wheel stops at the left end");
    expect(tabs_scrolled_by(TitleBarInput{1200, 96, 3, 0, 0, std::nullopt}, -1) == 0,
           "the wheel does nothing without overflow");
}

// × は アクティブなタブと、マウスを載せたタブにだけある（D21）。
void verify_title_bar_close_buttons()
{
    const auto hovered =
        title_bar_layout(TitleBarInput{1200, 96, 3, 1, 0, TitleBarTarget{TitleBarHit::tab, 2}});
    expect(tab_close_rect(hovered, 1) == std::optional{LayoutRect{380, 12, 404, 36}},
           "the active tab has a 24 DIP close button 6 DIP from its right edge");
    expect(tab_close_rect(hovered, 2) == std::optional{LayoutRect{582, 12, 606, 36}},
           "the hovered tab has a close button");
    expect(!tab_close_rect(hovered, 0).has_value() && !tab_close_rect(hovered, 3).has_value(),
           "other tabs have no close button");
    const auto on_close = title_bar_layout(
        TitleBarInput{1200, 96, 3, 1, 0, TitleBarTarget{TitleBarHit::tab_close, 0}});
    expect(tab_close_rect(on_close, 0).has_value(),
           "hovering the close button keeps the close button");
    const auto on_plus =
        title_bar_layout(TitleBarInput{1200, 96, 3, 1, 0, TitleBarTarget{TitleBarHit::add_tab, 0}});
    expect(!tab_close_rect(on_plus, 0).has_value(), "the plus is not a hovered tab");
}

void verify_title_bar_targets()
{
    const auto layout =
        title_bar_layout(TitleBarInput{1200, 96, 3, 1, 0, TitleBarTarget{TitleBarHit::tab, 2}});
    expect(title_bar_target(layout, 100, 20) == TitleBarTarget{TitleBarHit::tab, 0},
           "a tab carries its band position");
    expect(title_bar_target(layout, 190, 20) == TitleBarTarget{TitleBarHit::tab, 0},
           "a tab without a close button is the tab to its right edge");
    expect(hit_at(layout, 208, 20) == TitleBarHit::caption &&
               hit_at(layout, 209, 20) == TitleBarHit::caption,
           "the gap between tabs is the caption");
    expect(title_bar_target(layout, 210, 20) == TitleBarTarget{TitleBarHit::tab, 1},
           "the next tab starts after the gap");
    expect(title_bar_target(layout, 390, 20) == TitleBarTarget{TitleBarHit::tab_close, 1},
           "the close button wins over its tab");
    expect(title_bar_target(layout, 590, 20) == TitleBarTarget{TitleBarHit::tab_close, 2},
           "the hovered tab's close button is hit");
    expect(hit_at(layout, 630, 20) == TitleBarHit::add_tab &&
               hit_at(layout, 700, 20) == TitleBarHit::caption,
           "the plus and the grab margin");
    expect(hit_at(layout, 1170, 20) == TitleBarHit::close &&
               hit_at(layout, 1130, 20) == TitleBarHit::maximize &&
               hit_at(layout, 1080, 20) == TitleBarHit::minimize,
           "the window buttons");
    const auto overflow = bar(1200, 96, 9);
    expect(hit_at(overflow, 970, 20) == TitleBarHit::tab_list &&
               hit_at(overflow, 1000, 20) == TitleBarHit::add_tab,
           "the list button and the plus of an overflowing band");
    expect(hit_at(overflow, 955, 20) == TitleBarHit::caption,
           "a tab running past the viewport is not hit outside it");
    const auto shifted = scrolled_bar(1200, 9, 0, 150);
    expect(title_bar_target(shifted, 20, 20) == TitleBarTarget{TitleBarHit::tab, 1},
           "a scrolled band hits the tab under the point");
}

void verify_status_bar_rectangles()
{
    const auto layout = status_bar_layout(640, 360, 96);
    expect(layout.band == LayoutRect{0, 332, 640, 360}, "the band is the bottom 28 DIP");
    expect(layout.toggle == LayoutRect{12, 334, 106, 358}, "the toggle is 94 by 24 DIP");
    expect(layout.toggle_ordinary == LayoutRect{14, 336, 58, 356}, "the ordinary half");
    expect(layout.toggle_vim == LayoutRect{60, 336, 104, 356}, "the Vim half");
    expect(layout.mode == LayoutRect{122, 332, 194, 360}, "the mode label follows the toggle");
    expect(layout.items.at(0) == LayoutRect{304, 332, 400, 360}, "the caret position item");
    expect(layout.items.at(1) == LayoutRect{416, 332, 488, 360}, "the encoding item is 72 DIP");
    expect(layout.items.at(2) == LayoutRect{504, 332, 540, 360}, "the line ending item");
    expect(layout.items.at(3) == LayoutRect{556, 332, 628, 360},
           "the language item is 72 DIP at the right end (ADR 0154)");
    expect(layout.corner_radius == 6 && layout.segment_radius == 4, "the toggle radii");
}

// 測った文の幅に合わせた配置（#1658）。layout は 640 × 360 DIP（モード 122〜194・行と桁 304〜400・
// 印 278〜302）。
void verify_status_bar_fitted()
{
    using nenenib::core::status_bar_fitted;
    const auto layout = status_bar_layout(640, 360, 96);
    const auto same = status_bar_fitted(layout, 96, 40, 90);
    expect(same.items == layout.items && same.display == layout.display && same.mode == layout.mode,
           "texts that fit keep the unmeasured place");
    const auto wide = status_bar_fitted(layout, 96, 40, 110);
    expect(wide.items.at(0) == LayoutRect{290, 332, 400, 360} &&
               wide.display == LayoutRect{264, 332, 288, 360} &&
               wide.items.at(1) == layout.items.at(1),
           "a wide line and column widens its item to the left and moves the mark beside it");
    // モード 122 + 152 + 間 6 = 280 は印の左端 278 を越える（150 なら 278 でちょうど入る）。
    const auto marked = status_bar_fitted(layout, 96, 152, 90);
    expect(status_bar_fitted(layout, 96, 150, 90).display == layout.display,
           "a mark that starts exactly at the gap after the mode text stays");
    expect(marked.items.at(0) == layout.items.at(0) && nenenib::core::width_of(marked.display) == 0,
           "the mark that would reach the mode text is dropped first");
    const auto narrow = status_bar_layout(360, 200, 96);
    const auto dropped = status_bar_fitted(narrow, 96, 40, 70);
    expect(nenenib::core::width_of(dropped.items.at(0)) == 0 &&
               dropped.items.at(0).right == narrow.items.at(0).right &&
               dropped.items.at(1) == narrow.items.at(1),
           "a line and column that would reach the mode text is dropped and the others stay");
    const auto kept = status_bar_fitted(narrow, 96, 30, 48);
    expect(kept.items.at(0) == narrow.items.at(0),
           "a short line and column beside a short mode text stays in the smallest window");
}

// モードの文の後ろの欄（録画と診断の文・ADR 0161 の 2026-11-24 の追補・#2025）。layout は
// verify_status_bar_fitted と同じ 640 × 360 DIP（行と桁 304〜400・印 278〜302）。
void verify_status_after_mode()
{
    using nenenib::core::status_after_mode;
    using nenenib::core::width_of;
    const auto layout = status_bar_layout(640, 360, 96);
    expect(status_after_mode(layout, 180, false, LayoutRect{}) ==
                   LayoutRect{180, layout.band.top, 304, layout.band.bottom} &&
               status_after_mode(layout, 180, true, LayoutRect{}) ==
                   LayoutRect{180, layout.band.top, 278, layout.band.bottom},
           "the text after the mode ends before the line and column, or before the mark");
    const auto narrow = status_bar_layout(360, 200, 96);
    const auto full = status_after_mode(narrow, narrow.items.at(0).left + 5, false, LayoutRect{});
    expect(
        width_of(full) == 0 && full.left == narrow.items.at(0).left + 5,
        "when the toggle and the mode fill the left side there is no room and nothing is written");
    const auto dropped = nenenib::core::status_bar_fitted(narrow, 96, 40, 70);
    expect(status_after_mode(dropped, 180, false, LayoutRect{}).right == narrow.items.at(0).right,
           "a dropped line and column leaves its place to the text after the mode");
}

void verify_status_bar_scaling()
{
    const auto at_125 = status_bar_layout(800, 450, 120);
    expect(at_125.band == LayoutRect{0, 415, 800, 450}, "the band scales to 125 percent");
    expect(at_125.toggle == LayoutRect{15, 417, 134, 448}, "the toggle scales to 125 percent");
    const auto at_150 = status_bar_layout(960, 540, 144);
    expect(at_150.band == LayoutRect{0, 498, 960, 540}, "the band scales to 150 percent");
    expect(at_150.toggle == LayoutRect{18, 501, 159, 537}, "the toggle scales to 150 percent");
    const auto tiny = status_bar_layout(640, 10, 96);
    expect(tiny.band == LayoutRect{0, 0, 640, 10}, "a window shorter than the band keeps the top");
}

void verify_status_bar_hits()
{
    const auto layout = status_bar_layout(640, 360, 96);
    expect(status_bar_hit(layout, 36, 346) == StatusBarHit::toggle_ordinary, "the ordinary centre");
    expect(status_bar_hit(layout, 82, 346) == StatusBarHit::toggle_vim, "the Vim centre");
    expect(status_bar_hit(layout, 59, 346) == StatusBarHit::none, "the gap between the halves");
    expect(status_bar_hit(layout, 300, 346) == StatusBarHit::none, "the empty band is nothing");
    expect(status_bar_hit(layout, 36, 300) == StatusBarHit::none, "the text area is nothing");
}

// ---------------------------------------------------------------- 文字コードと改行

void verify_encoding_labels()
{
    expect(encoding_label(TextEncoding::utf8) == "UTF-8", "the plain label");
    expect(encoding_label(TextEncoding::utf8_bom) == "UTF-8 BOM", "the BOM label");
    expect(encoding_label(TextEncoding::shift_jis) == "Shift_JIS", "the Japanese label");
    expect(encoding_label(TextEncoding::utf16_le) == "UTF-16 LE", "the UTF-16 LE label");
    expect(encoding_label(TextEncoding::utf16_be) == "UTF-16 BE", "the UTF-16 BE label");
    expect(nenenib::core::utf16_le_byte_order_mark() == "\xFF\xFE" &&
               nenenib::core::utf16_be_byte_order_mark() == "\xFE\xFF",
           "the UTF-16 BOMs are two bytes in either order");
    expect(byte_order_mark() == "\xEF\xBB\xBF", "the BOM is three bytes");
    expect(without_byte_order_mark("abc") == "abc", "text without a BOM is unchanged");
    expect(without_byte_order_mark(std::string(byte_order_mark()) + "abc") == "abc",
           "the BOM is dropped from the front");
    expect(without_byte_order_mark("\xEF\xBB").size() == 2, "half a BOM is not a BOM");
}

// UTF-16 の BOM は UTF-8 の判定より先に見て、後ろが UTF-16 として正しくなければ断る（ADR 0149）。
void verify_utf16_detection()
{
    expect(detect_encoding(std::string("\xFF\xFE\x00\x41", 4)).value() == TextEncoding::utf16_le,
           "FF FE labels UTF-16 LE");
    expect(detect_encoding(std::string("\xFE\xFF\x41\x00", 4)).value() == TextEncoding::utf16_be,
           "FE FF labels UTF-16 BE");
    expect(detect_encoding("\xFF\xFE").value() == TextEncoding::utf16_le &&
               detect_encoding("\xFE\xFF").value() == TextEncoding::utf16_be,
           "a UTF-16 BOM on its own is an empty UTF-16 document");
    expect(detect_encoding(std::string("\xFF\xFE\x41", 3)).error() ==
               EncodingFailure::odd_utf16_length,
           "an odd body behind FF FE is its own failure");
    expect(detect_encoding(std::string("\xFE\xFF\x00\x41\x00", 5)).error() ==
               EncodingFailure::odd_utf16_length,
           "an odd body behind FE FF is its own failure");
    expect(detect_encoding(std::string("\xFF\xFE\x3D\xD8", 4)).error() ==
               EncodingFailure::undecodable,
           "a high surrogate at the end is undecodable");
    expect(detect_encoding(std::string("\xFF\xFE\x00\xDE\x41\x00", 6)).error() ==
               EncodingFailure::undecodable,
           "a lone low surrogate is undecodable");
    expect(detect_encoding(std::string("\xFE\xFF\xD8\x3D\x00\x41", 6)).error() ==
               EncodingFailure::undecodable,
           "a high surrogate followed by a plain unit is undecodable");
    expect(detect_encoding(std::string("\xFF\xFE\x3D\xD8\x00\xDE", 6)).value() ==
               TextEncoding::utf16_le,
           "a surrogate pair is accepted");
}

// UTF-32 の BOM は UTF-16 より先に見て断る。FF FE 00 で切れる列と FF FE 00 41 は UTF-16
// のまま（#734）。
void verify_utf32_rejection()
{
    expect(detect_encoding(std::string("\xFF\xFE\x00\x00", 4)).error() ==
               EncodingFailure::unsupported_utf32,
           "FF FE 00 00 is the UTF-32 LE BOM and is rejected");
    expect(detect_encoding(std::string("\x00\x00\xFE\xFF", 4)).error() ==
               EncodingFailure::unsupported_utf32,
           "00 00 FE FF is the UTF-32 BE BOM and is rejected");
    expect(detect_encoding(std::string("\xFF\xFE\x00", 3)).error() ==
               EncodingFailure::odd_utf16_length,
           "FF FE 00 is still an odd UTF-16 body");
    expect(detect_encoding(std::string("\xFF\xFE\x00\x41", 4)).value() == TextEncoding::utf16_le,
           "FF FE 00 41 is still UTF-16 LE (NUL and A)");
}

void verify_encoding_detection()
{
    expect(detect_encoding("").value() == TextEncoding::utf8, "an empty file is UTF-8");
    expect(detect_encoding("plain ASCII\r\n").value() == TextEncoding::utf8, "ASCII is UTF-8");
    expect(detect_encoding("日本語").value() == TextEncoding::utf8, "valid UTF-8 always wins");
    expect(detect_encoding(std::string(byte_order_mark()) + "日本語").value() ==
               TextEncoding::utf8_bom,
           "a BOM in front of valid UTF-8 is UTF-8 BOM");
    expect(detect_encoding(std::string(byte_order_mark())).value() == TextEncoding::utf8_bom,
           "a BOM on its own is UTF-8 BOM");
    // BOM の後ろが壊れていれば BOM とは見なさない。残りが CP932 でもなければ開かない（決定 3）。
    expect(detect_encoding(std::string(byte_order_mark()) + "\xFF").error() ==
               EncodingFailure::undecodable,
           "a BOM followed by bytes that are neither is rejected");
    expect(!detect_encoding(std::string(byte_order_mark()) + "\x93\xFA").has_value(),
           "a BOM is a label: the body after it never falls through to CP932");
    expect(detect_encoding("\x93\xFA\x96\x7B").value() == TextEncoding::shift_jis,
           "日本 in CP932 is Shift_JIS");
    expect(detect_encoding("\x81\x40").value() == TextEncoding::shift_jis,
           "a CP932 pair with a low trail byte");
    expect(detect_encoding("\xB1\xB2\xB3").value() == TextEncoding::shift_jis,
           "half width katakana are single CP932 bytes");
    expect(detect_encoding("abc\x93\xFA").value() == TextEncoding::shift_jis,
           "ASCII mixed with CP932 pairs");
    expect(!detect_encoding("\x93").has_value(), "a lead byte at the end of the file");
    expect(!detect_encoding("\x81\x20").has_value(), "a trail byte below the range");
    expect(!detect_encoding("\x81\x7F").has_value(), "a trail byte in the gap");
    expect(!detect_encoding("\xA0").has_value(), "0xA0 is neither a single byte nor a lead byte");
    expect(!detect_encoding("\xFF\x41").has_value(), "0xFF without the second BOM byte is neither");
    verify_utf16_detection();
    verify_utf32_rejection();
}

void verify_line_ending_detection()
{
    expect(detect_line_ending("一行目\r\n二行目") == LineEnding::crlf, "CRLF is seen");
    expect(detect_line_ending("一行目\n二行目") == LineEnding::lf, "LF is seen");
    expect(detect_line_ending("一行だけ") == LineEnding::crlf, "no newline means CRLF");
    expect(detect_line_ending("") == LineEnding::crlf, "an empty file means CRLF");
    expect(detect_line_ending("a\r\nb\nc") == LineEnding::crlf, "the first newline decides");
    expect(detect_line_ending("a\nb\r\nc") == LineEnding::lf, "the first newline decides, again");
    expect(detect_line_ending("\na") == LineEnding::lf, "a newline at the very start is LF");
    expect(detect_line_ending("a\rb") == LineEnding::crlf, "a lone CR is not a newline");
}

// 本文が持つ改行の形と、行の切り方（ADR 0036 の決定 1 と決定 2）。'\n' の直前の '\r' を
// 改行の一部として外すのは CRLF の本文だけで、LF の本文の '\r' は 1 文字である。
void verify_line_ending_model()
{
    expect(TextBuffer::empty().line_ending() == LineEnding::crlf, "a new buffer is CRLF");
    const auto lf = TextBuffer::from_utf8("abc\nde\r\nfgh").value();
    expect(lf.line_ending() == LineEnding::lf, "the first newline decides the form");
    expect(lf.line_count() == 3, "the CR before the LF does not add a line");
    expect(lf.line_text(LineNumber{2}) == "de\r", "an LF document keeps the CR at the line end");
    expect(lf.line_end(LineNumber{2}) == Offset{7}, "the content of the line ends after the CR");
    expect(lf.line_terminator_end(LineNumber{2}) == Offset{8}, "the newline is the LF alone");
    expect(lf.position_of(Offset{6}) == TextPosition{LineNumber{2}, Column{3}},
           "the CR is the third code point of its line");
    expect(lf.offset_of(TextPosition{LineNumber{2}, Column{3}}) == Offset{6},
           "and the third column is that CR");
    const auto lone = TextBuffer::from_utf8("a\rb\ncd").value();
    expect(lone.line_ending() == LineEnding::lf && lone.line_text(LineNumber{1}) == "a\rb",
           "a CR inside a line is a character");
    const auto doubled = TextBuffer::from_utf8("a\nb\r\r\nc").value();
    expect(doubled.line_text(LineNumber{2}) == "b\r\r", "an LF document keeps both CRs");

    const auto crlf = TextBuffer::from_utf8("abc\r\nde\r\r\nfgh").value();
    expect(crlf.line_ending() == LineEnding::crlf, "the first CRLF decides the form");
    expect(crlf.line_count() == 3, "CRLF is one newline");
    expect(crlf.line_text(LineNumber{2}) == "de\r",
           "in a CRLF document only the CR next to the LF belongs to the newline");
    expect(crlf.line_end(LineNumber{2}) == Offset{8}, "the extra CR stays in the content");
    expect(crlf.line_terminator_end(LineNumber{2}) == Offset{10}, "the newline is the CRLF");
    expect(crlf.line_text(LineNumber{1}) == "abc", "the plain CRLF line has no CR");
    const auto single = TextBuffer::from_utf8("a\r\nb").value();
    expect(single.line_text(LineNumber{1}) == "a", "the CR of a CRLF newline is not content");

    expect(lf.insert(Offset{0}, "x\r\ny").line_ending() == LineEnding::lf,
           "an insertion does not change the form the document was read with");
    expect(crlf.erase(Offset{0}, Offset{5}).line_ending() == LineEnding::crlf,
           "and neither does a removal");
    expect(TextBuffer::empty().insert(Offset{0}, "a\nb").line_ending() == LineEnding::crlf,
           "an empty buffer stays CRLF, which is what Enter inserts");
}

// ---------------------------------------------------------------- 経路と題名

void verify_file_path()
{
    const auto windows = FilePath::parse("C:\\work\\note.txt");
    expect(windows.has_value() && windows.value().text() == "C:\\work\\note.txt",
           "a Windows path is kept as it came");
    expect(windows.value().file_name() == "note.txt", "the name is what follows the last slash");
    expect(FilePath::parse("/home/hide/note.md").value().file_name() == "note.md",
           "a forward slash separates too");
    expect(FilePath::parse("note.txt").value().file_name() == "note.txt",
           "a bare name is its own file name");
    expect(FilePath::parse("C:\\work\\").value().file_name().empty(),
           "a path that ends in a separator has no name");
    expect(FilePath::parse("").error() == TextFailure::empty, "the empty path is rejected");
    expect(FilePath::parse("a\nb").error() == TextFailure::control_character,
           "a control character is rejected");
    expect(FilePath::parse("\xFF").error() == TextFailure::invalid_utf8,
           "a path that is not UTF-8 is rejected");
    expect(windows.value() == FilePath::parse("C:\\work\\note.txt").value(),
           "paths compare on the text");
    expect(!(windows.value() == FilePath::parse("C:\\work\\other.txt").value()),
           "different paths do not compare equal");
}

void verify_tab_title_boundaries()
{
    const std::array<std::string, 6> names{{
        std::string(252U, 'a'),
        std::string(253U, 'a'),
        std::string(257U, 'a'),
        std::string(250U, 'a') + "🖋.txt",
        std::string(248U, 'a') + "🖋.txt",
        std::string(250U, 'a') + "日.txt",
    }};
    const std::array<SaveState, 6> states{{
        SaveState::modified,
        SaveState::modified,
        SaveState::saved,
        SaveState::saved,
        SaveState::modified,
        SaveState::saved,
    }};
    const std::array<std::string, 6> expected{{
        "● " + std::string(252U, 'a'),
        "● " + std::string(249U, 'a') + "…",
        std::string(253U, 'a') + "…",
        std::string(250U, 'a') + "…",
        "● " + std::string(248U, 'a') + "…",
        std::string(250U, 'a') + "日…",
    }};
    constexpr std::array<std::size_t, 6> code_points{254U, 252U, 254U, 251U, 251U, 252U};
    for (std::size_t index = 0; index < names.size(); ++index)
    {
        const auto title = tab_title_for(FilePath::parse(names.at(index)).value(), states.at(index),
                                         nenenib::core::DisplayLanguage::japanese);
        expect(title.text() == expected.at(index) &&
                   title.code_point_count() == code_points.at(index),
               "the exact title and code point count preserve the marked UTF-8 boundary");
    }
}

void verify_tab_titles()
{
    expect(tab_title_for(std::nullopt, SaveState::saved, nenenib::core::DisplayLanguage::japanese)
                   .text() == "無題",
           "no path at all is 無題");
    expect(
        tab_title_for(std::nullopt, SaveState::modified, nenenib::core::DisplayLanguage::japanese)
                .text() == "● 無題",
        "an unsaved buffer carries the mark");
    const auto path = FilePath::parse("C:\\work\\note.txt").value();
    expect(tab_title_for(path, SaveState::saved, nenenib::core::DisplayLanguage::japanese).text() ==
               "note.txt",
           "a saved file is its name");
    expect(
        tab_title_for(path, SaveState::modified, nenenib::core::DisplayLanguage::japanese).text() ==
            "● note.txt",
        "an unsaved file carries the mark before the name");
    expect(tab_title_for(FilePath::parse("C:\\").value(), SaveState::saved,
                         nenenib::core::DisplayLanguage::japanese)
                   .text() == "C:\\",
           "a path without a name falls back to the path");
    const auto clipped = tab_title_for(FilePath::parse(std::string(300, 'a')).value(),
                                       SaveState::saved, nenenib::core::DisplayLanguage::japanese);
    expect(clipped.text().size() <= DisplayText::maximum_bytes, "a long name is clipped");
    expect(clipped.text().ends_with("…"), "the clipped name says it was clipped");
    std::string wide_name;
    for (std::size_t index = 0; index < 100; ++index)
    {
        wide_name += "あ";
    }
    const auto wide_clipped = tab_title_for(FilePath::parse(wide_name).value(), SaveState::modified,
                                            nenenib::core::DisplayLanguage::japanese);
    expect(wide_clipped.text().size() <= DisplayText::maximum_bytes, "wide names are clipped too");
    expect(validate_utf8(wide_clipped.text()).has_value(),
           "the clip lands on a code point boundary");
    expect(wide_clipped.text().starts_with("● "), "the mark survives the clip");
    verify_tab_title_boundaries();
}

void verify_save_state_of_document()
{
    const Document untouched{std::nullopt, TextEncoding::utf8, std::size_t{0}};
    expect(save_state_of(untouched, 0) == SaveState::saved, "the start of a new buffer is saved");
    expect(save_state_of(untouched, 1) == SaveState::modified, "one edit away is modified");
    const Document adrift{std::nullopt, TextEncoding::utf8, std::nullopt};
    expect(save_state_of(adrift, 0) == SaveState::modified,
           "a buffer with no save point is always modified");
}
} // namespace

void verify_display_text_accepts_ascii()
{
    expect_accepted("NeNe Nib 0.1.0", 14, "ASCII line is accepted");
    expect_accepted(" ", 1, "a single space is accepted");
}

// ---------------------------------------------------------------- 履歴

void verify_history_coalescing()
{
    const auto history = EditHistory::empty()
                             .pushed(Edit{Offset{0}, "", "a", Offset{0}}, EditBoundary::coalesce)
                             .pushed(Edit{Offset{1}, "", "b", Offset{1}}, EditBoundary::coalesce)
                             .pushed(Edit{Offset{2}, "", "c", Offset{2}}, EditBoundary::coalesce);
    expect(history.size() == 1 && history.position() == 1, "three keystrokes are one unit");
    expect(history.undo().value() == Edit{Offset{0}, "", "abc", Offset{0}},
           "the unit holds all three");
    const auto broken = history.pushed(Edit{Offset{3}, "", "d", Offset{3}}, EditBoundary::separate);
    expect(broken.size() == 2, "a separate boundary starts a new unit");
    const auto jumped = history.pushed(Edit{Offset{9}, "", "d", Offset{9}}, EditBoundary::coalesce);
    expect(jumped.size() == 2, "an insert somewhere else starts a new unit");
    const auto removed =
        history.pushed(Edit{Offset{3}, "x", "", Offset{3}}, EditBoundary::coalesce);
    expect(removed.size() == 2, "a deletion never joins the unit before it");
    const auto after_removal =
        removed.pushed(Edit{Offset{3}, "", "y", Offset{3}}, EditBoundary::coalesce);
    expect(after_removal.size() == 3, "an insert after a deletion starts its own unit");
    const auto sealed = history.sealed();
    expect(sealed.size() == 1 && sealed.position() == 1, "sealing keeps the edits and the place");
    const auto after_seal =
        sealed.pushed(Edit{Offset{3}, "", "d", Offset{3}}, EditBoundary::coalesce);
    expect(after_seal.size() == 2 && after_seal.position() == 2,
           "a sealed unit does not take the next keystroke");
    const auto first =
        EditHistory::empty().pushed(Edit{Offset{0}, "", "a", Offset{0}}, EditBoundary::coalesce);
    expect(first.size() == 1, "the first edit has nothing to join");
}

namespace
{
// 改訂番号は編集・undo・redo のたびに増え、sealed では変わらない（ADR 0137 の決定 2）。
// まとめられた打鍵と undo の後の別の編集は位置を同じ値に戻すが、改訂番号は戻らない。
void verify_history_revision()
{
    const auto empty = EditHistory::empty();
    expect(empty.revision() == 0, "an empty history starts at revision 0");
    const auto typed = empty.pushed(Edit{Offset{0}, "", "a", Offset{0}}, EditBoundary::coalesce);
    const auto more = typed.pushed(Edit{Offset{1}, "", "b", Offset{1}}, EditBoundary::coalesce);
    expect(more.position() == typed.position() && more.revision() > typed.revision(),
           "a keystroke folded into the unit keeps the place but moves the revision");
    const auto sealed = more.sealed();
    expect(sealed.revision() == more.revision(), "sealing does not move the revision");
    const auto undone = sealed.undone();
    expect(undone.revision() > sealed.revision(), "undo moves the revision");
    const auto other = undone.pushed(Edit{Offset{0}, "", "z", Offset{0}}, EditBoundary::separate);
    expect(other.position() == sealed.position() && other.revision() > undone.revision(),
           "another edit after undo returns to the same place with a new revision");
    const auto redone = undone.redone();
    expect(redone.revision() > undone.revision(), "redo moves the revision");
}
} // namespace

// INSERT の1単位。範囲内編集と直前の削除を畳み、離れていれば新しい単位（ADR 0028）。
void verify_history_absorbing()
{
    const Edit typed{Offset{5}, "", "ab", Offset{5}};
    expect(absorbed_edit(typed, Edit{Offset{7}, "", "c", Offset{7}}) ==
               Edit{Offset{5}, "", "abc", Offset{5}},
           "an insert right after the inserted text grows it");
    expect(absorbed_edit(typed, Edit{Offset{6}, "b", "", Offset{6}}) ==
               Edit{Offset{5}, "", "a", Offset{5}},
           "a backspace over the inserted text shrinks it");
    expect(absorbed_edit(Edit{Offset{5}, "", "", Offset{5}}, Edit{Offset{4}, "x", "", Offset{4}}) ==
               Edit{Offset{4}, "x", "", Offset{5}},
           "a backspace before the insert moves the head of the unit back");
    expect(absorbed_edit(typed, Edit{Offset{3}, "xyab", "Z", Offset{3}}) ==
               Edit{Offset{3}, "xy", "Z", Offset{5}},
           "a replacement from before the insert into its text moves the head back (#1093)");
    expect(absorbed_edit(typed, Edit{Offset{4}, "ya", "Z", Offset{4}}) ==
               Edit{Offset{4}, "y", "Zb", Offset{5}},
           "the untouched tail of the inserted text stays after the replacement");
    expect(absorbed_edit(typed, Edit{Offset{3}, "xy", "Z", Offset{3}}) ==
               Edit{Offset{3}, "xy", "Zab", Offset{5}},
           "a replacement that ends at the head of the insert keeps all of its text (#1107)");
    expect(absorbed_edit(Edit{Offset{5}, "q", "ab", Offset{5}},
                         Edit{Offset{3}, "xyab", "Z", Offset{3}}) ==
               Edit{Offset{3}, "xyq", "Z", Offset{5}},
           "what the unit replaced stays after the text the replacement took from before it");
    expect(absorbed_edit(Edit{Offset{5}, "q", "ab", Offset{5}},
                         Edit{Offset{7}, "rs", "", Offset{7}}) ==
               Edit{Offset{5}, "qrs", "ab", Offset{5}},
           "a deletion from the end of the inserted text forward joins what the unit replaced "
           "(#1325)");
    expect(absorbed_edit(typed, Edit{Offset{7}, "c", "Z", Offset{7}}) ==
               Edit{Offset{5}, "c", "abZ", Offset{5}},
           "a replacement from the end of the inserted text forward appends to the unit");
    expect(!absorbed(typed, Edit{Offset{8}, "c", "", Offset{8}}).has_value(),
           "a deletion that starts after the end of the inserted text does not join");
    expect(!absorbed(typed, Edit{Offset{2}, "x", "Z", Offset{2}}).has_value(),
           "a replacement that ends before the head of the insert does not join");
    expect(!absorbed(typed, Edit{Offset{4}, "yabq", "Z", Offset{4}}).has_value(),
           "a replacement past the end of the inserted text does not join");
    expect(!absorbed(typed, Edit{Offset{9}, "", "c", Offset{9}}).has_value(),
           "an insert somewhere else does not join");
    expect(!absorbed(typed, Edit{Offset{0}, "x", "", Offset{0}}).has_value(),
           "a deletion somewhere else does not join");
    const auto history = EditHistory::empty()
                             .pushed(Edit{Offset{0}, "", "a", Offset{0}}, EditBoundary::absorb)
                             .pushed(Edit{Offset{0}, "a", "", Offset{0}}, EditBoundary::absorb)
                             .pushed(Edit{Offset{0}, "", "b", Offset{0}}, EditBoundary::absorb);
    expect(history.size() == 1, "the three edits of one insert are one undo unit");
    expect(history.undo().value() == Edit{Offset{0}, "", "b", Offset{0}},
           "and the unit is what is left");
    expect(history.pushed(Edit{Offset{9}, "", "z", Offset{9}}, EditBoundary::absorb).size() == 2,
           "an edit that does not touch the unit opens a new one");
    expect(history.pushed(Edit{Offset{1}, "", "z", Offset{1}}, EditBoundary::separate).size() == 2,
           "a separate boundary never joins");
    expect(EditHistory::empty().pushed(typed, EditBoundary::absorb).size() == 1,
           "the first edit of a unit has nothing to be absorbed into");
}

// ---------------------------------------------------------------- 既存の表示値

void verify_palette()
{
    const auto light = palette_for(Appearance::light);
    const auto dark = palette_for(Appearance::dark);
    expect(light.background == RgbColor{0xF4, 0xF5, 0xF7}, "light background");
    expect(light.text == RgbColor{0x1B, 0x1F, 0x24}, "light text");
    expect(dark.background == RgbColor{0x19, 0x15, 0x1B}, "dark background is alloy-core");
    expect(dark.text == RgbColor{0xF3, 0xE9, 0xDC}, "dark text is the pale cream");
    expect(!(light.background == dark.background), "the two appearances differ");
    expect(light.accent == RgbColor{0xE9, 0x54, 0x20}, "the light accent is the Ubuntu orange");
    expect(dark.accent == RgbColor{0xE4, 0xAF, 0x55}, "the dark accent is the alloy-core amber");
}

namespace
{
void verify_buffer_segments()
{
    const auto empty = TextBuffer::empty();
    expect(empty.segments().empty(), "empty text has no borrowed segments");
    const auto original = buffer_of("a\r\n日本\nz");
    const auto inserted = original.insert(Offset{3}, "X");
    const auto parts = inserted.segments();
    expect(parts.size() == 3 && parts.at(0) == "a\r\n" && parts.at(1) == "X" &&
               parts.at(2) == "日本\nz",
           "segments preserve original/add order, mixed newlines and UTF-8");
    expect(parts.at(0).data() == original.segments().at(0).data(),
           "original segments borrow the same storage rather than copy bytes");
    const auto erased = inserted.erase(Offset{1}, Offset{3});
    expect(erased.segments().at(0) == "a" && parts.at(0) == "a\r\n",
           "clipping a later version does not alter an earlier borrowed range");
    const auto first = empty.insert(Offset{0}, "a");
    const auto borrowed = first.segments();
    const auto second = first.insert(Offset{1}, "b");
    const auto branch = first.insert(Offset{1}, "c");
    expect(borrowed.at(0) == "a" && second.segments().at(0) == "ab" && branch.text() == "ac",
           "append and diverging edits keep a live snapshot's borrowed prefix");
    expect(borrowed.at(0).data() == second.segments().at(0).data(),
           "append within an add chunk does not relocate the borrowed prefix");
}
} // namespace

// 開く本文・改行索引と add の追記だけの対象指定（ADR 0080）。既存の試験を共有する。
void verify_text_buffer_read_contracts()
{
    verify_buffer_creation();
    verify_buffer_insertion();
    verify_buffer_erasure();
    verify_buffer_lines();
    verify_buffer_crlf_split();
    verify_buffer_positions();
    verify_buffer_round_trip();
    verify_buffer_scale();
    verify_buffer_add_branches();
    verify_buffer_chunk_growth();
    verify_buffer_oversized_and_restored();
    verify_buffer_shared_index_edits();
    verify_buffer_chunk_line_numbers();
    verify_buffer_index_branches();
    verify_encoding_labels();
    verify_encoding_detection();
    verify_line_ending_detection();
    verify_line_ending_model();
}

// 同じ本文範囲の契約を対象指定と既定実行へつなぐ（Issue #338）。
void verify_buffer_scope()
{
    verify_buffer_segments();
    verify_buffer_creation();
    verify_buffer_insertion();
    verify_buffer_erasure();
    verify_buffer_replacement_bounds();
    verify_buffer_lines();
    verify_buffer_crlf_split();
    verify_buffer_positions();
    verify_buffer_round_trip();
    verify_buffer_scale();
    verify_buffer_add_branches();
    verify_buffer_chunk_growth();
    verify_buffer_oversized_and_restored();
    verify_buffer_shared_index_edits();
    verify_buffer_chunk_line_numbers();
    verify_buffer_index_branches();
    verify_line_ending_detection();
    verify_line_ending_model();
    verify_buffer_range_bounds();
    verify_buffer_range_pieces();
    verify_buffer_range_positions();
    verify_buffer_offset_pieces();
    verify_buffer_offset_lines();
    verify_buffer_offset_leading_continuation();
}

// 本文まわり（Utf8・TextBuffer・キャレット・履歴・スクロール）をまとめて回す。
void verify_caret_movement_contracts()
{
    verify_caret_characters();
    verify_caret_lines();
    verify_caret_words();
}

void verify_utf16_conversions()
{
    verify_utf16_encoding();
    verify_utf16_rejects();
    verify_utf16_round_trip();
}

// 履歴の同じ契約を selector と既定実行から呼ぶ（ADR 0085）。
void verify_edit_history_scope()
{
    verify_history_coalescing();
    verify_history_revision();
    verify_history_absorbing();
    verify_history_travel();
    verify_history_input_ownership();
    verify_history_coalesced_branches();
    verify_history_absorbed_branches();
    verify_history_empty_entries();
}

// UTF 検証とその直接の境界だけを選ぶ。既定実行も同じ関数を呼ぶ（ADR 0086）。
void verify_utf8_scope()
{
    verify_display_text_accepts_multibyte();
    verify_display_text_lengths();
    verify_display_text_rejects();
    verify_utf8_validation();
    verify_utf8_stream_contracts();
    verify_utf8_ascii_tails();
    verify_utf8_ascii_to_multibyte();
    verify_utf8_ascii_to_invalid();
    verify_utf8_counting();
    verify_utf8_walking();
    verify_utf16_scope();
}

// 既存の経路と題名の契約を直接選ぶ。既定の呼出しは変えない（Issue #386）。
void verify_file_path_scope()
{
    verify_file_path();
    verify_tab_titles();
}

void verify_body_layout_scope()
{
    verify_body_layout();
    verify_gutter_width_scope();
}

void verify_text_and_caret()
{
    verify_utf8_scope();
    verify_buffer_scope();
    verify_offset_types();
    verify_selection();
    verify_line_endings();
    verify_caret_characters();
    verify_caret_lines();
    verify_caret_words();
    verify_edit_history_scope();
    verify_vim_recorded_keys_scope();
    verify_encoding_labels();
    verify_encoding_detection();
    verify_file_path();
    verify_tab_titles();
    verify_save_state_of_document();
    verify_scroll_bounds();
    verify_vim_scroll_follow_thresholds();
    verify_body_layout_scope();
}

// 既存のstatus契約を対象実行へつなぐ。既定実行はverify_lookが呼ぶ（Issue #382）。
void verify_status_items_scope()
{
    verify_status_items();
    verify_status_position_boundaries();
    verify_diagnostic_status_items();
    verify_status_after_mode();
}

void verify_theme_scope()
{
    verify_color_equality();
    verify_rgba_equality();
    verify_dark_palette_tokens();
    verify_default_dark_palette_tokens();
    verify_light_palette_tokens();
    verify_tab_hover_tokens();
    verify_theme_contrast();
    verify_on_accent_contrast();
    verify_theme_appearance_matches_background();
    verify_added_syntax_contrast();
    verify_theme_tokens_filled();
    verify_theme_names();
    verify_theme_name_spellings();
    verify_theme_derivation();
}

void verify_look()
{
    verify_theme_scope();
    verify_edit_mode();
    verify_milestone();
    verify_status_items();
    verify_status_position_boundaries();
    verify_diagnostic_status_items();
    verify_device_pixels();
    verify_rect_geometry();
    verify_title_bar_rectangles();
    verify_title_bar_scaling();
    verify_title_bar_tab_counts();
    verify_title_bar_hits();
    verify_title_bar_tab_widths();
    verify_title_bar_overflow_scaling();
    verify_title_bar_scroll_clamp();
    verify_title_bar_scroll_into_view();
    verify_title_bar_wheel();
    verify_title_bar_close_buttons();
    verify_title_bar_targets();
    verify_status_bar_rectangles();
    verify_status_bar_scaling();
    verify_status_bar_fitted();
    verify_status_after_mode();
    verify_status_bar_hits();
}
} // namespace nenenib::tests
