"""POSIX runner (clang) for the core mutants defined in tests/mutation/mutate.py.

Run from the repository root on macOS or Linux:

    python3 -B tests/mutation/mutate_posix.py [id-prefix ...]

The mutants are read from mutate.py (the Windows harness, which uses cl). Audio mutants (audio.c) are
skipped: they need the miniaudio and asset libraries of build/. Working copies go to tmp/mutation_posix/.
"""
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

src = Path("tests/mutation/mutate.py").read_text(encoding="utf-8")
assert src.rstrip().endswith("main()")
src = src.rstrip()[: -len("main()")]
ns = {"__name__": "mutate_posix"}
exec(compile(src, "mutate.py", "exec"), ns)  # noqa: S102 (our own file, main() call removed)
M, CORE, TESTS, owner = ns["M"], ns["CORE"], ns["TESTS"], ns["owner"]
ROOT = Path.cwd()
WORK = ROOT / "tmp" / "mutation_posix"


def run(cmd, cwd, timeout=120):
    # Fixed tool names and paths of this repository: no untrusted input.
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout)  # noqa: S603


def one(mutant):
    mid, fname, old, new = mutant
    w = WORK / mid
    if w.exists():
        shutil.rmtree(w)
    (w / "src").mkdir(parents=True)
    shutil.copytree(ROOT / "src" / "include", w / "src" / "include")
    for c in CORE:
        shutil.copy(ROOT / "src" / c, w / "src" / c)
    shutil.copytree(ROOT / "tests", w / "tests", ignore=shutil.ignore_patterns("mutation", "manual", "__pycache__"))
    if fname:
        target = w / "src" / fname
        if not target.exists():
            target = w / "src" / "include" / fname
        text = target.read_bytes().decode("utf-8").replace("\r\n", "\n")
        if text.count(old) != 1:
            return mid, {"error": f"pattern count {text.count(old)}"}
        target.write_text(text.replace(old, new), encoding="utf-8")
    objs = []
    for c in CORE:
        r = run(["clang", "-std=c11", "-w", "-O1", "-Isrc/include", "-c", f"src/{c}", "-o", f"{c}.o"], w)
        if r.returncode:
            return mid, {"error": "compile " + c + ": " + r.stderr[-200:]}
        objs.append(f"{c}.o")
    killers = []
    for t in TESTS:
        r = run(["clang", "-std=c11", "-w", "-O1", "-Isrc/include", f"tests/{t}.c", *objs, "-lm", "-o", t], w)
        if r.returncode:
            return mid, {"error": "link/compile " + t + ": " + r.stderr[-200:]}
        try:
            p = run([f"./{t}"], w, timeout=60)
        except subprocess.TimeoutExpired:
            killers.append(f"{t}:<timeout>")
            continue
        found = False
        for mo in re.finditer(r"FAIL (\S+?):(\d+):", p.stderr):
            if Path(mo.group(1)).name == f"{t}.c":
                killers.append(owner(t, int(mo.group(2))))
                found = True
        if p.returncode != 0 and not found:
            killers.append(f"{t}:<crash>")
    return mid, {"killers": sorted(set(killers))}


only = sys.argv[1:]
mutants = [x for x in M if x[1] != "audio.c" and (not only or any(x[0].startswith(o) for o in only))]
mid, res = one(("_baseline", None, "", ""))
print("baseline killers (must be empty):", res, flush=True)
with ThreadPoolExecutor(max_workers=8) as pool:
    for mid, res in pool.map(one, mutants):
        tag = "ERROR " + res["error"] if "error" in res else ("killed" if res["killers"] else "SURVIVED")
        print(f"{mid:34s} {tag}", flush=True)
        shutil.rmtree(WORK / mid, ignore_errors=True)
