"""Tests for .agents/skills/code-audit/scripts/audit_scan.py (support tooling, not product code)."""

from __future__ import annotations

import importlib.util
import subprocess
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parent.parent / ".agents/skills/code-audit/scripts/audit_scan.py"
spec = importlib.util.spec_from_file_location("audit_scan", SCRIPT)
audit_scan = importlib.util.module_from_spec(spec)
spec.loader.exec_module(audit_scan)

HEADER = """\
#ifndef WIDGET_H
#define WIDGET_H
#define WIDGET_USED 3
#define WIDGET_UNUSED 4
typedef enum { WIDGET_A, WIDGET_B } widget_kind_t;
typedef struct { int size; int spare; } widget_t;
int widget_used(widget_t *w);
int widget_unused(widget_t *w);
int widget_only_tested(widget_t *w);
int widget_untested(widget_t *w);
#endif
"""

SOURCE = """\
#include <stdlib.h>
#include <string.h>
#include "widget.h"

static int helper_dead(int x)
{
    return x + 1;
}

int widget_used(widget_t *w)
{
    return w->size + WIDGET_USED + (int)WIDGET_A;
}

int widget_unused(widget_t *w)
{
    return w->size;
}

int widget_only_tested(widget_t *w)
{
    return w->size;
}

int widget_untested(widget_t *w)
{
    int spare = 1; /* a local variable named like a field is not a use of the field */
    char *p = malloc(10);
    char buffer[8];
    strcpy(buffer, "x");  /* "strcpy(" inside a string below must not count */
    /* int old = compute(3); */
    const char *text = "sprintf(not a call)";
    (void)text;
    // TODO: tidy
    p[0] = buffer[0];
    return w->size + WIDGET_B;
}
"""

MAIN = """\
#include "widget.h"
int main(void)
{
    widget_t w = {1, 0};
    return widget_used(&w) + widget_untested(&w);
}
"""

TEST = """\
#include "widget.h"
#define CHECK(x) ((void)(x))

static void test_good(void)
{
    widget_t w = {1, 0};
    CHECK(widget_only_tested(&w) == 1);
}

static void test_forgotten(void)
{
    widget_t w = {1, 0};
    CHECK(widget_only_tested(&w) == 1);
}

static void test_empty(void)
{
}

int main(void)
{
    test_good();
    test_empty();
    return 0;
}
"""


@pytest.fixture()
def repo(tmp_path: Path) -> Path:
    for rel, text in {
        "src/include/widget.h": HEADER,
        "src/widget.c": SOURCE,
        "src/main.c": MAIN,
        "src/vendor/lib.c": "int vendor_unused(void) { return strcpy(0, 0); }\n",
        "tests/test_widget.c": TEST,
        "tests/manual/probe.c": "int probe_unused(void) { return 0; }\n",
        "CMakeLists.txt": "add_executable(other tests/other.c)\n",
    }.items():
        path = tmp_path / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
    return tmp_path


def run_scan(root: Path, *argv: str) -> dict:
    args = audit_scan.argparse.Namespace(all=False, paths=None, last=None, since=None)
    for key, value in zip(argv[::2], argv[1::2], strict=False):
        setattr(args, key, value)
    description, files = audit_scan.resolve_scope(root, args)
    return audit_scan.scan(root, description, files)


def names(items: list[dict]) -> set[str]:
    return {i["name"] for i in items}


def kinds(report: dict) -> set[str]:
    return {f["kind"] for f in report["findings"]}


def test_scope_all_skips_vendor_and_manual_tools(repo: Path) -> None:
    report = run_scan(repo, "all", True)
    assert "src/widget.c" in report["files"]
    assert not any("vendor" in f or "manual" in f for f in report["files"])


def test_unused_symbols_are_found(repo: Path) -> None:
    unused = names(run_scan(repo, "all", True)["symbols"]["unused"])
    assert {"helper_dead", "WIDGET_UNUSED", "spare"} <= unused
    assert "widget_used" not in unused
    assert "WIDGET_USED" not in unused  # used in the source
    assert "WIDGET_A" not in unused and "WIDGET_B" not in unused
    assert "vendor_unused" not in unused and "probe_unused" not in unused


