"""Repository conformance checks for NeNe Nib; Python standard library only (Issue #1)."""

from __future__ import annotations

import argparse
import ast
import datetime
import hashlib
import importlib.util
import itertools
import json
import re
import subprocess
from dataclasses import dataclass
from pathlib import Path

RULE_ID = r"(?:ARC|CPP|QLT|CNF|GIT)-\d{3}"

# 整形の正本は生成器の 1 か所だけ（ARC-001）。検査は形を書き写さずにその関数を呼ぶ（CNF-011）。
_ORACLE = importlib.util.spec_from_file_location("vim_oracle",
                                                 Path(__file__).resolve().parent / "vim-oracle.py")
vim_oracle = importlib.util.module_from_spec(_ORACLE)
_ORACLE.loader.exec_module(vim_oracle)
_CASE_MAPPING = importlib.util.spec_from_file_location("case_mapping",
                                                       Path(__file__).resolve().parent / "case-mapping.py")
case_mapping = importlib.util.module_from_spec(_CASE_MAPPING)
_CASE_MAPPING.loader.exec_module(case_mapping)
_MARKDOWN_ENTITIES = importlib.util.spec_from_file_location(
    "markdown_entities", Path(__file__).resolve().parent / "markdown-entities.py")
markdown_entities = importlib.util.module_from_spec(_MARKDOWN_ENTITIES)
_MARKDOWN_ENTITIES.loader.exec_module(markdown_entities)
_HEADING_SLUG_TABLE = importlib.util.spec_from_file_location(
    "heading_slug_table", Path(__file__).resolve().parent / "heading-slug-table.py")
heading_slug_table = importlib.util.module_from_spec(_HEADING_SLUG_TABLE)
_HEADING_SLUG_TABLE.loader.exec_module(heading_slug_table)
_VIM_OPTIONS = importlib.util.spec_from_file_location(
    "vim_options", Path(__file__).resolve().parent / "vim-options.py")
vim_options = importlib.util.module_from_spec(_VIM_OPTIONS)
_VIM_OPTIONS.loader.exec_module(vim_options)


@dataclass(frozen=True)
class Finding:
    rule: str
    path: str
    detail: str

    def __str__(self) -> str:
        return f"{self.rule}: {self.path}: {self.detail}"


def inventory(root: Path) -> list[Path]:
    result = subprocess.run(
        ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard"],
        cwd=root, check=True, capture_output=True,
    )
    return sorted({Path(p) for p in result.stdout.decode("utf-8").split("\0") if p and (root / p).is_file()})


def cpp_code(text: str) -> str:
    # Preserve newlines while masking comments, quoted strings, and raw strings.
    pattern = r'R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\(.*?\)(?P=delimiter)"|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\''
    return re.sub(pattern, lambda m: re.sub(r"[^\n]", " ", m.group()), text, flags=re.S)


def primary_types(code: str) -> list[str]:
    """Names of class/struct/enum definitions that sit directly in a namespace (not nested)."""
    declarations = []
    scopes = []
    token = r"\bnamespace(?:\s+[A-Za-z_]\w*(?:::\w+)*)?\s*\{|\b(?:enum\s+class|enum\s+struct|class|struct|enum)\s+(\w+)\s*(?:final\s*)?(?::[^;{}]+)?\{|[{}]"
    for match in re.finditer(token, code):
        text = match[0]
        if text.startswith("namespace"):
            scopes.append("namespace")
        elif match[1]:
            if all(scope == "namespace" for scope in scopes):
                declarations.append(match[1])
            scopes.append("type")
        elif text == "{":
            scopes.append("other")
        elif scopes:
            scopes.pop()
    return declarations


def generic_name(name: str, suffixes: list[str]) -> bool:
    """CNF-001 folds snake_case and CamelCase to the same generic suffix."""
    folded = name.lower().replace("_", "")
    return any(folded.endswith(suffix) for suffix in suffixes)


def includes_of(text: str) -> list[str]:
    return re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', text, re.M)


def concurrency_and_simd(path: str, text: str, rules: dict) -> list[Finding]:
    """CNF-009: threads live only in the worker adapter; SIMD lives only in the SIMD module;
    the md4c declarations are read only by the one core file that maps them (ADR 0151 decision 5).

    tests/ is deliberately out of scope: that is where intentional violations are written.
    """
    if not path.startswith("src/"):
        return []
    findings = []
    for include in includes_of(text):
        name = Path(include).name
        if name in rules["concurrencyHeaders"] and not path.startswith(rules["concurrencyAllowedPath"]):
            findings.append(Finding("CPP-013", path, f"concurrency header {include} outside {rules['concurrencyAllowedPath']}"))
        if name in rules["simdHeaders"] and not path.startswith(rules["simdModulePath"]):
            findings.append(Finding("CPP-018", path, f"SIMD header {include} outside {rules['simdModulePath']}"))
        if name == rules["markdownParserHeader"] and path != rules["markdownParserAllowedPath"]:
            findings.append(Finding("ARC-002", path, f"parser header {include} outside {rules['markdownParserAllowedPath']}"))
    return findings


def audio_callback_checks(path: str, code: str, rules: dict) -> list[Finding]:
    """CNF-017: src/ registers no XAudio2 callback, so no Nib code runs on the audio thread (ADR 0211).

    The engine's thread lives inside an OS component, where eng/symbols.py cannot see it.
    """
    if not path.startswith("src/"):
        return []
    named = set(re.findall(r"\b[A-Za-z_]\w*\b", code)).intersection(rules["audioCallbackNames"])
    return [Finding("CNF-017", path, "audio callback: " + ", ".join(sorted(named)))] if named else []


SDK_ABI_MARK = re.compile(r"// SDK-ABI: ([A-Za-z_]\w*)::([A-Za-z_]\w*)")
SDK_ABI_SUPPRESSION = "// NOLINTNEXTLINE(readability-function-size)"
SDK_ABI_PATHS = ("src/ui/win32/", "src/adapters/win32/", "tests/ui/")
SDK_ABI_BODY_LINES = 6


def sdk_abi_signatures(root: Path) -> frozenset[str]:
    """The one table of COM methods and callbacks whose parameter count the Windows SDK fixes (CPP-019)."""
    table = json.loads((root / "eng/sdk-abi-signatures.json").read_text(encoding="utf-8"))
    return frozenset(f"{row['interface']}::{row['method']}" for row in table["signatures"])


def body_line_count(code_lines: list[str], start: int) -> int | None:
    """Lines strictly between the definition's `{` and its matching `}`, counted by braces.

    `start` is the 0-based line where the definition begins. None when a `;` ends it first
    (a declaration) or the braces never close.
    """
    depth, opened = 0, None
    for number in range(start, len(code_lines)):
        for character in code_lines[number]:
            if opened is None and character == ";":
                return None
            if character == "{":
                depth += 1
                opened = number if opened is None else opened
            elif character == "}" and opened is not None:
                depth -= 1
                if depth == 0:
                    return max(number - opened - 1, 0)
    return None


def sdk_abi_mark_problem(path: str, lines: list[str], code_lines: list[str], index: int,
                         signatures: frozenset[str]) -> str | None:
    """CNF-012: what is wrong with the `// SDK-ABI:` mark on 0-based line `index`, if anything."""
    mark = SDK_ABI_MARK.fullmatch(lines[index])
    if not mark:
        return "the mark must be exactly `// SDK-ABI: <Interface>::<Method>`"
    if not path.startswith(SDK_ABI_PATHS):
        return "the mark is allowed only under " + " or ".join(SDK_ABI_PATHS)
    if f"{mark[1]}::{mark[2]}" not in signatures:
        return f"{mark[1]}::{mark[2]} is not in eng/sdk-abi-signatures.json"
    if index + 1 >= len(lines) or lines[index + 1] != SDK_ABI_SUPPRESSION:
        return f"the next line must be exactly `{SDK_ABI_SUPPRESSION}`"
    start = index + 2
    definition = re.search(r"\b[A-Za-z_]\w*::([A-Za-z_]\w*)\s*\(", code_lines[start]) if start < len(code_lines) else None
    if not definition or definition[1] != mark[2]:
        return f"the definition that follows must be `<Class>::{mark[2]}(`"
    body = body_line_count(code_lines, start)
    if body is None:
        return f"{mark[2]} has no definition body"
    if body > SDK_ABI_BODY_LINES:
        return f"{mark[2]} body has {body} lines; at most {SDK_ABI_BODY_LINES}"
    return None


