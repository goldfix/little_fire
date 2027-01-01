#!/usr/bin/env python3
"""Prepare the little_fire release package for the platform this script runs on.

Steps: check the version and the tools, configure and build build/ in Release, run the tests
(unless --skip-tests), smoke-test the executable, zip it as little_fire-<version>-<platform>-<arch>.zip
inside build/package, and copy the zip to tmp/release/.

Windows: run from Git Bash or MSYS2 after `source py_env.sh active` (cl, cmake and ninja must be on PATH).
macOS: cmake, ninja, make and the Xcode command line tools must be on PATH (ninja is in .venv).

Usage, from the repository root:
    python -B .agents/skills/release-package/scripts/make_release.py 0.2.0
    python -B .agents/skills/release-package/scripts/make_release.py 0.2.0 --skip-tests

The version must match project(little_fire VERSION ...) in CMakeLists.txt.
Uses only the Python standard library. Does not commit, tag or push.
"""

import argparse
import hashlib
import platform
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path
from typing import NoReturn

ROOT = Path(__file__).resolve().parents[4]
BUILD = ROOT / "build"
PACKAGE_DIR = BUILD / "package"
RELEASE_DIR = ROOT / "tmp" / "release"
APP = "little_fire"
DOC_FILES = ["LICENSE"]
VERSION_PATTERN = re.compile(r"^\d+\.\d+\.\d+$")
CMAKE_VERSION_PATTERN = re.compile(r"project\(\s*little_fire\s+VERSION\s+(\d+\.\d+\.\d+)")
SMOKE_TIMEOUT_SECONDS = 20


def fail(message: str) -> NoReturn:
    print(f"\nERRORE: {message}", file=sys.stderr)
    sys.exit(1)


def step(message: str) -> None:
    print(f"\n==> {message}", flush=True)


def run(command: list[str]) -> None:
    print("$ " + " ".join(command), flush=True)
    result = subprocess.run(command, cwd=ROOT, check=False)  # noqa: S603 - fixed build commands, no untrusted input
    if result.returncode != 0:
        fail(f"il comando e' terminato con codice {result.returncode}: {command[0]}")


def platform_name() -> tuple[str, str]:
    machine = platform.machine().lower()
    if sys.platform == "win32":
        return "windows", {"amd64": "x64", "x86_64": "x64", "arm64": "arm64"}.get(machine, machine)
    if sys.platform == "darwin":
        return "macos", {"arm64": "arm64", "x86_64": "x86_64"}.get(machine, machine)
    fail(f"piattaforma non supportata: {sys.platform} (lo script funziona solo su Windows e macOS)")


def check_version(version: str) -> None:
    if not VERSION_PATTERN.match(version):
        fail(f"versione non valida '{version}': usa la forma MAJOR.MINOR.PATCH, ad esempio 0.2.0")
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    match = CMAKE_VERSION_PATTERN.search(text)
    if match is None:
        fail("project(little_fire VERSION ...) non trovato in CMakeLists.txt")
    if match.group(1) != version:
        fail(f"la versione {version} non coincide con project(VERSION {match.group(1)}) in CMakeLists.txt. Aggiorna CMakeLists.txt, poi rilancia.")


def check_tools(plat: str) -> None:
    needed = ["cmake", "ninja"] + (["make", "otool"] if plat == "macos" else ["cl"])
    missing = [tool for tool in needed if shutil.which(tool) is None]
    if missing:
        hint = " (su Git Bash o MSYS2: 'source py_env.sh active')" if plat == "windows" else ""
        fail("strumenti non trovati nel PATH: " + ", ".join(missing) + hint)


def warn_if_dirty() -> None:
    try:
        result = subprocess.run(["git", "status", "--porcelain"], cwd=ROOT, capture_output=True, text=True, check=False)  # noqa: S607 - fixed git command
    except FileNotFoundError:
        return
    if result.returncode == 0 and result.stdout.strip():
        count = len(result.stdout.strip().splitlines())
        print(f"ATTENZIONE: il repository ha {count} file modificati o non committati: il pacchetto li include.")


def check_executable(exe: Path, plat: str) -> None:
    result = subprocess.run(  # noqa: S603 - the built executable, fixed argument
        [str(exe), "--help"], capture_output=True, text=True, timeout=SMOKE_TIMEOUT_SECONDS, check=False
    )
    if result.returncode != 0 or not result.stdout.strip():
        fail(f"'{exe.name} --help' non funziona (codice {result.returncode})")
    print(f"{exe.name} --help: ok")
    if plat == "macos":
        otool = subprocess.run(["otool", "-L", str(exe)], capture_output=True, text=True, check=False)  # noqa: S603, S607 - fixed system tool
        if otool.returncode != 0:
            fail("otool -L non riesce a leggere l'eseguibile")
        external = [
            line.split(" (")[0].strip() for line in otool.stdout.splitlines()[1:] if line.strip() and not line.strip().startswith(("/usr/lib/", "/System/"))
        ]
        if external:
            fail("librerie non di sistema collegate: " + ", ".join(external))
        print("librerie collegate: solo di sistema")


def make_zip(exe: Path, name: str) -> Path:
    PACKAGE_DIR.mkdir(parents=True, exist_ok=True)
    zip_path = PACKAGE_DIR / f"{name}.zip"
    zip_path.unlink(missing_ok=True)
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as archive:
        for path in [exe] + [ROOT / doc for doc in DOC_FILES]:
            if not path.is_file():
                fail(f"file mancante per il pacchetto: {path}")
            archive.write(path, f"{name}/{path.name}")
    print(f"{zip_path.name} ({zip_path.stat().st_size / 1024:.0f} KiB)")
    return zip_path


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser(description="Prepare the little_fire release package for this platform.")
    parser.add_argument("version", help="package version, MAJOR.MINOR.PATCH (for example 0.2.0)")
    parser.add_argument("--skip-tests", action="store_true", help="do not run the CTest tests")
    args = parser.parse_args()

    plat, arch = platform_name()
    check_version(args.version)
    check_tools(plat)
    warn_if_dirty()
    name = f"{APP}-{args.version}-{plat}-{arch}"
    exe = BUILD / (APP + (".exe" if plat == "windows" else ""))

    step("Configurazione CMake in Release (build/)")
    run(["cmake", "-S", str(ROOT), "-B", str(BUILD), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"])

    step("Compilazione Release")
    run(["cmake", "--build", str(BUILD)])

    if args.skip_tests:
        step("Test saltati (--skip-tests)")
    else:
        step("Test (CTest)")
        run(["ctest", "--test-dir", str(BUILD), "--output-on-failure"])

    step("Controllo dell'eseguibile")
    if not exe.is_file():
        fail(f"eseguibile non trovato: {exe}")
    check_executable(exe, plat)

    step("Pacchetto zip")
    zip_path = make_zip(exe, name)

    step("Copia in tmp/release")
    RELEASE_DIR.mkdir(parents=True, exist_ok=True)
    target = RELEASE_DIR / zip_path.name
    shutil.copy2(zip_path, target)
    print(f"copiato: {target.relative_to(ROOT).as_posix()}")
    print(f"SHA-256: {sha256(target)}")
    print(f"\nPacchetto pronto: {target.relative_to(ROOT).as_posix()}")


if __name__ == "__main__":
    main()
