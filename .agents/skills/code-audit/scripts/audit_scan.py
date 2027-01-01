#!/usr/bin/env python3
"""Mechanical facts for the code-audit skill (C projects, standard library only).

The script does not judge: it resolves the audit scope and collects evidence that the agent then
reads (unused symbols, untested public functions, forbidden calls, long functions, weak tests).
Every finding is a lead, never a verdict: heuristics have false positives.

Usage (from the repository root):
    python -B .agents/skills/code-audit/scripts/audit_scan.py              # uncommitted changes
    python -B .agents/skills/code-audit/scripts/audit_scan.py --all        # whole project
    python -B .agents/skills/code-audit/scripts/audit_scan.py --last 3     # last 3 commits + uncommitted
    python -B .agents/skills/code-audit/scripts/audit_scan.py --since v1   # since a ref + uncommitted
    python -B .agents/skills/code-audit/scripts/audit_scan.py --paths src/spark.c src/include/spark.h
    add --json for machine-readable output, --root DIR to scan another repository.
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path

SOURCE_DIR = "src"
TEST_DIR = "tests"
EXCLUDED_PREFIXES = (  # third-party code (AGENTS.md rule 18) and manual tools are not audited
    "src/vendor/",
    "tests/manual/",
    "tests/mutation/",
)
# Feature-test macros are consumed by system headers, not by our code.
FEATURE_MACROS = {"WIN32_LEAN_AND_MEAN", "NOMINMAX", "UNICODE", "_UNICODE", "_GNU_SOURCE", "_DEFAULT_SOURCE"}
LONG_FUNCTION_LINES = 60
FORBIDDEN_CALLS = ("strcpy", "strcat", "sprintf", "vsprintf", "gets", "rand", "srand", "atoi", "strtok")
ENTRY_POINTS = {"main"}
KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof", "else", "do", "typedef", "defined"}

_NOISE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)
_FUNCTION = re.compile(r"(?m)^(?!#|typedef|extern)(?:[A-Za-z_]\w*[ \t*]+)+?(\w+)[ \t]*\(([^;{}]*)\)[ \t\n]*(\{|;)")
_MACRO = re.compile(r"(?m)^[ \t]*#[ \t]*define[ \t]+(\w+)")
_ENUM = re.compile(r"enum[ \t\n]*\w*[ \t\n]*\{([^}]*)\}")
_STRUCT = re.compile(r"(?:struct|union)[ \t\n]*\w*[ \t\n]*\{([^{}]*)\}")
_IDENT = re.compile(r"[A-Za-z_]\w*")
_ACCESS = re.compile(r"(?:\.|->)\s*([A-Za-z_]\w*)")  # member accesses: a field is used only through these
_ALLOC = re.compile(r"\b(malloc|calloc|realloc)\s*\(")
_COMMENTED_CODE = re.compile(r"^\s*(?://+|/\*+|\*)\s*(?:(?:[A-Za-z_]\w*[ \t*]+)*[A-Za-z_][\w>.\-\[\]]*\s*=[^=]|\w+\s*\([^)]*\))[^\n]*;\s*(?:\*/)?\s*$")
_TODO = re.compile(r"\b(TODO|FIXME|XXX|HACK)\b")
_TEST_FUNCTION = re.compile(r"(?m)^static\s+(?:void|bool|int)\s+(test_\w+)\s*\(")
_INCLUDE = re.compile(r'(?m)^\s*#\s*include\s+"([^"]+)"')


# ----------------------------------------------------------------------------- helpers
def blank_noise(text: str) -> str:
    """Replace comments and string/char literals by spaces, keeping newlines (same offsets)."""
    return _NOISE.sub(lambda m: re.sub(r"[^\n]", " ", m.group()), text)


def line_of(text: str, offset: int) -> int:
    return text.count("\n", 0, offset) + 1


def matching_brace(code: str, open_at: int) -> int:
    depth = 0
    for i in range(open_at, len(code)):
        if code[i] == "{":
            depth += 1
        elif code[i] == "}":
            depth -= 1
            if depth == 0:
                return i
    return len(code) - 1


def is_audited(rel: str) -> bool:
    return not rel.startswith(EXCLUDED_PREFIXES)


def c_files(root: Path, directory: str) -> list[str]:
    base = root / directory
    if not base.is_dir():
        return []
    found = [p.relative_to(root).as_posix() for p in base.rglob("*") if p.suffix in (".c", ".h")]
    return sorted(f for f in found if is_audited(f))


def git_lines(root: Path, *args: str) -> list[str]:
    try:
        # Fixed executable name and arguments chosen by this script: no untrusted input.
        out = subprocess.run(  # noqa: S603
            ["git", *args],  # noqa: S607
            cwd=root,
            capture_output=True,
            text=True,
            check=True,
        ).stdout
    except (OSError, subprocess.CalledProcessError) as exc:
        raise SystemExit(f"git {' '.join(args)} failed: {exc}") from exc
    return [line for line in out.splitlines() if line.strip()]


def uncommitted_files(root: Path) -> list[str]:
    files = []
    for line in git_lines(root, "status", "--porcelain", "-uall"):
        path = line[3:].split(" -> ")[-1].strip().strip('"')
        files.append(path)
    return files


def resolve_scope(root: Path, args: argparse.Namespace) -> tuple[str, list[str]]:
    """Return (description, sorted list of audited C files in scope)."""
    universe = set(c_files(root, SOURCE_DIR) + c_files(root, TEST_DIR))
    if args.all:
        return "whole project", sorted(universe)
    if args.paths:
        chosen: set[str] = set()
        for raw in args.paths:
            p = Path(raw)
            rel = (p if not p.is_absolute() else p.relative_to(root)).as_posix().rstrip("/")
            chosen |= {f for f in universe if f == rel or f.startswith(rel + "/")}
        return "paths: " + ", ".join(args.paths), sorted(chosen)
    if args.last is not None:
        changed = git_lines(root, "diff", "--name-only", f"HEAD~{args.last}")
        label = f"last {args.last} commit(s) + uncommitted"
    elif args.since:
        changed = git_lines(root, "diff", "--name-only", args.since)
        label = f"since {args.since} + uncommitted"
    else:
        changed = []
        label = "uncommitted changes"
    files = (set(changed) | set(uncommitted_files(root))) & universe
    return label, sorted(files)


# ----------------------------------------------------------------------------- project model
class Project:
    def __init__(self, root: Path) -> None:
        self.root = root
        self.src = c_files(root, SOURCE_DIR)
        self.tests = [f for f in c_files(root, TEST_DIR) if f.endswith(".c")]
        self.raw: dict[str, str] = {}
        self.code: dict[str, str] = {}
        for rel in self.src + self.tests:
            text = (root / rel).read_text(encoding="utf-8", errors="replace")
            self.raw[rel] = text
            self.code[rel] = blank_noise(text)
        self.tokens = {rel: Counter(_IDENT.findall(code)) for rel, code in self.code.items()}
        self.accesses = {rel: Counter(_ACCESS.findall(code)) for rel, code in self.code.items()}
        # name -> list of (kind, file, line, in_header)
        self.defs: dict[str, list[tuple[str, str, int, bool]]] = {}
        self.functions: dict[str, list[tuple[str, int, int]]] = {}  # file -> (name, line, length)
        for rel in self.src:
            self._collect(rel)

    def _add(self, name: str, kind: str, rel: str, line: int) -> None:
        self.defs.setdefault(name, []).append((kind, rel, line, rel.endswith(".h")))

    def _collect(self, rel: str) -> None:
        code = self.code[rel]
        self.functions[rel] = []
        for m in _FUNCTION.finditer(code):
            name = m.group(1)
            if name in KEYWORDS or name in ENTRY_POINTS:
                continue
            line = line_of(code, m.start(1))
            self._add(name, "function", rel, line)
            if m.group(3) == "{":
                end = matching_brace(code, m.end() - 1)
                self.functions[rel].append((name, line, line_of(code, end) - line + 1))
        for m in _MACRO.finditer(code):
            name = m.group(1)
            if not name.endswith("_H") and name not in FEATURE_MACROS and not name.startswith("_"):
                self._add(name, "macro", rel, line_of(code, m.start(1)))
        for m in _ENUM.finditer(code):
            for entry in m.group(1).split(","):
                ident = _IDENT.match(entry.strip())
                if ident:
                    self._add(ident.group(), "enum", rel, line_of(code, m.start(1)))
        for m in _STRUCT.finditer(code):
            for decl in m.group(1).split(";"):
                for index, piece in enumerate(decl.split(",")):
                    cleaned = re.sub(r"\[[^\]]*\]|:\s*\d+", "", piece)
                    pointer = re.search(r"\(\s*\*\s*(\w+)", cleaned)
                    names = [pointer.group(1)] if pointer else _IDENT.findall(cleaned)[-1:]
                    # the first piece is "type name": a lone word is a type, not a field
                    if index == 0 and len(_IDENT.findall(cleaned)) < 2 and not pointer:
                        continue
                    for name in names:
                        self._add(name, "field", rel, line_of(code, m.start(1)))

    def uses(self, name: str) -> tuple[int, int]:
        """(production references, test references) of a symbol, definitions excluded."""
        entries = self.defs.get(name, [])
        if entries and all(kind == "field" for kind, _, _, _ in entries):
            # A local variable that happens to share the name of a field is not a use of the field.
            return (
                sum(self.accesses[f][name] for f in self.src),
                sum(self.accesses[f][name] for f in self.tests),
            )
        prod = sum(self.tokens[f][name] for f in self.src) - len(entries)
        test = sum(self.tokens[f][name] for f in self.tests)
        return max(prod, 0), test


# ----------------------------------------------------------------------------- checks
def check_symbols(project: Project, scope: set[str]) -> dict[str, list[dict]]:
    unused, test_only, untested = [], [], []
    seen = set()
    for name, entries in sorted(project.defs.items()):
        in_scope = [e for e in entries if e[1] in scope]
        if not in_scope or name in seen:
            continue
        seen.add(name)
        kind, rel, line, _ = in_scope[0]
        prod, test = project.uses(name)
        item = {"name": name, "kind": kind, "file": rel, "line": line, "prod": prod, "test": test}
        if prod == 0 and test == 0:
            unused.append(item)
        elif prod == 0:
            test_only.append(item)
        elif kind == "function" and test == 0 and any(e[3] for e in entries):
            untested.append(item)  # declared in a header, used by the program, never by a test
    return {"unused": unused, "test_only": test_only, "untested_public": untested}


def check_source_file(project: Project, rel: str) -> list[dict]:
    findings: list[dict] = []
    code, raw = project.code[rel], project.raw[rel]
    lines = raw.splitlines()

    def add(kind: str, line: int, detail: str) -> None:
        findings.append({"kind": kind, "file": rel, "line": line, "detail": detail})

    for name in FORBIDDEN_CALLS:
        for m in re.finditer(rf"\b{name}\s*\(", code):
            add("forbidden-call", line_of(code, m.start()), f"{name}()")
    code_lines = code.splitlines()
    for m in _ALLOC.finditer(code):
        first = line_of(code, m.start())
        window = "\n".join(code_lines[first - 1 : first + 6])
        if "NULL" not in window and "!" not in window:
            add("unchecked-alloc", first, f"{m.group(1)}() with no visible NULL check within 6 lines")
    for name, line, length in project.functions.get(rel, []):
        if length > LONG_FUNCTION_LINES:
            add("long-function", line, f"{name}() is {length} lines")
    for number, text in enumerate(lines, 1):
        if _TODO.search(text):
            add("todo", number, text.strip()[:80])
        # only lines that are entirely comment (their code-only version is blank)
        if code_lines[number - 1].strip() == "" and _COMMENTED_CODE.match(text):
            add("commented-out-code", number, text.strip()[:80])
    return findings


def check_test_file(project: Project, rel: str, cmake: str) -> list[dict]:
    findings: list[dict] = []
    code = project.code[rel]

    def add(kind: str, line: int, detail: str) -> None:
        findings.append({"kind": kind, "file": rel, "line": line, "detail": detail})

    if Path(rel).stem not in cmake:
        add("test-not-registered", 1, f"{Path(rel).stem} does not appear in CMakeLists.txt")
    for m in _TEST_FUNCTION.finditer(code):
        name = m.group(1)
        line = line_of(code, m.start(1))
        if project.tokens[rel][name] < 2:
            add("test-never-called", line, f"{name}() is defined but never called")
        open_at = code.find("{", m.end())
        if open_at != -1:
            body = code[open_at : matching_brace(code, open_at) + 1]
            if "CHECK" not in body and not re.search(r"\btest_\w+\s*\(", body):
                add("test-without-checks", line, f"{name}() has no CHECK")
    return findings


def modules_without_tests(project: Project, scope: set[str]) -> list[dict]:
    included: set[str] = set()
    for rel in project.tests:
        included |= {Path(i).name for i in _INCLUDE.findall(project.raw[rel])}
    missing = []
    for rel in sorted(scope):
        path = Path(rel)
        is_module = rel.startswith(SOURCE_DIR + "/") and path.suffix == ".c" and path.name != "main.c"
        if is_module and f"{path.stem}.h" not in included:
            missing.append({"file": rel, "detail": f"no test file includes {path.stem}.h"})
    return missing


# ----------------------------------------------------------------------------- report
def scan(root: Path, description: str, files: list[str]) -> dict:
    project = Project(root)
    scope = set(files)
    cmake_path = root / "CMakeLists.txt"
    cmake = cmake_path.read_text(encoding="utf-8", errors="replace") if cmake_path.exists() else ""
    findings: list[dict] = []
    for rel in files:
        if rel in project.src and rel.endswith(".c"):
            findings += check_source_file(project, rel)
        elif rel in project.tests:
            findings += check_test_file(project, rel, cmake)
    return {
        "scope": description,
        "files": files,
        "symbols": check_symbols(project, scope),
        "findings": findings,
        "modules_without_tests": modules_without_tests(project, scope),
    }


def render(report: dict) -> str:
    out = [f"SCOPE: {report['scope']}  ({len(report['files'])} file(s))"]
    out += [f"  {f}" for f in report["files"]] or ["  (nothing in scope)"]
    sym = report["symbols"]
    sections = (
        ("UNUSED SYMBOLS (no reference anywhere: candidates for removal)", sym["unused"]),
        ("TEST-ONLY SYMBOLS (referenced by tests only: dead in production or prepared API?)", sym["test_only"]),
        ("PUBLIC FUNCTIONS WITHOUT A DIRECT TEST (used by the program, never by a test)", sym["untested_public"]),
    )
    for title, items in sections:
        out += ["", f"{title}: {len(items)}"]
        out += [f"  {i['file']}:{i['line']}  {i['kind']} {i['name']}  (prod refs {i['prod']}, test refs {i['test']})" for i in items]
    out += ["", f"MODULES WITHOUT A TEST: {len(report['modules_without_tests'])}"]
    out += [f"  {m['file']}  {m['detail']}" for m in report["modules_without_tests"]]
    by_kind: dict[str, list[dict]] = {}
    for f in report["findings"]:
        by_kind.setdefault(f["kind"], []).append(f)
    out += ["", f"FILE FINDINGS: {len(report['findings'])}"]
    for kind in sorted(by_kind):
        out.append(f"  [{kind}]")
        out += [f"    {f['file']}:{f['line']}  {f['detail']}" for f in by_kind[kind]]
    out += ["", "These are leads from heuristics (false positives expected). Read the code before acting."]
    return "\n".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--all", action="store_true", help="whole project (src/ and tests/, vendor excluded)")
    group.add_argument("--last", type=int, metavar="N", help="files changed in the last N commits, plus uncommitted")
    group.add_argument("--since", metavar="REF", help="files changed since a git ref, plus uncommitted")
    group.add_argument("--paths", nargs="+", metavar="PATH", help="files or directories")
    parser.add_argument("--root", default=".", help="repository root (default: current directory)")
    parser.add_argument("--json", action="store_true", help="JSON output")
    args = parser.parse_args(argv)
    root = Path(args.root).resolve()
    description, files = resolve_scope(root, args)
    report = scan(root, description, files)
    print(json.dumps(report, indent=1) if args.json else render(report))
    return 0


if __name__ == "__main__":
    sys.exit(main())
