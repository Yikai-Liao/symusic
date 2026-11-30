"""Minimal pure-MIT 0.7 CLI for symusic (click-based, plain-text & JSON).

Ships ``symusic skill show|path|install`` and ``symusic version [--json]``.
Imported lazily via ``[project.scripts] symusic = "symusic._cli:main"`` so
``import symusic`` pays zero CLI startup cost.
"""

from __future__ import annotations

import importlib.util
import json
import sys
from pathlib import Path
from typing import Any

import click

from . import __version__, get_include
from . import skill as _skill

JSON_SCHEMA_VERSION = 1
C_ABI_VERSION = 1

EXIT_OK = 0
EXIT_INTERNAL = 1
EXIT_USAGE = 2
EXIT_IO = 4


_TARGETS = {
    agent: Path(f".{agent}/skills") for agent in ("agents", "claude", "codex", "cursor")
}
_TARGETS["project"] = Path("skills")


def _emit_error(code: str, message: str, *, as_json: bool = False) -> None:
    payload = {"schemaVersion": JSON_SCHEMA_VERSION, "code": code, "message": message}
    click.echo(json.dumps(payload) if as_json else f"error: {message}", err=True)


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
        "version": __version__,
        "python": py_ver,
        "cAbiVersion": C_ABI_VERSION,
        "backends": {
            "fluidsynth": _backend_available("symusic_fluidsynth"),
            "abc": _backend_available("symusic_abc"),
        },
        "includeDir": get_include(),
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
        text = (_skill.path() / "SKILL.md").read_text(encoding="utf-8")
    except OSError as error:
        _emit_error("IO_ERROR", str(error))
        raise SystemExit(EXIT_IO) from error
    click.echo(text, nl=False, color=False)


@skill_group.command("path")
def skill_path_cmd() -> None:
    """Print the installed skills/symusic/ directory path."""
    try:
        skill_dir = _skill.path()
    except OSError as error:
        _emit_error("IO_ERROR", str(error))
        raise SystemExit(EXIT_IO) from error
    click.echo(str(skill_dir), color=False)


@skill_group.command("install")
@click.option(
    "--target",
    type=click.Choice(list(_TARGETS), case_sensitive=True),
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
        if target == "project" and global_install:
            msg = "Target 'project' cannot be combined with --global"
            raise ValueError(msg)
        base = Path.home() if global_install else Path.cwd()
        destination = _skill.install(base / _TARGETS[target], force=force)
    except (ValueError, FileExistsError) as error:
        _emit_error("USAGE", str(error))
        raise SystemExit(EXIT_USAGE) from error
    except OSError as error:
        _emit_error("IO_ERROR", str(error))
        raise SystemExit(EXIT_IO) from error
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
        _emit_error("USAGE", exc.format_message(), as_json=as_json)
        return EXIT_USAGE
    except Exception as exc:
        _emit_error("INTERNAL", str(exc), as_json=as_json)
        return EXIT_INTERNAL
    return EXIT_OK
