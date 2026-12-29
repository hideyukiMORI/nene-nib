"""The probe's literal copy of the Ex candidates follows the product tables (#1182).

tests/performance/ExCompletionProbe.cpp keeps its own literal list of the fixed Ex candidates, and
nine probe workloads (ex-completion-* / completion-prefix-* / palette-choice-*) compare the product
against it. eng/probe-smoke.ps1 runs only under eng/check.ps1 -Full, so a candidate added to the
product table silently broke those workloads (#1182). This check reads the product tables and the
probe's list as text and fails at once when they differ, so the PR that changes a candidate table
also rewrites the probe's list.
"""

from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
EX_RESULT = ROOT / "src/core/ExResult.cpp"
EX_RESULT_HEADER = ROOT / "src/core/ExResult.hpp"
EX_MAP = ROOT / "src/core/ExMapCommand.cpp"
# The font value commands (`set fontsize=` `set guifont=`) are named in their own header (#1731).
FONT_VALUE_CANDIDATES = ROOT / "src/core/FontValueCandidates.hpp"
FEATURE_COSTS = ROOT / "src/core/FeatureCosts.hpp"
PROBE = ROOT / "tests/performance/ExCompletionProbe.cpp"

STRING = re.compile(r'"([^"]*)"')

# The names of the Ex commands Nib runs, as the parsers declare them (#2221): a row
# `{"tabnext", 4, ExTabVerb::next}` of a name table, `constexpr std::string_view sort_name = "sort"`, or
# `abbreviates(name, "setlocal", …)`. Not read: a name compared in place (`name == "t"`, `k`, `>`, `<`,
# `colorscheme`) and a command parsed outside ExResult.cpp and Ex*Command.cpp.
# ExSetCommand.cpp is left out because its names are options, not commands.
COMMAND_FILES = [EX_RESULT, *sorted(path for path in (ROOT / "src/core").glob("Ex*Command.cpp")
                                    if path.name != "ExSetCommand.cpp")]
COMMAND_ROW = re.compile(r'\{"([A-Za-z]+)", \d+, (?:Ex\w+|PaletteScope)::')
COMMAND_NAME = re.compile(r'constexpr std::string_view \w+_name = "([A-Za-z]+)";')
COMMAND_LITERAL = re.compile(r'\babbreviates\(\w+, "([A-Za-z]+)"')

# Commands that run but are not offered, and why. A new command goes into a candidate table or here.
SAME_AS_LISTED = "another name of a listed command"
NEEDS_ARGUMENT = "always fails without an argument, and picking a candidate runs it"
WORKS_ON_TEXT = "changes the body; the palette never does that (ADR 0023 decision 10)"
TAKES_AN_ADDRESS = "leaves the body as it is, but works on a line or byte that picking cannot give"
NOT_OFFERED = {
    "tabNext": SAME_AS_LISTED,
    "tabrewind": SAME_AS_LISTED,
    "bNext": SAME_AS_LISTED,
    "brewind": SAME_AS_LISTED,
    "display": SAME_AS_LISTED,
    "delmarks": NEEDS_ARGUMENT,
    "global": NEEDS_ARGUMENT,
    "vglobal": NEEDS_ARGUMENT,
    "move": NEEDS_ARGUMENT,
    "copy": NEEDS_ARGUMENT,
    "mark": NEEDS_ARGUMENT,
    "read": NEEDS_ARGUMENT,
    "setlocal": NEEDS_ARGUMENT,
    "setglobal": NEEDS_ARGUMENT,
    "substitute": WORKS_ON_TEXT,
    "delete": WORKS_ON_TEXT,
    "yank": TAKES_AN_ADDRESS,
    "join": WORKS_ON_TEXT,
    "put": WORKS_ON_TEXT,
    "retab": WORKS_ON_TEXT,
    "goto": TAKES_AN_ADDRESS,
    "center": WORKS_ON_TEXT,
    "left": WORKS_ON_TEXT,
    "right": WORKS_ON_TEXT,
    "sort": WORKS_ON_TEXT,
}


def read(path):
    return path.read_text(encoding="utf-8")


