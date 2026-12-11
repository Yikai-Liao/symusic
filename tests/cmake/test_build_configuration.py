"""Validate 0.7 CMake configuration, IPO and the top-level install default."""

from __future__ import annotations

import json
import shutil
import subprocess
import sys
from pathlib import Path

import pytest


@pytest.mark.skipif(
    sys.platform != "linux" or shutil.which("cmake") is None,
    reason="Compile-command checks run on Linux with CMake installed",
)
def test_core_ipo(tmp_path: Path) -> None:
    root = Path(__file__).resolve().parents[2]

    def configure(enabled: bool, *extra_args: str) -> list[str]:
        build_dir = tmp_path / (
            "bad_compiler" if extra_args else "ipo_on" if enabled else "ipo_off"
        )
        result = subprocess.run(
            [
                "cmake",
                "-S",
                str(root),
                "-B",
                str(build_dir),
                "-DCMAKE_BUILD_TYPE=Release",
                "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                f"-DCMAKE_INTERPROCEDURAL_OPTIMIZATION={'ON' if enabled else 'OFF'}",
                "-DFETCHCONTENT_FULLY_DISCONNECTED=ON",
                *extra_args,
            ],
            capture_output=True,
            text=True,
        )
        assert result.returncode == 0, result.stdout + result.stderr
        entries = json.loads((build_dir / "compile_commands.json").read_text())
        return [
            entry["command"]
            for entry in entries
            if Path(entry["file"]).is_relative_to(root / "src")
        ]

    core_on = configure(True)
    assert core_on
    assert all("-flto" in cmd for cmd in core_on)

    try:
        with pytest.raises(AssertionError, match="CMAKE_CXX_COMPILER"):
            configure(True, "-DCMAKE_CXX_COMPILER=nonexistent-ipo-test-compiler")
    except pytest.skip.Exception:
        pytest.fail("Invalid compiler configuration was classified as unsupported IPO")

    core_off = configure(False)
    assert core_off
    assert all("-flto" not in cmd for cmd in core_off)


@pytest.mark.skipif(shutil.which("cmake") is None, reason="Configure checks need CMake")
def test_install_option_defaults(tmp_path: Path) -> None:
    root = Path(__file__).resolve().parents[2]

    top_build = tmp_path / "top"
    subprocess.run(
        [
            "cmake",
            "-S",
            str(root),
            "-B",
            str(top_build),
            "-DFETCHCONTENT_FULLY_DISCONNECTED=ON",
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    assert "SYMUSIC_INSTALL:BOOL=ON" in (top_build / "CMakeCache.txt").read_text()