def sdk_abi_checks(path: str, text: str, signatures: frozenset[str]) -> tuple[list[Finding], set[int]]:
    """CNF-012 findings, and the 1-based NOLINTNEXTLINE lines a valid mark covers instead of a waiver."""
    lines = text.splitlines()
    code_lines = cpp_code(text).splitlines()
    findings, covered = [], set()
    for index, line in enumerate(lines):
        if "SDK-ABI:" not in line:
            continue
        problem = sdk_abi_mark_problem(path, lines, code_lines, index, signatures)
        if problem:
            findings.append(Finding("CNF-012", path, f"line {index + 1}: {problem}"))
        else:
            covered.add(index + 2)
    return findings, covered


def source_checks(path: str, text: str, rules: dict, waivers: dict,
                  signatures: frozenset[str] = frozenset()) -> list[Finding]:
    findings = []
    code = cpp_code(text.replace("\\\n", ""))
    production = path.startswith("src/")
    if production:
        for part in Path(path).parts:
            if part.lower() in rules["moduleNames"]:
                findings.append(Finding("CNF-001", path, f"forbidden module name {part}"))
        declarations = re.findall(r"\b(?:enum\s+class|enum\s+struct|class|struct|enum|using)\s+([A-Za-z_]\w*)", code)
        for name in declarations:
            if generic_name(name, rules["typeSuffixes"]):
                findings.append(Finding("CNF-001", path, f"forbidden type name {name}"))
        definitions = primary_types(code)
        if len(definitions) > 1:
            findings.append(Finding("CNF-002", path, "multiple type definitions; review primary/nested declarations"))
        if definitions and definitions[0] != Path(path).stem:
            findings.append(Finding("CNF-002", path, f"filename does not match {definitions[0]}"))
    if not path.startswith("src/adapters/win32/"):
        identifiers = set(re.findall(r"\b[A-Za-z_]\w*\b", code))
        banned = identifiers.intersection(rules["nondeterministicNames"])
        if banned:
            findings.append(Finding("ARC-007", path, "forbidden input API: " + ", ".join(sorted(banned))))
    if path.startswith(("src/core/", "src/application/")):
        for include in includes_of(text):
            if Path(include).name in rules["platformHeaders"]:
                findings.append(Finding("ARC-003", path, f"platform header {include}"))
    findings.extend(concurrency_and_simd(path, text, rules))
    findings.extend(audio_callback_checks(path, code, rules))
    findings.extend(ui_text_literal_checks(path, text, rules))
    sdk_findings, sdk_covered = sdk_abi_checks(path, text, signatures)
    findings.extend(sdk_findings)
    raw_lines = text.splitlines()
    code_lines = cpp_code(text).splitlines()
    for number, line in enumerate(raw_lines, 1):
        code_line = code_lines[number - 1] if number <= len(code_lines) else ""
        comment = line[line.index("//"):] if "//" in line else ""
        if re.search(rules["suppressionPragmaPattern"], code_line) or re.search(rules["broadSuppressionPattern"], comment):
            findings.append(Finding("CNF-003", path, f"line {number}: broad suppression is forbidden"))
        if rules["lineSuppressionToken"] in comment and number not in sdk_covered:
            previous = raw_lines[number - 2] if number > 1 else ""
            match = re.fullmatch(r"\s*// Waiver: (WVR-\d{4})\s*", previous)
            waiver = waivers.get(match[1]) if match else None
            if not waiver or not re.search(rules["lineSuppressionPattern"], line) or waiver["scope"].split("#")[0] != path:
                findings.append(Finding("CNF-003", path, f"line {number}: missing valid, scoped waiver"))
    return findings


def waiver_checks(root: Path, paths: list[Path], today: datetime.date) -> tuple[list[Finding], dict]:
    findings, valid = [], {}
    index = root / "docs/waivers/README.md"
    index_text = index.read_text(encoding="utf-8") if index.exists() else ""
    seen = set()
    for path in paths:
        name = path.as_posix()
        if not name.startswith("docs/waivers/") or path.name in {"README.md", "0000-template.md"}:
            continue
        match = re.fullmatch(r"(WVR-\d{4})-[a-z0-9]+(?:-[a-z0-9]+)*\.md", path.name)
        if not match:
            findings.append(Finding("CNF-004", name, "invalid waiver filename"))
            continue
        identifier = match[1]
        initial_errors = len(findings)
        text = (root / path).read_text(encoding="utf-8")
        fields = dict(re.findall(r"^- (\w+):\s*(.+)$", text, re.M))
        required = {"Status", "Rule", "Issue", "Owner", "Created", "Expires", "Scope"}
        if not required.issubset(fields) or identifier in seen:
            findings.append(Finding("CNF-004", name, "missing fields or duplicate waiver ID"))
            continue
        seen.add(identifier)
        if fields["Status"] not in {"proposed", "active", "expired", "removed"}:
            findings.append(Finding("CNF-004", name, "unknown status"))
        if not re.fullmatch(r"#[1-9]\d*", fields["Issue"]) or not re.fullmatch(r"`?" + RULE_ID + r"`?", fields["Rule"]):
            findings.append(Finding("CNF-004", name, "invalid Issue or Rule"))
        scope = fields["Scope"].strip("`")
        scope_path = scope.split("#")[0]
        if "#" not in scope or any(c in scope for c in "*?\\") or ".." in Path(scope_path).parts or Path(scope_path).is_absolute() or not (root / scope_path).is_file():
            findings.append(Finding("CNF-004", name, "scope must name an existing repository file and declaration"))
        try:
            created = datetime.date.fromisoformat(fields["Created"])
            expires = datetime.date.fromisoformat(fields["Expires"])
            if expires < created or created > today:
                raise ValueError("expiry precedes creation")
        except ValueError:
            findings.append(Finding("CNF-004", name, "invalid date interval"))
            continue
        if fields["Status"] == "active":
            if expires < today:
                findings.append(Finding("CNF-004", name, "expired active waiver"))
            elif identifier not in index_text or path.name not in index_text:
                findings.append(Finding("CNF-004", name, "active waiver missing from index"))
            elif len(findings) == initial_errors:
                valid[identifier] = {"scope": scope, "rule": fields["Rule"].strip("`")}
    for identifier in set(re.findall(r"\bWVR-\d{4}\b", index_text)):
        if identifier not in valid:
            findings.append(Finding("CNF-004", "docs/waivers/README.md", f"index contains non-active waiver {identifier}"))
    return findings, valid


