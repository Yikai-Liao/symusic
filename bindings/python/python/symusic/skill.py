"""Locate, read, or install the symusic agent skill bundled with the package.

The skill is the user guide written for coding agents: ``SKILL.md`` and the
pages under ``references/``. From the command line::

    python -m symusic.skill path
    python -m symusic.skill install ~/.claude/skills

``install`` copies the skill to ``DIR/symusic``.
"""

from __future__ import annotations

import argparse
import shutil
import sys
from pathlib import Path
from typing import TYPE_CHECKING

if TYPE_CHECKING:
    import os

__all__ = [
    "SKILL_TARGETS",
    "install",
    "install_for_target",
    "path",
    "read_skill",
    "resolve_install_destination",
]

SKILL_TARGETS: tuple[str, ...] = ("agents", "claude", "codex", "cursor", "project")

_TARGET_RELATIVE_DIRS: dict[str, Path] = {
    "agents": Path(".agents") / "skills" / "symusic",
    "claude": Path(".claude") / "skills" / "symusic",
    "codex": Path(".codex") / "skills" / "symusic",
    "cursor": Path(".cursor") / "skills" / "symusic",
    "project": Path("skills") / "symusic",
}


def path() -> Path:
    """Return the bundled skill directory, the one that holds ``SKILL.md``."""
    here = Path(__file__).resolve()
    candidates = [
        here.parent / "skills" / "symusic",
        *(parent / "skills" / "symusic" for parent in here.parents),
    ]
    for candidate in candidates:
        if (candidate / "SKILL.md").is_file():
            return candidate
    expected = here.parent / "skills" / "symusic"
    msg = f"The symusic skill is not installed at {expected}; reinstall symusic"
    raise FileNotFoundError(msg)


def read_skill() -> str:
    """Read and return the bundled ``SKILL.md`` contents as UTF-8 text."""
    return (path() / "SKILL.md").read_text(encoding="utf-8")


def resolve_install_destination(
    target: str = "agents",
    *,
    global_install: bool = False,
    cwd: os.PathLike[str] | str | None = None,
) -> Path:
    """Resolve the destination directory for a named agent skill target.

    Project-scoped installs always resolve relative to ``cwd`` (never walking
    up for ``.git`` or ``pyproject.toml``). ``target="project"`` cannot be
    combined with ``global_install=True``.
    """
    if target not in _TARGET_RELATIVE_DIRS:
        valid = ", ".join(SKILL_TARGETS)
        msg = f"Unknown skill target {target!r}; expected one of: {valid}"
        raise ValueError(msg)
    if target == "project" and global_install:
        msg = "Target 'project' cannot be combined with --global"
        raise ValueError(msg)

    base = (
        Path.home()
        if global_install
        else (Path(cwd) if cwd is not None else Path.cwd())
    )
    return base / _TARGET_RELATIVE_DIRS[target]


def _copy_skill_to(destination: Path, *, force: bool) -> Path:
    source = path()
    if destination.exists() or destination.is_symlink():
        if not force:
            msg = f"{destination} exists; pass force=True to replace it"
            raise FileExistsError(msg)
        if destination.resolve() == source.resolve():
            msg = f"Refusing to overwrite bundled skill source directory {source}"
            raise ValueError(msg)
        if destination.is_dir() and not destination.is_symlink():
            shutil.rmtree(destination)
        else:
            destination.unlink()
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(source, destination)
    return destination


def install(directory: str | os.PathLike[str], force: bool = False) -> Path:
    """Copy the skill to ``directory/symusic`` and return that path.

    An existing ``directory/symusic`` (file, symlink, or directory) raises
    ``FileExistsError`` unless ``force`` is true, in which case it is replaced.
    """
    destination = Path(directory).expanduser() / "symusic"
    return _copy_skill_to(destination, force=force)


def install_for_target(
    target: str = "agents",
    *,
    global_install: bool = False,
    force: bool = False,
    cwd: os.PathLike[str] | str | None = None,
) -> Path:
    """Install the bundled skill into a named agent target directory."""
    destination = resolve_install_destination(
        target, global_install=global_install, cwd=cwd
    )
    return _copy_skill_to(destination, force=force)


def main(argv: list[str] | None = None) -> int:
    """Entry point for ``python -m symusic.skill``."""
    parser = argparse.ArgumentParser(
        prog="python -m symusic.skill",
        description="Locate or install the symusic agent skill.",
    )
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("path", help="print the bundled skill directory")
    install_parser = commands.add_parser(
        "install", help="copy the skill to DIR/symusic"
    )
    install_parser.add_argument(
        "directory", metavar="DIR", help="skills directory of the agent"
    )
    install_parser.add_argument(
        "--force", action="store_true", help="replace an existing copy"
    )
    args = parser.parse_args(argv)
    try:
        if args.command == "path":
            print(path())
        else:
            print(install(args.directory, force=args.force))
    except (FileExistsError, FileNotFoundError, ValueError) as error:
        parser.exit(1, f"error: {error}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
