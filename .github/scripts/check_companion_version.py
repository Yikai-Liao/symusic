"""Verify that a companion release tag matches the package's declared versions.

Usage:
    python .github/scripts/check_companion_version.py <package> <tag>

Checks that:
1. <tag> starts with "<package>-v".
2. packages/<package>/pyproject.toml version matches the tag version exactly.
3. The package's __init__.py __version__ matches the tag version exactly.
4. packages/<package>/CMakeLists.txt project(... VERSION ...) matches the
   leading numeric X.Y.Z release segment (CMake rejects PEP 440 pre-release
   suffixes such as rc1).
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]

PACKAGE_MODULES: dict[str, str] = {
    "symusic-abc": "src/symusic_abc/__init__.py",
    "symusic-fluidsynth": "python/symusic_fluidsynth/__init__.py",
}


def _extract_single(pattern: str, text: str, label: str) -> str:
    match = re.search(pattern, text, re.MULTILINE | re.DOTALL)
    if not match:
        msg = f"Could not find {label}"
        raise ValueError(msg)
    return match.group(1)


def _numeric_base(version: str) -> str:
    match = re.match(r"^(\d+(?:\.\d+){1,3})", version)
    if not match:
        msg = f"Version {version!r} does not start with a numeric release segment"
        raise ValueError(msg)
    return match.group(1)


def verify(package: str, tag: str, repo_root: Path = REPO_ROOT) -> str:
    if package not in PACKAGE_MODULES:
        msg = f"Unknown companion package {package!r}; expected one of {sorted(PACKAGE_MODULES)}"
        raise ValueError(msg)
    prefix = f"{package}-v"
    if not tag.startswith(prefix):
        msg = f"Release tag {tag!r} must start with {prefix!r}"
        raise ValueError(msg)
    expected = tag[len(prefix) :]
    if not expected:
        msg = f"Release tag {tag!r} has an empty version suffix"
        raise ValueError(msg)

    pkg_dir = repo_root / "packages" / package
    pyproject_ver = _extract_single(
        r'^version\s*=\s*"([^"]+)"',
        (pkg_dir / "pyproject.toml").read_text(encoding="utf-8"),
        f"{package} pyproject.toml version",
    )
    init_ver = _extract_single(
        r'^__version__\s*=\s*"([^"]+)"',
        (pkg_dir / PACKAGE_MODULES[package]).read_text(encoding="utf-8"),
        f"{package} __init__.py __version__",
    )
    cmake_ver = _extract_single(
        r"project\([^)]*\bVERSION\s+([0-9]+(?:\.[0-9]+){1,3})",
        (pkg_dir / "CMakeLists.txt").read_text(encoding="utf-8"),
        f"{package} CMakeLists.txt project VERSION",
    )

    expected_base = _numeric_base(expected)
    mismatches: list[str] = []
    if pyproject_ver != expected:
        mismatches.append(f"pyproject.toml={pyproject_ver!r} != {expected!r}")
    if init_ver != expected:
        mismatches.append(f"__init__.py={init_ver!r} != {expected!r}")
    if cmake_ver != expected_base:
        mismatches.append(
            f"CMakeLists.txt={cmake_ver!r} != base {expected_base!r} of {expected!r}"
        )
    if mismatches:
        msg = f"Version mismatch for {package} tag {tag!r}: " + "; ".join(mismatches)
        raise ValueError(msg)
    return expected


def main(argv: list[str]) -> int:
    if len(argv) != 3:
        print(
            "Usage: check_companion_version.py <package> <tag>",
            file=sys.stderr,
        )
        return 2
    try:
        version = verify(argv[1], argv[2])
    except (OSError, ValueError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    print(f"Verified {argv[1]} release tag {argv[2]} (version {version})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