def document_checks(root: Path, paths: list[Path], rules: dict) -> list[Finding]:
    findings, definitions, statuses = [], {}, {}
    for filename in rules["normativeFiles"]:
        path = root / filename
        if not path.is_file():
            findings.append(Finding("CNF-006", filename, "missing normative document"))
            continue
        text = path.read_text(encoding="utf-8")
        for match in re.finditer(r"^### (" + RULE_ID + r")\b(.*?)(?=^### |\Z)", text, re.M | re.S):
            identifier = match[1]
            if identifier in definitions:
                findings.append(Finding("CNF-006", filename, f"duplicate definition {identifier}"))
            definitions[identifier] = filename
            status = re.search(r"機械強制:\s*\*\*(active|planned|不能|不採用)\*\*", match[2])
            if not status:
                findings.append(Finding("CNF-006", filename, f"missing enforcement state {identifier}"))
            else:
                statuses[identifier] = status[1]
    gate_path = root / "docs/QUALITY_GATES.md"
    gate = gate_path.read_text(encoding="utf-8") if gate_path.exists() else ""
    matrix_part = gate.split("## 3. 強制マトリクス", 1)[-1].split("## 4.", 1)[0]
    rows = re.findall(r"^\| (" + RULE_ID + r") \| (active|planned|不能|不採用) \|", matrix_part, re.M)
    matrix = dict(rows)
    if len(matrix) != len(rows):
        findings.append(Finding("CNF-006", "docs/QUALITY_GATES.md", "duplicate matrix row"))
    for identifier in definitions.keys() | matrix.keys():
        if identifier not in definitions or identifier not in matrix or statuses.get(identifier) != matrix.get(identifier):
            findings.append(Finding("CNF-006", "docs/QUALITY_GATES.md", f"definition/matrix mismatch {identifier}"))
    proof_file = root / "docs/quality/gate-proofs.md"
    proofs = proof_file.read_text(encoding="utf-8") if proof_file.exists() else ""
    for identifier, status in matrix.items():
        if status == "active" and not re.search(r"^\| " + identifier + r" \|", proofs, re.M):
            findings.append(Finding("CNF-006", "docs/quality/gate-proofs.md", f"missing active proof row {identifier}"))
    for path in paths:
        if path.suffix != ".md":
            continue
        text = (root / path).read_text(encoding="utf-8")
        name = path.as_posix()
        if re.search(r"\{\{.*?\}\}", text):
            findings.append(Finding("CNF-006", name, "unresolved template placeholder"))
        for identifier in set(re.findall(r"\b" + RULE_ID + r"\b", text)):
            if identifier not in definitions:
                findings.append(Finding("CNF-006", name, f"undefined rule {identifier}"))
        for link in re.findall(r"\]\(([^)]+)\)", text):
            if re.match(r"[a-z]+:|#", link, re.I):
                continue
            target = link.split("#")[0]
            if target and not (root / path.parent / target).exists():
                findings.append(Finding("CNF-006", name, f"broken relative link {target}"))
    return findings


def configuration_checks(root: Path, paths: list[Path], rules: dict) -> list[Finding]:
    findings = []
    binding_file = root / "eng/config-bindings.json"
    bindings = json.loads(binding_file.read_text(encoding="utf-8"))
    for filename, consumers in bindings.items():
        if not (root / filename).is_file():
            findings.append(Finding("CNF-007", filename, "declared configuration is missing"))
        for consumer in consumers:
            consumer_path = root / consumer
            if not consumer_path.is_file() or Path(filename).name not in consumer_path.read_text(encoding="utf-8"):
                findings.append(Finding("CNF-007", filename, f"binding missing in {consumer}"))
    for path in paths:
        name = path.as_posix()
        if any(word in path.name.lower() for word in rules["forbiddenFileWords"]):
            findings.append(Finding("CNF-005", name, "forbidden configuration filename"))
        if path.name in {".clang-tidy", ".clang-format"} and name not in bindings:
            findings.append(Finding("CNF-007", name, "unregistered tool configuration"))
        if path.suffix in rules["configurationExtensions"] or path.name in {"CMakeLists.txt", ".clang-tidy"}:
            text = (root / path).read_text(encoding="utf-8")
            for pattern in rules["disabledGatePatterns"]:
                if re.search(pattern, text):
                    findings.append(Finding("CNF-005", name, "gate disabling option"))
        if path.suffix in {".cpp", ".hpp", ".h", ".ps1", ".py", ".cmake"} and not name.startswith("tests/conformance/"):
            for number, line in enumerate((root / path).read_text(encoding="utf-8").splitlines(), 1):
                if re.search(rules["taskMarkerPattern"], line) and not re.search(r"#[1-9]\d*", line):
                    findings.append(Finding("CNF-008", name, f"line {number}: task marker needs an Issue number"))
    return findings


def version_metadata_checks(root: Path) -> list[Finding]:
    """CNF-007: the manifest and VERSIONINFO come from project(... VERSION) and nowhere else."""
    findings = []
    cmake_path = root / "CMakeLists.txt"
    manifest_path = root / "src/app/NeNeNib.manifest.in"
    header_path = root / "src/app/NeNeNibVersion.h.in"
    fixed_manifest = root / "src/app/NeNeNib.manifest"
    if any(not path.is_file() for path in (cmake_path, manifest_path, header_path)):
        return [Finding("CNF-007", "CMakeLists.txt", "canonical version metadata input is missing")]
    cmake = cmake_path.read_text(encoding="utf-8")
    manifest = manifest_path.read_text(encoding="utf-8")
    header = header_path.read_text(encoding="utf-8")
    if fixed_manifest.exists():
        findings.append(Finding("CNF-007", "src/app/NeNeNib.manifest", "fixed manifest version is forbidden"))
    for template in ("src/app/NeNeNib.manifest.in", "src/app/NeNeNibVersion.h.in"):
        if f"configure_file({template}" not in cmake:
            findings.append(Finding("CNF-007", template, "version template is not configured by CMake"))
    manifest_version = "@PROJECT_VERSION_MAJOR@.@PROJECT_VERSION_MINOR@.@PROJECT_VERSION_PATCH@.0"
    if f'version="{manifest_version}"' not in manifest:
        findings.append(Finding("CNF-007", manifest_path.relative_to(root).as_posix(), "manifest version is not derived from PROJECT_VERSION"))
    required_header_values = (
        "@PROJECT_VERSION_MAJOR@, @PROJECT_VERSION_MINOR@, @PROJECT_VERSION_PATCH@, 0",
        '"@PROJECT_VERSION_MAJOR@.@PROJECT_VERSION_MINOR@.@PROJECT_VERSION_PATCH@.0\\0"',
        '"@PROJECT_VERSION@\\0"',
    )
    if any(value not in header for value in required_header_values):
        findings.append(Finding("CNF-007", header_path.relative_to(root).as_posix(), "VERSIONINFO is not derived from PROJECT_VERSION"))
    findings.extend(app_identity_checks(root, cmake))
    return findings


def app_identity_checks(root: Path, cmake: str) -> list[Finding]:
    """CNF-007: the shown version and the signature have one source each (D90, Issue #1677).

    The version reaches core only as the compile definition CMake derives from PROJECT_VERSION, and
    the rc file (which cannot read C++) states the author and year exactly as the core constants in
    src/core/AppIdentity.hpp do, so the About line, the start screen and the exe properties agree.
    """
    identity_path = root / "src/core/AppIdentity.hpp"
    rc_path = root / "src/app/NeNeNib.rc"
    if not identity_path.is_file() or not rc_path.is_file():
        return [Finding("CNF-007", "src/core/AppIdentity.hpp", "app identity or the rc file is missing")]
    findings = []
    if 'NENENIB_APP_VERSION=\\"${PROJECT_VERSION}\\"' not in cmake:
        findings.append(Finding("CNF-007", "CMakeLists.txt", "the shown version is not derived from PROJECT_VERSION"))
    identity = identity_path.read_text(encoding="utf-8")
    values = {}
    for name in ("app_author", "app_copyright_year"):
        match = re.search(rf'\b{name} = "([^"]+)";', identity)
        if not match:
            findings.append(Finding("CNF-007", "src/core/AppIdentity.hpp", f"{name} is not a plain literal"))
            continue
        values[name] = match[1]
    if len(values) < 2:
        return findings
    rc = rc_path.read_text(encoding="utf-8")
    author = values["app_author"]
    year = values["app_copyright_year"]
    expected = (
        f'VALUE "CompanyName", "{author}\\0"',
        f'VALUE "LegalCopyright", "Copyright (c) {year} {author}\\0"',
    )
    if any(value not in rc for value in expected):
        findings.append(Finding("CNF-007", "src/app/NeNeNib.rc", "CompanyName or LegalCopyright disagrees with src/core/AppIdentity.hpp"))
    return findings


