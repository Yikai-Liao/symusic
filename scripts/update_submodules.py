"""Check out every submodule at its pinned commit as a depth-1 snapshot.

Run from anywhere inside a clone or a linked worktree, after cloning and after
pulling a change to a submodule pin.

In a linked worktree, a top-level submodule whose clone in the main checkout
has full history borrows that clone's objects (`git submodule update
--reference`), so it needs no download. The worktree then depends on the main
checkout's clone under `.git/modules/`: deleting that clone breaks the
worktree's submodule. Git refuses shallow clones as references, so submodules
the main checkout holds as snapshots are downloaded instead.
"""

from __future__ import annotations

import subprocess
from pathlib import Path


def git(*args: str, cwd: Path | None = None) -> str:
    return subprocess.run(
        ["git", *args], cwd=cwd, check=True, capture_output=True, text=True
    ).stdout.strip()


def submodules(root: Path) -> list[tuple[str, str]]:
    """Return (name, path) pairs from `.gitmodules`."""
    lines = git(
        "config",
        "-f",
        ".gitmodules",
        "--get-regexp",
        r"^submodule\..*\.path$",
        cwd=root,
    ).splitlines()
    pairs = []
    for line in lines:
        key, path = line.split(maxsplit=1)
        pairs.append((key.removeprefix("submodule.").removesuffix(".path"), path))
    return pairs


def full_clone(git_dir: Path) -> bool:
    return (
        git_dir.is_dir()
        and git("rev-parse", "--is-shallow-repository", cwd=git_dir) == "false"
    )


def main() -> None:
    root = Path(git("rev-parse", "--show-toplevel"))
    git_dir = Path(git("rev-parse", "--path-format=absolute", "--git-dir", cwd=root))
    common_dir = Path(
        git("rev-parse", "--path-format=absolute", "--git-common-dir", cwd=root)
    )
    linked_worktree = git_dir != common_dir

    for name, path in submodules(root):
        command = ["git", "submodule", "update", "--init", "--depth", "1"]
        # Submodule clones live under `modules/<name>`, not `modules/<path>`.
        reference = common_dir / "modules" / name
        if linked_worktree and full_clone(reference):
            command += ["--reference", str(reference)]
        subprocess.run([*command, "--", path], cwd=root, check=True)
        subprocess.run(
            ["git", "submodule", "update", "--init", "--recursive", "--depth", "1"],
            cwd=root / path,
            check=True,
        )


if __name__ == "__main__":
    main()