def test_test_only_and_untested_public_functions(repo: Path) -> None:
    symbols = run_scan(repo, "all", True)["symbols"]
    assert "widget_unused" in names(symbols["unused"])  # referenced nowhere
    assert "widget_only_tested" in names(symbols["test_only"])
    assert "widget_untested" in names(symbols["untested_public"])
    assert "widget_used" in names(symbols["untested_public"])
    assert "widget_only_tested" not in names(symbols["untested_public"])


def test_forbidden_calls_ignore_strings_and_comments(repo: Path) -> None:
    findings = run_scan(repo, "all", True)["findings"]
    forbidden = [f["detail"] for f in findings if f["kind"] == "forbidden-call"]
    assert forbidden == ["strcpy()"]  # the sprintf in the string literal is ignored


def test_alloc_commented_code_and_todo(repo: Path) -> None:
    report = run_scan(repo, "all", True)
    assert {"unchecked-alloc", "commented-out-code", "todo"} <= kinds(report)


def test_test_file_problems(repo: Path) -> None:
    findings = run_scan(repo, "all", True)["findings"]
    by_kind = {f["kind"]: f["detail"] for f in findings if f["file"].startswith("tests/")}
    assert "test_forgotten" in by_kind["test-never-called"]
    assert "test_empty" in by_kind["test-without-checks"]
    assert "test-not-registered" in by_kind


def test_module_without_test(repo: Path) -> None:
    (repo / "src/lonely.c").write_text("int lonely(void) { return 0; }\n", encoding="utf-8")
    missing = run_scan(repo, "all", True)["modules_without_tests"]
    assert [m["file"] for m in missing] == ["src/lonely.c"]


def test_long_function_is_reported(repo: Path) -> None:
    body = "\n".join("    x++;" for _ in range(70))
    (repo / "src/long.c").write_text(f"int big(int x)\n{{\n{body}\n    return x;\n}}\n", encoding="utf-8")
    findings = run_scan(repo, "all", True)["findings"]
    assert any(f["kind"] == "long-function" and "big()" in f["detail"] for f in findings)


def test_paths_scope_limits_the_report_but_not_the_references(repo: Path) -> None:
    report = run_scan(repo, "paths", ["src/include/widget.h"])
    assert report["files"] == ["src/include/widget.h"]
    unused = names(report["symbols"]["unused"])
    assert "WIDGET_UNUSED" in unused
    assert "helper_dead" not in unused  # defined outside the scope
    assert "widget_used" not in unused  # still referenced from the other files


def test_git_scopes(repo: Path) -> None:
    def git(*args: str) -> None:
        subprocess.run(["git", *args], cwd=repo, check=True, capture_output=True)  # noqa: S603, S607

    git("init", "-q")
    git("config", "user.email", "t@example.com")
    git("config", "user.name", "t")
    git("add", ".")
    git("commit", "-q", "-m", "first")
    assert run_scan(repo)["files"] == []  # clean tree: nothing uncommitted
    (repo / "src/widget.c").write_text(SOURCE + "\n", encoding="utf-8")
    (repo / "src/new.c").write_text("int fresh(void) { return 1; }\n", encoding="utf-8")
    assert run_scan(repo)["files"] == ["src/new.c", "src/widget.c"]
    (repo / "src/new.c").unlink()
    git("add", ".")
    git("commit", "-q", "-m", "second")
    assert run_scan(repo, "last", 1)["files"] == ["src/widget.c"]
    assert run_scan(repo, "since", "HEAD~1")["files"] == ["src/widget.c"]
    assert run_scan(repo, "last", 0)["files"] == []


def test_the_real_project_can_be_scanned() -> None:
    root = Path(__file__).resolve().parent.parent
    report = run_scan(root, "all", True)
    assert report["files"]
    assert "forbidden-call" not in kinds(report)  # AGENTS.md rule 11