def fixture_digest_checks(root: Path, rules: dict) -> list[Finding]:
    """CNF-010: the generated Vim fixtures name the tests/vim/fixtures.json they were made from.

    CI has no Vim and cannot regenerate the header, so the single line the oracle writes
    (`eng/vim-oracle.py`) is all there is to compare: the SHA-256 of the source bytes and how many
    fixtures that source holds (Issue #44). Whether the recorded expectations are what the real Vim
    answers is the oracle's job on a machine that has Vim, not this check's.
    """
    name = "tests/vim/VimFixtures.hpp"
    source = root / "tests/vim/fixtures.json"
    generated = root / name
    if not source.is_file() or not generated.is_file():
        return [Finding("CNF-010", name, "the generated fixtures or tests/vim/fixtures.json is missing")]
    match = re.search(rules["fixtureDigestPattern"], generated.read_text(encoding="utf-8"), re.M)
    if not match:
        return [Finding("CNF-010", name, "no digest of tests/vim/fixtures.json is recorded; regenerate")]
    content = source.read_bytes()
    digest = hashlib.sha256(content).hexdigest()
    count = len(json.loads(content.decode("utf-8")))
    findings = []
    if match[1] != digest:
        findings.append(Finding("CNF-010", name, f"recorded digest {match[1]} is not {digest}; regenerate"))
    if int(match[2]) != count:
        findings.append(Finding("CNF-010", name, f"recorded fixture count {match[2]} is not {count}; regenerate"))
    return findings


# Vim の 'list' に触れる option の名前（`set list` `nolist` `invlist` `list!` `list&`・`listchars` と
# 短い名前 `lcs`・Nib だけの `listspace`）。
VIM_LIST_OPTIONS = ("list", "listchars", "lcs", "listspace")
VIM_FIXTURE_SOURCES = ("tests/vim/fixtures.json", "tests/vim/wrap-fixtures.json")


def fixture_list_setting(setting: str) -> bool:
    """Whether one `settings` line of a Vim fixture names Vim's 'list' or Nib's list options."""
    words = setting.split()
    if len(words) < 2 or words[0] not in ("set", "se", "setlocal", "setl"):
        return False
    for word in words[1:]:
        name = word.split("=", 1)[0].split(":", 1)[0].rstrip("!&?^+-")
        for prefix in ("inv", "no"):
            if name.startswith(prefix) and name[len(prefix):] in VIM_LIST_OPTIONS:
                name = name[len(prefix):]
        if name in VIM_LIST_OPTIONS:
            return True
    return False


def fixture_list_settings_checks(root: Path, rules: dict) -> list[Finding]:
    """CNF-010: no Vim fixture sets 'list' (#2047 review R7, ADR 0193).

    Vim's 'list' without `tab:` in 'listchars' shows a Tab as `^I` in two cells, which moves the
    virtual columns, `gj` and the viewport the oracle measures, while Nib's `:set list` only draws
    marks and never moves a column: the replay would take the line and compare different columns
    without failing. The oracle's code is not changed for this (its digest is an input of the
    generated fixtures), so the fixture sources are read here instead.
    """
    findings = []
    for relative in VIM_FIXTURE_SOURCES:
        source = root / relative
        if not source.is_file():
            continue
        for fixture in json.loads(source.read_text(encoding="utf-8")):
            for setting in fixture.get("settings", []) if isinstance(fixture, dict) else []:
                if isinstance(setting, str) and fixture_list_setting(setting):
                    findings.append(Finding("CNF-010", relative,
                                            f"{fixture.get('name', '?')}: `{setting}` sets 'list'; Vim "
                                            "moves the Tab columns and Nib only draws marks (ADR 0193)"))
    return findings


def wrap_fixture_provenance_checks(root: Path, rules: dict) -> list[Finding]:
    """CNF-010: the wrapped-display fixtures name the inputs they were measured from (Issue #1431).

    `eng/vim-wrap-oracle.py --regenerate` writes one `// <label>: sha256 <hex>` line per input
    (`wrapFixtureProvenance`: the fixture list, its own measurement code and the shared oracle).
    Like VimFixtures.hpp the header needs Vim to rebuild, so only those lines are compared with the
    SHA-256 of the files in the tree; each missing or different line is a finding.
    """
    name = "tests/vim/VimWrapFixtures.hpp"
    generated = root / name
    if not generated.is_file():
        return [Finding("CNF-010", name, "the generated wrapped fixtures are missing")]
    content = generated.read_text(encoding="utf-8")
    findings = []
    for label, relative in rules["wrapFixtureProvenance"].items():
        source = root / relative
        match = re.search(rf"^// {re.escape(label)}: sha256 ([0-9a-f]{{64}})$", content, re.M)
        if not source.is_file():
            findings.append(Finding("CNF-010", name, f"{relative} ({label}) is missing"))
        elif not match:
            findings.append(Finding("CNF-010", name, f"no {label} digest is recorded; "
                                    "run eng/vim-wrap-oracle.py --regenerate"))
        elif match[1] != (digest := hashlib.sha256(source.read_bytes()).hexdigest()):
            findings.append(Finding("CNF-010", name, f"recorded {label} digest {match[1]} is not {digest} "
                                    f"of {relative}; run eng/vim-wrap-oracle.py --regenerate"))
    return findings


def option_table_checks(root: Path) -> list[Finding]:
    """CNF-010: src/core/VimOptionTable.hpp is exactly what eng/vim-options.py writes (#2336).

    The names, short names, types and defaults are read from the real Vim 9.1 into
    eng/vim-options.json (`--measure`, needs Vim); Nib's decision for each name is
    eng/vim-option-treatments.json. CI has no Vim, so the facts are compared as stored: the C++
    table must be what `option_table_header` makes of the two files, and every Vim name must have
    exactly one decision (the generator refuses otherwise). `eng/vim-options.py --header` writes it.
    """
    name = "src/core/VimOptionTable.hpp"
    path = root / name
    hint = "run eng/vim-options.py --header"
    try:
        expected = vim_options.option_table_header(
            vim_options.load(root / "eng" / "vim-options.json"),
            vim_options.load(root / "eng" / "vim-option-treatments.json")).encode("utf-8")
    except SystemExit as refusal:
        return [Finding("CNF-010", "eng/vim-option-treatments.json", str(refusal))]
    if not path.is_file():
        return [Finding("CNF-010", name, f"the generated option table is missing; {hint}")]
    content = path.read_bytes()
    if content == expected:
        return []
    for number, (stored, wanted) in enumerate(
            itertools.zip_longest(content.split(b"\n"), expected.split(b"\n")), 1):
        if stored != wanted:
            return [Finding("CNF-010", name, f"line {number}: {excerpt(stored)} is not the generated "
                            f"{excerpt(wanted)}; {hint}")]
    return [Finding("CNF-010", name, f"differs from the generated option table; {hint}")]


def key_names_checks(root: Path) -> list[Finding]:
    """CNF-010: src/core/VimKeyNames.hpp is exactly what eng/vim-oracle.py writes from KEY_TABLE.

    The fixture key notation has one table, in the oracle (ADR 0054); the C++ table is generated
    from it. Unlike VimFixtures.hpp this needs no Vim, so the whole file is compared, not a digest
    line. Missing and different are both findings; `eng/vim-oracle.py --key-names` writes it.
    """
    name = "src/core/VimKeyNames.hpp"
    path = root / name
    if not path.is_file():
        return [Finding("CNF-010", name, "the generated key names are missing; run eng/vim-oracle.py --key-names")]
    content = path.read_bytes()
    expected = vim_oracle.key_names_header().encode("utf-8")
    if content == expected:
        return []
    for number, (stored, wanted) in enumerate(
            itertools.zip_longest(content.split(b"\n"), expected.split(b"\n")), 1):
        if stored != wanted:
            return [Finding("CNF-010", name, f"line {number}: {excerpt(stored)} is not the generated "
                            f"{excerpt(wanted)}; run eng/vim-oracle.py --key-names")]
    return [Finding("CNF-010", name, "differs from the generated key names; run eng/vim-oracle.py --key-names")]