def block(text, opening):
    """Return the text between the brace that ends `opening` and its matching close."""
    start = text.index(opening) + len(opening)
    depth = 1
    for index in range(start, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[start:index]
    raise AssertionError(f"unclosed block after {opening!r}")


def named_strings(*texts):
    names = {}
    for text in texts:
        for match in re.finditer(r'constexpr std::string_view (\w+) = "([^"]*)";', text):
            names[match.group(1)] = match.group(2)
    return names


def items(body, names):
    """Split a flat initializer list of string literals and named string constants."""
    values = []
    for item in (part.strip() for part in body.split(",")):
        if not item:
            continue
        literal = STRING.fullmatch(item)
        if literal is not None:
            values.append(literal.group(1))
        elif item in names:
            values.append(names[item])
        else:
            raise AssertionError(f"unrecognised candidate item {item!r}")
    return values


def rows(body):
    return [row.group(1) for row in re.finditer(r"\{([^{}]*)\}", body)]


def palette_candidates(text):
    return [STRING.search(row).group(1) for row in rows(block(text, "palette_names{{"))]


def document_candidates(text):
    candidates = []
    for row in rows(block(text, "document_names{{")):
        fields = [field.strip() for field in row.split(",")]
        name = STRING.fullmatch(fields[0]).group(1)
        candidates.append(name)
        # append_document_candidates: `!` only when the forced verb differs from the plain one.
        if fields[3] != "std::nullopt" and fields[3] != fields[2]:
            candidates.append(name + "!")
    return candidates


def listed_feature_candidates():
    """append_listed_feature_candidates: `set <name>` and `set no<name>` of every listed row of
    feature_costs, in the table's order (ADR 0193 decision 3)."""
    candidates = []
    for row in rows(block(read(FEATURE_COSTS), "feature_costs{{")):
        if "FeatureStorage::listed" in row:
            name = STRING.search(row).group(1)
            candidates += [f"set {name}", f"set no{name}"]
    return candidates


def command_candidates(text):
    """The rows of command_name_candidates: those before the list commands, and the rest."""
    split = {"true": [], "false": []}
    for row in rows(block(text, "command_name_candidates{{")):
        name, before_lists = (field.strip() for field in row.split(","))
        split[before_lists].append(STRING.fullmatch(name).group(1))
    return split["true"], split["false"]


def product_candidates():
    result = read(EX_RESULT)
    names = named_strings(result, read(EX_RESULT_HEADER), read(FONT_VALUE_CANDIDATES))
    fixed = items(block(result, "fixed_candidates{"), names)
    mapped = items(block(read(EX_MAP), "candidates{"), {})
    before, after = command_candidates(result)
    return (fixed + listed_feature_candidates() + before + palette_candidates(result) + mapped +
            after + document_candidates(result))


def command_names(text):
    return {name for shape in (COMMAND_ROW, COMMAND_NAME, COMMAND_LITERAL)
            for name in shape.findall(text)}


def probe_candidates():
    # clang-format may break the line after `=`, so the name and the initializer are found separately.
    text = read(PROBE)
    declared = text[text.index("fixed_candidates ="):]
    return items(block(declared, "std::to_array<std::string_view>({"), {})


def function_body(text, signature):
    """Return the body of the function whose declaration starts with `signature` (brace matched)."""
    start = text.index(signature)
    opening = text.index("{", start)
    return block(text[opening:], "{")


class ProbeCandidateTests(unittest.TestCase):
    maxDiff = None

    def test_matching_candidates_keeps_the_order_the_probe_copies(self):
        body = function_body(read(EX_RESULT), "matching_candidates(const ThemeCatalog &themes,")
        marks = ["fixed_candidates)", "append_listed_feature_candidates(",
                 "append_command_names(candidates, prefix, typed, true)", "palette_names)",
                 "map_command_candidates())", "append_command_names(candidates, prefix, typed, false)",
                 "append_document_candidates(", "append_theme_candidates("]
        positions = [body.find(mark) for mark in marks]
        self.assertNotIn(-1, positions, "matching_candidates no longer reads one of the tables")
        self.assertEqual(positions, sorted(positions),
                         "matching_candidates changed the order of the candidate tables; "
                         "rewrite tests/performance/ExCompletionProbe.cpp to the same order")
        # A sixth source added between the marks would pass the order check above, so the places
        # that add candidates are counted too: 3 loops over the fixed / palette / map tables and
        # 5 appends (listed features, command names twice, documents, themes). A change here means
        # the probe's copy needs a look.
        added = len(re.findall(r"candidates\.(?:emplace_back|push_back)\(", body))
        appended = len(re.findall(r"\bappend_\w+\(", body))
        self.assertEqual((added, appended), (3, 5),
                         "matching_candidates gained or lost a candidate source; rewrite "
                         "fixed_candidates in tests/performance/ExCompletionProbe.cpp and this "
                         "test to the new sources (#1182)")

    def test_probe_copy_equals_the_product_tables(self):
        product = product_candidates()
        probe = probe_candidates()
        self.assertGreater(len(product), 40)
        missing = [name for name in product if name not in probe]
        extra = [name for name in probe if name not in product]
        first = next((index for index, (left, right) in enumerate(zip(probe, product))
                      if left != right), min(len(probe), len(product)))
        self.assertEqual(probe, product,
                         "the Ex candidate tables changed; rewrite fixed_candidates in "
                         "tests/performance/ExCompletionProbe.cpp to the same list (#1182). "
                         f"missing from the probe: {missing}; not in the product: {extra}; "
                         f"first difference at index {first}")

    def test_every_command_name_is_offered_or_has_a_reason(self):
        found = {path.name: command_names(read(path)) for path in COMMAND_FILES}
        # A file whose names are declared in another shape would be skipped silently.
        self.assertEqual([], [name for name, names in found.items() if not names],
                         "no command name was read from these files; teach COMMAND_ROW or "
                         "COMMAND_NAME their shape (#2221)")
        names = set().union(*found.values())
        # After `set` come option names, not commands.
        offered = {word for candidate in product_candidates()
                   for word in (["set"] if candidate.startswith("set ")
                                else re.findall(r"[A-Za-z]+", candidate))}
        self.assertEqual([], sorted(names - offered - set(NOT_OFFERED)),
                         "these Ex commands run but are not candidates; add them to "
                         "command_name_candidates in src/core/ExResult.cpp, or to NOT_OFFERED with "
                         "the reason (#2221)")
        self.assertEqual([], sorted(set(NOT_OFFERED) - (names - offered)),
                         "NOT_OFFERED names a command that is gone or is offered now (#2221)")


if __name__ == "__main__":
    unittest.main()
