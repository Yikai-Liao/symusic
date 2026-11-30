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

__all__ = ["install", "path"]


def path() -> Path:
    """Return the bundled skill directory, the one that holds ``SKILL.md``."""
    directory = Path(__file__).resolve().parent / "skills" / "symusic"
    if not (directory / "SKILL.md").is_file():
        msg = f"The symusic skill is not installed at {directory}; reinstall symusic"
        raise FileNotFoundError(msg)
    return directory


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