def case_mapping_checks(root: Path) -> list[Finding]:
    """CNF-010: src/core/CaseMappingTable.hpp is exactly what eng/case-mapping.py writes (Issue #781).

    The Vim case operators read one table, generated from the Unicode data of the pinned Python
    (eng/tool-versions.json); like VimKeyNames.hpp it needs no Vim, so the whole file is compared.
    Missing and different are both findings; `eng/case-mapping.py --write` writes it.
    """
    name = case_mapping.TARGET
    path = root / name
    if not path.is_file():
        return [Finding("CNF-010", name, "the generated case mapping is missing; run eng/case-mapping.py --write")]
    content = path.read_bytes()
    expected = case_mapping.case_mapping_header().encode("utf-8")
    if content == expected:
        return []
    for number, (stored, wanted) in enumerate(
            itertools.zip_longest(content.split(b"\n"), expected.split(b"\n")), 1):
        if stored != wanted:
            return [Finding("CNF-010", name, f"line {number}: {excerpt(stored)} is not the generated "
                            f"{excerpt(wanted)}; run eng/case-mapping.py --write")]
    return [Finding("CNF-010", name, "differs from the generated case mapping; run eng/case-mapping.py --write")]


def markdown_entities_checks(root: Path) -> list[Finding]:
    """CNF-010: src/core/MarkdownEntityTable.hpp is exactly what eng/markdown-entities.py writes (#1840).

    The Markdown preview resolves named character references with one table, generated from the
    html.entities of the pinned Python (eng/tool-versions.json); like CaseMappingTable.hpp the whole
    file is compared. Missing and different are both findings; `eng/markdown-entities.py --write`
    writes it.
    """
    name = markdown_entities.TARGET
    path = root / name
    command = "run eng/markdown-entities.py --write"
    if not path.is_file():
        return [Finding("CNF-010", name, f"the generated entity table is missing; {command}")]
    content = path.read_bytes()
    expected = markdown_entities.markdown_entities_header().encode("utf-8")
    if content == expected:
        return []
    for number, (stored, wanted) in enumerate(
            itertools.zip_longest(content.split(b"\n"), expected.split(b"\n")), 1):
        if stored != wanted:
            return [Finding("CNF-010", name, f"line {number}: {excerpt(stored)} is not the generated "
                            f"{excerpt(wanted)}; {command}")]
    return [Finding("CNF-010", name, f"differs from the generated entity table; {command}")]


def heading_slug_table_checks(root: Path) -> list[Finding]:
    """CNF-010: src/core/HeadingSlugTable.hpp is exactly what eng/heading-slug-table.py writes (#1869).

    A heading's anchor drops the code points github-slugger 2.0.0 drops; the table is generated
    from its regex.js kept as upstream bytes in third_party/github-slugger (CNF-013, and the tool
    pins the SHA-256 and the version again). Like MarkdownEntityTable.hpp the whole file is
    compared. Missing and different are both findings; `eng/heading-slug-table.py --write` writes it.
    """
    name = heading_slug_table.TARGET
    path = root / name
    command = "run eng/heading-slug-table.py --write"
    if not path.is_file():
        return [Finding("CNF-010", name, f"the generated heading slug table is missing; {command}")]
    content = path.read_bytes()
    expected = heading_slug_table.heading_slug_table_header().encode("utf-8")
    if content == expected:
        return []
    for number, (stored, wanted) in enumerate(
            itertools.zip_longest(content.split(b"\n"), expected.split(b"\n")), 1):
        if stored != wanted:
            return [Finding("CNF-010", name, f"line {number}: {excerpt(stored)} is not the generated "
                            f"{excerpt(wanted)}; {command}")]
    return [Finding("CNF-010", name, f"differs from the generated heading slug table; {command}")]


def excerpt(line: bytes | None, limit: int = 60) -> str:
    if line is None:
        return "(nothing)"
    text = line.decode("utf-8", errors="replace")
    return repr(text if len(text) <= limit else text[:limit] + "...")


def fixture_format_checks(root: Path) -> list[Finding]:
    """CNF-011: tests/vim/fixtures.json is stored in the one form eng/vim-oracle.py writes.

    One fixture per line makes a new case a one-line diff and keeps a merge conflict inside the case
    it belongs to; before Issue #98 two spellings of the same records lived in the file, because
    nothing compared the bytes with anything. The form itself is not written here: the canonical
    bytes come from the generator's own function, so the check and the write cannot drift apart
    (ARC-001). This check never repairs the file -- `eng/vim-oracle.py --format` writes it, and
    that is the only writer (QLT-004).
    """
    name = "tests/vim/fixtures.json"
    path = root / name
    if not path.is_file():
        return [Finding("CNF-011", name, "the Vim fixtures source is missing")]
    content = path.read_bytes()
    try:
        canonical = vim_oracle.canonical_fixtures_json(json.loads(content.decode("utf-8")))
    except (UnicodeDecodeError, ValueError) as error:
        return [Finding("CNF-011", name, f"is not a readable list of fixtures: {error}")]
    if content == canonical:
        return []
    findings = []
    if b"\r\n" in content:
        findings.append(Finding("CNF-011", name, "CRLF line endings; the canonical form is LF"))
    if not content.endswith(b"\n"):
        findings.append(Finding("CNF-011", name, "no newline at the end of the file"))
        if content + b"\n" == canonical:
            return findings
    for number, (stored, expected) in enumerate(
            itertools.zip_longest(content.split(b"\n"), canonical.split(b"\n")), 1):
        if stored != expected:
            findings.append(Finding("CNF-011", name, f"line {number}: {excerpt(stored)} is not the "
                                    f"canonical {excerpt(expected)}; run eng/vim-oracle.py --format"))
            break
    return findings


def staged_blob(root: Path, name: str) -> bytes | None:
    """The bytes of `name` as the git index holds them, or None when the index has no such file."""
    result = subprocess.run(["git", "cat-file", "blob", f":{name}"], cwd=root, capture_output=True)
    return result.stdout if result.returncode == 0 else None


def third_party_digest_checks(root: Path, paths: list[Path], rules: dict) -> list[Finding]:
    """CNF-013: every file under third_party/ is the upstream bytes whose SHA-256 the table names.

    External code is vendored unchanged (ADR 0003 / ADR 0151), and the one record of which bytes
    were taken is `thirdPartyDigests` in eng/conformance-rules.json. The bytes compared are the git
    index blob, not the working tree: the line ending a checkout writes depends on the machine's
    settings, the blob does not (`.gitattributes` keeps `-text` on these files so the two agree).
    A table entry with no blob, a blob with another digest, and a file under third_party/ that the
    table does not name are all findings; nothing here rewrites a file or the table.
    """
    table = rules["thirdPartyDigests"]
    findings = []
    for name, expected in sorted(table.items()):
        content = staged_blob(root, name)
        if content is None:
            findings.append(Finding("CNF-013", name, "listed in thirdPartyDigests but not in the git index"))
            continue
        digest = hashlib.sha256(content).hexdigest()
        if digest != expected:
            findings.append(Finding("CNF-013", name, f"SHA-256 {digest} is not the recorded {expected}; "
                                    "third-party sources are vendored unchanged"))
    for path in paths:
        name = path.as_posix()
        if name.startswith("third_party/") and name not in table:
            findings.append(Finding("CNF-013", name, "not in thirdPartyDigests of eng/conformance-rules.json"))
    return findings


# タイプライターの音（CNF-018・ADR 0211）。1 種類の音の並びは TypingSoundWaves と同じ。
TYPING_SOUND_FOLDER = "src/adapters/win32/sounds/"
TYPING_SOUND_ROLES = ("key-1", "key-2", "key-3", "key-4", "erase", "break")
TYPING_SOUND_KINDS = "src/core/TypingSoundKind.hpp"
TYPING_SOUND_RESOURCES = "src/adapters/win32/TypingSounds.rc"
TYPING_SOUND_NAMES = "src/adapters/win32/EmbeddedTypingSounds.cpp"
PRODUCT_RESOURCES = "src/app/NeNeNib.rc"
PRODUCT_ROOT = "src/app/Main.cpp"


