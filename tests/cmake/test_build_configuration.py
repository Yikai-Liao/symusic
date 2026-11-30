"""Validate 0.7 CMake configuration, presets, IPO, install defaults, and offline deps."""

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

    def configure(enabled: bool) -> list[str]:
        build_dir = tmp_path / ("ipo_on" if enabled else "ipo_off")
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
            ],
            capture_output=True,
            text=True,
        )
        if enabled and result.returncode != 0:
            pytest.skip("Host compiler cannot enable IPO")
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

    parent_src = tmp_path / "parent"
    parent_src.mkdir()
    (parent_src / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.21)\n"
        "project(embed_parent LANGUAGES CXX)\n"
        f'add_subdirectory("{root.as_posix()}" symusic)\n'
    )
    parent_build = tmp_path / "parent_build"
    subprocess.run(
        [
            "cmake",
            "-S",
            str(parent_src),
            "-B",
            str(parent_build),
            "-DFETCHCONTENT_FULLY_DISCONNECTED=ON",
        ],
        check=True,
        capture_output=True,
        text=True,
    )
    assert "SYMUSIC_INSTALL:BOOL=OFF" in (parent_build / "CMakeCache.txt").read_text()


@pytest.mark.skipif(shutil.which("cmake") is None, reason="Preset checks need CMake")
def test_cmake_presets_listed() -> None:
    root = Path(__file__).resolve().parents[2]
    result = subprocess.run(
        ["cmake", "--list-presets"],
        cwd=root,
        check=True,
        capture_output=True,
        text=True,
    )
    for preset in ("dev", "debug", "asan-ubsan", "coverage", "release", "wasm"):
        assert f'"{preset}"' in result.stdout
