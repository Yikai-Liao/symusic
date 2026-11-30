"""Minimal pure-MIT 0.7 CLI for symusic (click-based, plain-text & JSON).

Ships ``symusic skill show|path|install`` and ``symusic version [--json]``.
Imported lazily via ``[project.scripts] symusic = "symusic._cli:main"`` so
``import symusic`` pays zero CLI startup cost.
"""

from __future__ import annotations

import importlib
import importlib.metadata
import importlib.util
import json
import sys
from pathlib import Path
from typing import Any

import click

from . import skill as _skill

__all__ = [
    "C_ABI_VERSION",
    "EXIT_INTERNAL",
    "EXIT_IO",
    "EXIT_OK",
    "EXIT_USAGE",
    "JSON_SCHEMA_VERSION",
    "cli",
    "main",
]

JSON_SCHEMA_VERSION = 1
C_ABI_VERSION = 1

EXIT_OK = 0
EXIT_INTERNAL = 1
EXIT_USAGE = 2
EXIT_IO = 4


def _emit_error(
    code: str, message: str, *, as_json: bool = False, exit_code: int
) -> None:
    if as_json:
        payload = {
            "schemaVersion": JSON_SCHEMA_VERSION,
            "code": code,
            "message": message,
        }
        click.echo(json.dumps(payload), err=True, color=False)
    else:
        click.echo(f"error: {message}", err=True, color=False)
    raise SystemExit(exit_code)


def _resolve_version() -> str:
    try:
        pkg = importlib.import_module("symusic")
        ver = getattr(pkg, "__version__", None)
        if isinstance(ver, str) and ver:
            return ver
    except Exception:
        pass
    try:
        return importlib.metadata.version("symusic")
    except importlib.metadata.PackageNotFoundError:
        return "0.7.0"


def _resolve_include_dir() -> str:
    try:
        pkg = importlib.import_module("symusic")
        get_include = getattr(pkg, "get_include", None)
        if callable(get_include):
            return str(Path(get_include()).resolve())
    except Exception:
        pass
    here = Path(__file__).resolve()
    candidates = [
        here.parent / "include",
        *(parent / "include" for parent in here.parents),
    ]
    for candidate in candidates:
        if (candidate / "symusic" / "c_score_abi.h").is_file():
            return str(candidate.resolve())
    return str((here.parent / "include").resolve())


def _backend_available(module_name: str) -> bool:
    try:
        return importlib.util.find_spec(module_name) is not None
    except (ImportError, ValueError):
        return False


def _version_payload() -> dict[str, Any]:
    py_ver = (
        f"{sys.version_info.major}.{sys.version_info.minor}.{sys.version_info.micro}"
    )
    return {
        "schemaVersion": JSON_SCHEMA_VERSION,
        "version": _resolve_version(),
        "python": py_ver,
        "cAbiVersion": C_ABI_VERSION,
        "backends": {
            "fluidsynth": _backend_available("symusic_fluidsynth"),
            "abc": _backend_available("symusic_abc"),
        },
        "includeDir": _resolve_include_dir(),
    }


@click.group(
    name="symusic",
    context_settings={"help_option_names": ["-h", "--help"]},
)
def cli() -> None:
    """symusic command-line interface."""


@cli.command("version")
@click.option("--json", "as_json", is_flag=True, help="Emit version info as JSON.")
def version_cmd(as_json: bool) -> None:
    """Print symusic version, available optional backends, and C ABI include path."""
    payload = _version_payload()
    if as_json:
        click.echo(json.dumps(payload), color=False)
        return
    backends = payload["backends"]
    click.echo(f"symusic {payload['version']}", color=False)
    click.echo(f"python: {payload['python']}", color=False)
    click.echo(f"c_abi: v{payload['cAbiVersion']}", color=False)
    click.echo(
        f"fluidsynth: {'available' if backends['fluidsynth'] else 'not installed'}",
        color=False,
    )
    click.echo(
        f"abc: {'available' if backends['abc'] else 'not installed'}",
        color=False,
    )
    click.echo(f"include: {payload['includeDir']}", color=False)


@cli.group("skill")
def skill_group() -> None:
    """Inspect or install the bundled symusic AI agent skill."""


@skill_group.command("show")
def skill_show_cmd() -> None:
    """Print the bundled SKILL.md guide to stdout."""
    try:
        text = _skill.read_skill()
    except OSError as error:
        _emit_error("IO_ERROR", str(error), exit_code=EXIT_IO)
    click.echo(text, nl=False, color=False)


@skill_group.command("path")
def skill_path_cmd() -> None:
    """Print the installed skills/symusic/ directory path."""
    try:
        skill_dir = _skill.path()
    except OSError as error:
        _emit_error("IO_ERROR", str(error), exit_code=EXIT_IO)
    click.echo(str(skill_dir), color=False)


@skill_group.command("install")
@click.option(
    "--target",
    type=click.Choice(_skill.SKILL_TARGETS, case_sensitive=True),
    default="agents",
    show_default=True,
    help="Target agent directory layout.",
)
@click.option(
    "--global",
    "global_install",
    is_flag=True,
    help="Install into the user home directory instead of the current working directory.",
)
@click.option(
    "--force",
    is_flag=True,
    help="Replace an existing destination file, symlink, or directory.",
)
def skill_install_cmd(target: str, global_install: bool, force: bool) -> None:
    """Copy the bundled skill directory into an agent skills folder."""
    try:
        destination = _skill.install_for_target(
            target, global_install=global_install, force=force
        )
    except ValueError as error:
        _emit_error("USAGE", str(error), exit_code=EXIT_USAGE)
    except FileExistsError as error:
        _emit_error("USAGE", str(error), exit_code=EXIT_USAGE)
    except OSError as error:
        _emit_error("IO_ERROR", str(error), exit_code=EXIT_IO)
    click.echo(str(destination), color=False)


def main(argv: list[str] | None = None) -> int:
    """Entry point for the ``symusic`` console script."""
    args = list(sys.argv[1:] if argv is None else argv)
    as_json = "--json" in args
    try:
        cli.main(args=args, prog_name="symusic", standalone_mode=False)
    except SystemExit as exc:
        code = exc.code
        if code is None:
            return EXIT_OK
        if isinstance(code, int):
            return code
        return EXIT_INTERNAL
    except click.ClickException as exc:
        if as_json:
            payload = {
                "schemaVersion": JSON_SCHEMA_VERSION,
                "code": "USAGE",
                "message": exc.format_message(),
            }
            click.echo(json.dumps(payload), err=True, color=False)
        else:
            click.echo(f"error: {exc.format_message()}", err=True, color=False)
        return EXIT_USAGE
    except Exception as exc:
        if as_json:
            payload = {
                "schemaVersion": JSON_SCHEMA_VERSION,
                "code": "INTERNAL",
                "message": str(exc),
            }
            click.echo(json.dumps(payload), err=True, color=False)
        else:
            click.echo(f"error: {exc}", err=True, color=False)
        return EXIT_INTERNAL
    return EXIT_OK


if __name__ == "__main__":
    sys.exit(main())