def compiled_text(text: str) -> str:
    """The text without comments and without any `#if` block: what is in the product on every build."""
    code = re.sub(r'"(?:\\.|[^"\\\n])*"|//[^\n]*|/\*.*?\*/',
                  lambda match: match[0] if match[0].startswith('"') else " ", text, flags=re.S)
    depth, kept = 0, []
    for line in code.splitlines():
        if re.match(r"\s*#\s*if", line):
            depth += 1
        if depth == 0:
            kept.append(line)
        if re.match(r"\s*#\s*endif", line):
            depth -= 1
    return "\n".join(kept)


def typing_sound_checks(root: Path, paths: list[Path], rules: dict) -> list[Finding]:
    """CNF-018: the typewriter sounds in the exe are the recorded bytes, one file per kind and role.

    `typingSoundDigests` in eng/conformance-rules.json records the WAV files eng/render-typing-sounds.py
    made. As in CNF-013 the bytes compared are the git index blobs. The kinds come from the enum
    TypingSoundKind, and the table, the folder, the resource script and the C++ table of resource names
    must hold exactly the same kinds and roles, in that order where there is one. The product must
    include that resource script and hand its reader to the sound source on every build: a line in a
    comment or in an `#if` block does not count (review of #2515).
    """
    digests = rules["typingSoundDigests"]
    missing = [name for name in (TYPING_SOUND_KINDS, TYPING_SOUND_RESOURCES, TYPING_SOUND_NAMES, PRODUCT_RESOURCES,
                             PRODUCT_ROOT)
               if not (root / name).is_file()]
    if missing:
        return [Finding("CNF-018", name, "the file is missing") for name in missing]
    kinds = enum_names((root / TYPING_SOUND_KINDS).read_text(encoding="utf-8"), "TypingSoundKind")
    sounds = [f"{kind}-{role}" for kind in kinds for role in TYPING_SOUND_ROLES]
    if not sounds:
        return [Finding("CNF-018", TYPING_SOUND_KINDS, "no TypingSoundKind is read")]
    findings = []
    wanted = {f"{TYPING_SOUND_FOLDER}{sound}.wav" for sound in sounds}
    for name in sorted(wanted ^ digests.keys()):
        findings.append(Finding("CNF-018", name, "not in typingSoundDigests of eng/conformance-rules.json"
                                if name in wanted else "in typingSoundDigests but no TypingSoundKind has it"))
    for path in paths:
        name = path.as_posix()
        if name.startswith(TYPING_SOUND_FOLDER) and name not in wanted:
            findings.append(Finding("CNF-018", name, "no TypingSoundKind has this file"))
    for name, expected in sorted(digests.items()):
        content = staged_blob(root, name)
        if content is None:
            findings.append(Finding("CNF-018", name, "listed in typingSoundDigests but not in the git index"))
        elif (digest := hashlib.sha256(content).hexdigest()) != expected:
            findings.append(Finding("CNF-018", name, f"SHA-256 {digest} is not the recorded {expected}"))
    names = ["TYPEWRITER_" + sound.upper().replace("-", "_") for sound in sounds]
    lines = re.findall(r'^(\w+)\s+RCDATA\s+"([^"]*)"',
                       compiled_text((root / TYPING_SOUND_RESOURCES).read_text(encoding="utf-8")), re.M)
    if lines != [(name, f"sounds/{sound}.wav") for name, sound in zip(names, sounds)]:
        findings.append(Finding("CNF-018", TYPING_SOUND_RESOURCES, "the RCDATA lines are not every kind and role in order"))
    named = re.findall(r'TypingSoundKind::(\w+)|L"(TYPEWRITER_\w*)"',
                       (root / TYPING_SOUND_NAMES).read_text(encoding="utf-8"))
    width = len(TYPING_SOUND_ROLES)
    if [kind or name for kind, name in named] != [
            item for index, kind in enumerate(kinds) for item in (kind, *names[index * width:(index + 1) * width])]:
        findings.append(Finding("CNF-018", TYPING_SOUND_NAMES, "the resource names are not every kind and role in order"))
    if not re.search(r'^#include "\.\./adapters/win32/TypingSounds\.rc"',
                     compiled_text((root / PRODUCT_RESOURCES).read_text(encoding="utf-8")), re.M):
        findings.append(Finding("CNF-018", PRODUCT_RESOURCES, f"{TYPING_SOUND_RESOURCES} is not included"))
    if not re.search(r"\bsound_source\(&nib_adapters::embedded_typing_sounds\);",
                     compiled_text((root / PRODUCT_ROOT).read_text(encoding="utf-8"))):
        findings.append(Finding("CNF-018", PRODUCT_ROOT, "the sound source is not embedded_typing_sounds"))
    return findings


# 文字列リテラルとコメントの字句（CNF-016）。cpp_code と同じ形で、文字列は改行をまたがない。
_STRING_TOKEN = re.compile(
    r'R"(?P<delimiter>[^ ()\\\t\r\n]{0,16})\((?P<raw>.*?)\)(?P=delimiter)"|//[^\n]*|/\*.*?\*/'
    r'|"(?P<quoted>(?:\\.|[^"\\\n])*)"|\'(?P<character>(?:\\.|[^\'\\\n])*)\'', re.S)
# ひらがな・カタカナ・CJK 統合漢字（拡張 A と互換を含む）・半角カタカナ。
_JAPANESE_OR_CHINESE = re.compile("[぀-ヿ㐀-䶿一-鿿豈-﫿ｦ-ﾟ]")


def japanese_literal_lines(text: str) -> list[int]:
    """1-based lines of string and character literals that hold kana or kanji (comments are skipped)."""
    lines = []
    for match in _STRING_TOKEN.finditer(text):
        body = next((group for group in (match["raw"], match["quoted"], match["character"])
                     if group is not None), None)
        if body is not None and _JAPANESE_OR_CHINESE.search(body):
            lines.append(text.count("\n", 0, match.start()) + 1)
    return lines


def ui_text_literal_checks(path: str, text: str, rules: dict) -> list[Finding]:
    """CNF-016: screen text lives in the UiMessage table, not in literals (ADR 0123, 2026-11-13).

    A string literal under src/ that holds Japanese or Chinese text is a finding unless the file is
    one of the places the table `uiTextLiteralAllowedPaths` names: the Japanese and Chinese columns,
    the reading table of the operations, and the language names written in their own script.
    Comments are not counted. English text cannot be told apart from code by a machine, so it is
    kept out by the inventory and review instead.
    """
    if not path.startswith("src/") or Path(path).suffix not in {".cpp", ".hpp"}:
        return []
    if path in rules["uiTextLiteralAllowedPaths"]:
        return []
    return [Finding("CNF-016", path, f"line {number}: Japanese or Chinese text in a string literal; "
                    "put screen text in the UiMessage table and read it with ui_text")
            for number in japanese_literal_lines(text)]


# キーボードのキーの意味の「鍵」（#2508・D187）。「打鍵」は 1 語なので数えない。
_KEY_WRITTEN_AS_LOCK = re.compile("(?<!打)鍵")
JAPANESE_UI_COLUMN = "src/core/UiTextsJapanese.hpp"
JAPANESE_MANUAL = "docs/manual/ja/"


def key_wording_checks(path: str, text: str) -> list[Finding]:
    """CNF-016: people read "キー", not "鍵" (a lock's key), for a key of the keyboard (#2508).

    Read in the string literals of the Japanese column (comments are not screen text) and in the
    whole Japanese manual. Other documents and code comments are not read.
    """
    if path == JAPANESE_UI_COLUMN:
        lines = [text.count("\n", 0, match.start()) + 1 for match in _STRING_TOKEN.finditer(text)
                 if any(_KEY_WRITTEN_AS_LOCK.search(group)
                        for group in (match["raw"], match["quoted"], match["character"]) if group)]
    elif path.startswith(JAPANESE_MANUAL) and path.endswith(".md"):
        lines = [number for number, line in enumerate(text.splitlines(), 1) if _KEY_WRITTEN_AS_LOCK.search(line)]
    else:
        return []
    return [Finding("CNF-016", path, f"line {number}: write キー, not 鍵, for a key of the keyboard")
            for number in lines]


def enum_names(enum_text: str, enum: str) -> list[str]:
    """The enumerators of `enum class <enum>`, in order (comments are skipped)."""
    code = cpp_code(enum_text)
    body = re.search(r"\benum\s+class\s+" + re.escape(enum) + r"\b[^{;]*\{(?P<body>[^}]*)\}", code)
    if body is None:
        return []
    return [part.strip() for part in body["body"].split(",") if part.strip()]


def enum_table_problems(enum: str, count: str, enum_text: str, count_text: str,
                        columns: dict[str, str]) -> list[tuple[str, str]]:
    """CNF-016: what is wrong with a closed enum, its count and its tables, as (path or "", detail).

    The C++ static_asserts check that each table holds every value once in enum order, but an
    enumerator added after the last one with no row and no change to the count passes them and
    makes the lookup read past the end of the table (review A-M1). C++23 cannot count enumerators,
    so the count names the last value (`<count> = std::to_underlying(<enum>::<last>) + 1U`, or a
    function that returns it) and the name is checked here. Used for UiMessage and for
    EditorOperation (#1790: the exhaustive switch outgrew the function size limit at 55 values).
    """
    names = enum_names(enum_text, enum)
    if not names:
        return [("", f"enum class {enum} is missing")]
    problems = []
    counted = re.search(r"\b" + re.escape(count) + r"\b[^;{=]*(?:=|\{\s*return)\s*std::to_underlying\(\s*"
                        + re.escape(enum) + r"::(\w+)\s*\)\s*\+\s*1U?\s*;", cpp_code(count_text))
    if counted is None:
        problems.append(("", f"{count} is not std::to_underlying({enum}::<last>) + 1U"))
    elif counted[1] != names[-1]:
        problems.append(("", f"{count} names {counted[1]}, but the last enumerator is {names[-1]}"))
    for path, text in columns.items():
        rows = re.findall(r"\{\s*" + re.escape(enum) + r"::(\w+)\s*,", cpp_code(text))
        if len(rows) != len(names):
            problems.append((path, f"{len(rows)} rows for {len(names)} {enum} values"))
            continue
        mismatch = next((index for index, (row, name) in enumerate(zip(rows, names)) if row != name), None)
        if mismatch is not None:
            problems.append((path, f"row {mismatch} is {rows[mismatch]}, but the enum has {names[mismatch]}"))
    return problems


def ui_message_names(enum_text: str) -> list[str]:
    """The enumerators of `enum class UiMessage`, in order (comments are skipped)."""
    return enum_names(enum_text, "UiMessage")


def ui_message_table_problems(enum_text: str, columns: dict[str, str]) -> list[tuple[str, str]]:
    """CNF-016 for UiMessage: the count sits beside the enum (ui_message_count)."""
    return enum_table_problems("UiMessage", "ui_message_count", enum_text, enum_text, columns)


def enum_table_checks(root: Path, rules: dict) -> list[Finding]:
    """CNF-016 for every table in `enumTables` (UiMessage and EditorOperation)."""
    findings = []
    for table in rules["enumTables"]:
        enum_path = table["enumFile"]
        count_path = table.get("countFile", enum_path)
        paths = list(dict.fromkeys([enum_path, count_path] + table["columns"]))
        missing = [name for name in paths if not (root / name).is_file()]
        if missing:
            findings.extend(Finding("CNF-016", name, f"the {table['enum']} table file is missing") for name in missing)
            continue
        columns = {name: (root / name).read_text(encoding="utf-8") for name in table["columns"]}
        problems = enum_table_problems(table["enum"], table["count"], (root / enum_path).read_text(encoding="utf-8"),
                                       (root / count_path).read_text(encoding="utf-8"), columns)
        findings.extend(Finding("CNF-016", path or (count_path if detail.startswith(table["count"]) else enum_path), detail)
                        for path, detail in problems)
    return findings


# 1 つの翻訳単位の行数の上限（ADR 0158 の決定 6）。超えたファイルは ADR の群の表に群を足して分ける。
MAXIMUM_TRANSLATION_UNIT_LINES = 3000


def translation_unit_size_checks(root: Path, paths: list[Path]) -> list[Finding]:
    """CNF-014: every .cpp under src/ and tests/ has at most 3,000 lines (ADR 0158).

    third_party/ is upstream bytes (CNF-013) and is not counted. Lines are counted as the file's
    text lines, so a final newline does not add one.
    """
    findings = []
    for path in paths:
        name = path.as_posix()
        if path.suffix != ".cpp" or not name.startswith(("src/", "tests/")):
            continue
        count = len((root / path).read_text(encoding="utf-8").splitlines())
        if count > MAXIMUM_TRANSLATION_UNIT_LINES:
            findings.append(Finding("CNF-014", name, f"{count} lines > {MAXIMUM_TRANSLATION_UNIT_LINES}"))
    return findings


FEATURE_COSTS_TABLE = "src/core/FeatureCosts.hpp"
FEATURE_COSTS_DOCUMENT = "docs/quality/feature-costs.md"
MEASURE_SPEED = "eng/measure-speed.py"
# feature_costs の 1 行の先頭 7 欄（feature・name・default_on・storage・delta・bench・background）。
FEATURE_COST_ROW = re.compile(r'\{EditorFeature::\w+,\s*"(?P<name>\w+)",\s*(?:true|false),\s*'
                              r'FeatureStorage::\w+,\s*(?P<delta>\d+),\s*"(?P<bench>[^"]*)",')
# 文書の表の行（機能・ベンチ・増分 µs の 3 列から始まる）。
FEATURE_COST_DOCUMENT_ROW = re.compile(r"^\|\s*(?P<name>[a-z_]+)\s*\|\s*(?P<bench>[a-z0-9-]+)\s*\|"
                                       r"\s*(?P<delta>\d+)\s*\|", re.MULTILINE)


def optional_benches(source: str) -> set[str]:
    """The names in measure-speed.py's OPTIONAL_BENCHES, resolved from its module-level assignments.

    Only string constants, tuples, starred names and names bound to those are followed, so the script
    is read, not run (it needs Windows modules and a window to import).
    """
    bindings = {}
    for node in ast.parse(source).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            bindings[node.targets[0].id] = node.value

    def names(node, seen) -> set[str]:
        if isinstance(node, ast.Constant) and isinstance(node.value, str):
            return {node.value}
        if isinstance(node, (ast.Tuple, ast.List)):
            return set().union(*(names(item, seen) for item in node.elts)) if node.elts else set()
        if isinstance(node, ast.Starred):
            return names(node.value, seen)
        if isinstance(node, ast.Name) and node.id in bindings and node.id not in seen:
            return names(bindings[node.id], seen | {node.id})
        return set()

    return names(bindings["OPTIONAL_BENCHES"], set()) if "OPTIONAL_BENCHES" in bindings else set()


def feature_cost_checks(root: Path) -> list[Finding]:
    """CNF-015: the measured rows of feature_costs match docs/quality/feature-costs.md (ADR 0170).

    A row is measured when its bench is not empty. Each measured row's bench must be one of
    measure-speed.py's OPTIONAL_BENCHES, and the document's table must hold exactly the measured rows
    with the same bench and the same single-key delta (µs).
    """
    table_path, document_path = root / FEATURE_COSTS_TABLE, root / FEATURE_COSTS_DOCUMENT
    missing = [name for name, path in ((FEATURE_COSTS_TABLE, table_path), (FEATURE_COSTS_DOCUMENT, document_path),
                                       (MEASURE_SPEED, root / MEASURE_SPEED)) if not path.exists()]
    if missing:
        return [Finding("CNF-015", name, "the file is missing") for name in missing]
    table_text = table_path.read_text(encoding="utf-8")
    rows = list(FEATURE_COST_ROW.finditer(table_text))
    declared = re.search(r"std::array<FeatureCost, (\d+)> feature_costs", table_text)
    if declared is None or int(declared[1]) != len(rows):
        return [Finding("CNF-015", FEATURE_COSTS_TABLE,
                        f"read {len(rows)} rows of feature_costs, not the declared size")]
    table = {(m["name"], m["bench"], int(m["delta"])) for m in rows if m["bench"]}
    document = {(m["name"], m["bench"], int(m["delta"]))
                for m in FEATURE_COST_DOCUMENT_ROW.finditer(document_path.read_text(encoding="utf-8"))}
    benches = optional_benches((root / MEASURE_SPEED).read_text(encoding="utf-8"))
    findings = [Finding("CNF-015", FEATURE_COSTS_TABLE, f"bench {bench} of {name} is not in OPTIONAL_BENCHES")
                for name, bench, _ in sorted(table) if bench not in benches]
    findings += [Finding("CNF-015", FEATURE_COSTS_DOCUMENT, f"no row for {name} {bench} {delta}")
                 for name, bench, delta in sorted(table - document)]
    findings += [Finding("CNF-015", FEATURE_COSTS_TABLE, f"no measured row for {name} {bench} {delta}")
                 for name, bench, delta in sorted(document - table)]
    return findings


def declared_closure(module: str, modules: dict) -> set[str]:
    """Modules reachable through declared dependencies (the meaning eng/symbols.py's dependency_closure has)."""
    closure, pending = set(), list(modules[module]["dependencies"])
    while pending:
        current = pending.pop()
        if current in closure or current not in modules:
            continue
        closure.add(current)
        pending.extend(modules[current]["dependencies"])
    return closure


def architecture_checks(root: Path, paths: list[Path], build_dir: Path | None) -> list[Finding]:
    findings = []
    graph = json.loads((root / "eng/architecture.json").read_text(encoding="utf-8"))
    modules = graph["modules"]
    if graph["runtimeDependencies"]:
        findings.append(Finding("QLT-011", "eng/architecture.json", "runtime dependencies require an ADR, pinned lock, and gate implementation"))
    for module, settings in modules.items():
        if module in settings["dependencies"] or any(d not in modules for d in settings["dependencies"]):
            findings.append(Finding("ARC-002", "eng/architecture.json", f"invalid dependency list for {module}"))
    def visit(node: str, stack: tuple[str, ...]) -> None:
        if node in stack:
            findings.append(Finding("ARC-002", "eng/architecture.json", "cyclic module graph"))
            return
        for child in modules[node]["dependencies"]:
            if child in modules:
                visit(child, stack + (node,))
    for module in modules:
        visit(module, ())
    def owner(source: str) -> str | None:
        return next((m for m, s in modules.items() if source.startswith(s["path"] + "/")), None)
    source_paths = {p.as_posix() for p in paths if p.suffix in {".cpp", ".hpp", ".h", ".cc", ".cxx", ".hxx"}}
    for path in source_paths:
        if path.startswith("src/") and owner(path) is None:
            findings.append(Finding("ARC-002", path, "source has no approved module"))
        if not path.startswith("src/"):
            continue
        source_owner = owner(path)
        for include in re.findall(r'^\s*#\s*include\s*"([^"]+)"', (root / path).read_text(encoding="utf-8"), re.M):
            resolved = (root / Path(path).parent / include).resolve()
            candidates = [resolved] + [(root / s["path"] / include).resolve() for s in modules.values()]
            for candidate in candidates:
                if not candidate.is_relative_to(root.resolve()):
                    continue
                destination = owner(candidate.relative_to(root.resolve()).as_posix())
                if candidate.is_file() and source_owner and destination and destination != source_owner and destination not in modules[source_owner]["dependencies"]:
                    findings.append(Finding("ARC-002", path, f"forbidden include {include}"))
    if build_dir is None:
        return findings
    reply = build_dir / ".cmake/api/v1/reply"
    indexes = sorted(reply.glob("index-*.json"))
    if not indexes:
        return [Finding("ARC-002", str(reply), "CMake File API reply is missing")]
    index = json.loads(indexes[-1].read_text(encoding="utf-8"))
    model = json.loads((reply / index["reply"]["codemodel-v2"]["jsonFile"]).read_text(encoding="utf-8"))
    compiled = set()
    for config in model["configurations"]:
        targets = {}
        for entry in config["targets"]:
            target = json.loads((reply / entry["jsonFile"]).read_text(encoding="utf-8"))
            sources = [s["path"].replace("\\", "/") for s in target.get("sources", []) if not s.get("isGenerated")]
            owners = {owner(s) for s in sources}
            if len(owners) != 1 or None in owners:
                findings.append(Finding("ARC-002", entry["name"], "target has unowned or mixed-module sources"))
            targets[entry["id"]] = (target, next(iter(owners)) if len(owners) == 1 else None)
            compiled.update(s for s in sources if Path(s).suffix in {".cpp", ".cc", ".cxx"})
        # File API の依存は推移的（静的ライブラリの LINK_ONLY が下流に乗る）なので、宣言の閉包と比べる。
        # 直の link は eng/targets.cmake の nenenib_link が configure で守る（ADR 0151 の決定 14）。
        for target, module in targets.values():
            if module is None:
                continue
            allowed = declared_closure(module, modules)
            for dependency in target.get("dependencies", []):
                destination = targets.get(dependency["id"], ({}, None))[1]
                # 同じ module の別の target（試験の exe が替え玉の exe を要る・#1033）は include と同じく境界の内側。
                if destination != module and destination not in allowed:
                    findings.append(Finding("ARC-002", target["name"], f"forbidden target dependency {destination}"))
    for source in source_paths:
        if source.startswith(("src/", "tests/build/", "tests/unit/")) and Path(source).suffix in {".cpp", ".cc", ".cxx"} and source not in compiled:
            findings.append(Finding("ARC-002", source, "translation unit is absent from the build"))
    return findings


def check(root: Path, today: datetime.date, build_dir: Path | None = None) -> list[Finding]:
    paths = inventory(root)
    rules = json.loads((root / "eng/conformance-rules.json").read_text(encoding="utf-8"))
    findings, waivers = waiver_checks(root, paths, today)
    findings.extend(document_checks(root, paths, rules))
    findings.extend(configuration_checks(root, paths, rules))
    findings.extend(version_metadata_checks(root))
    findings.extend(fixture_digest_checks(root, rules))
    findings.extend(wrap_fixture_provenance_checks(root, rules))
    findings.extend(fixture_list_settings_checks(root, rules))
    findings.extend(key_names_checks(root))
    findings.extend(option_table_checks(root))
    findings.extend(case_mapping_checks(root))
    findings.extend(markdown_entities_checks(root))
    findings.extend(heading_slug_table_checks(root))
    findings.extend(fixture_format_checks(root))
    findings.extend(third_party_digest_checks(root, paths, rules))
    findings.extend(typing_sound_checks(root, paths, rules))
    findings.extend(translation_unit_size_checks(root, paths))
    findings.extend(feature_cost_checks(root))
    findings.extend(enum_table_checks(root, rules))
    findings.extend(architecture_checks(root, paths, build_dir))
    signatures = sdk_abi_signatures(root)
    for path in paths:
        if path.as_posix() == JAPANESE_UI_COLUMN or path.as_posix().startswith(JAPANESE_MANUAL):
            if path.suffix in {".hpp", ".md"}:
                findings.extend(key_wording_checks(path.as_posix(), (root / path).read_text(encoding="utf-8")))
        if path.suffix in rules["cppExtensions"]:
            findings.extend(source_checks(path.as_posix(), (root / path).read_text(encoding="utf-8"),
                                          rules, waivers, signatures))
    return findings


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--build-dir", type=Path)
    parser.add_argument("--today", type=datetime.date.fromisoformat)
    args = parser.parse_args()
    today = args.today or datetime.datetime.now(datetime.timezone.utc).date()
    findings = check(args.root.resolve(), today, args.build_dir)
    for finding in findings:
        print(finding)
    print(f"Conformance: {len(findings)} violation(s)")
    return int(bool(findings))


if __name__ == "__main__":
    raise SystemExit(main())
