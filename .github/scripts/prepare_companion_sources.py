"""Prepare self-contained build trees for the companion packages.

Usage:
    python .github/scripts/prepare_companion_sources.py abc
    python .github/scripts/prepare_companion_sources.py fluidsynth [--cache-dir DIR]
    python .github/scripts/prepare_companion_sources.py clean

abc copies 3rdparty/abcmidi into packages/symusic-abc/third_party/abcmidi so
sdist and cibuildwheel builds are self-contained.

fluidsynth downloads and SHA-256-verifies the pinned FluidSynth 2.6.4, GCEM,
libsndfile 1.2.2, libogg, and libvorbis source archives and copies the minimal
symusic core and nanobind sources into
packages/symusic-fluidsynth/_build_vendor/ so cibuildwheel containers can
build bundled LGPL wheels without mounting the repository root.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import tarfile
import tempfile
import time
import urllib.error
import urllib.request
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
DOWNLOAD_RETRIES = 3


@dataclass(frozen=True)
class SourceArchive:
    name: str
    url: str
    sha256: str
    dest_rel: str


FLUIDSYNTH_ARCHIVES: tuple[SourceArchive, ...] = (
    SourceArchive(
        name="fluidsynth-2.6.4.tar.gz",
        url="https://github.com/FluidSynth/fluidsynth/archive/refs/tags/v2.6.4.tar.gz",
        sha256="ee31ce876b17ab2d0e65f8f53269e99994e9b0621bf870dfdd1d2da750a10f9f",
        dest_rel="vendor/fluidsynth",
    ),
    SourceArchive(
        name="gcem-1.18.0.tar.gz",
        url="https://github.com/kthohr/gcem/archive/refs/tags/v1.18.0.tar.gz",
        sha256="8e71a9f5b62956da6c409dda44b483f98c4a98ae72184f3aa4659ae5b3462e61",
        dest_rel="vendor/fluidsynth/gcem",
    ),
    SourceArchive(
        name="libsndfile-1.2.2.tar.xz",
        url="https://github.com/libsndfile/libsndfile/releases/download/1.2.2/libsndfile-1.2.2.tar.xz",
        sha256="3799ca9924d3125038880367bf1468e53a1b7e3686a934f098b7e1d286cdb80e",
        dest_rel="vendor/libsndfile",
    ),
    SourceArchive(
        name="libogg-1.3.6.tar.gz",
        url="https://github.com/xiph/ogg/archive/refs/tags/v1.3.6.tar.gz",
        sha256="95b643da661155d79db9de2fca55daed3a8d491039829def246aacb3d9201c81",
        dest_rel="vendor/ogg",
    ),
    SourceArchive(
        name="libvorbis-1.3.7.tar.gz",
        url="https://github.com/xiph/vorbis/archive/refs/tags/v1.3.7.tar.gz",
        sha256="270c76933d0934e42c5ee0a54a36280e2d87af1de3cc3e584806357e237afd13",
        dest_rel="vendor/vorbis",
    ),
)

SYMUSIC_CORE_ITEMS: tuple[str, ...] = (
    "CMakeLists.txt",
    "LICENSE",
    "bindings/python/python/symusic/__init__.py",
    "cmake",
    "include",
    "src",
    "3rdparty/fmt",
    "3rdparty/minimidi",
)


def _ignore_git(_directory: str, names: list[str]) -> set[str]:
    return {name for name in names if name in {".git", ".github", "__pycache__"}}


def _remove_path(path: Path) -> None:
    if path.is_symlink() or path.is_file():
        path.unlink()
    elif path.exists():
        shutil.rmtree(path)


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def download_archive(archive: SourceArchive, cache_dir: Path) -> Path:
    cache_dir.mkdir(parents=True, exist_ok=True)
    target = cache_dir / archive.name
    if target.is_file():
        if _sha256(target) == archive.sha256:
            return target
        target.unlink()

    req = urllib.request.Request(archive.url, headers={"User-Agent": "symusic-ci"})
    last_exc: Exception | None = None
    for attempt in range(1, DOWNLOAD_RETRIES + 1):
        fd, tmp_name = tempfile.mkstemp(
            dir=cache_dir, prefix=f".{archive.name}.", suffix=".part"
        )
        tmp = Path(tmp_name)
        try:
            with (
                urllib.request.urlopen(req, timeout=120) as resp,
                os.fdopen(fd, "wb") as out,
            ):
                shutil.copyfileobj(resp, out)
            actual = _sha256(tmp)
            if actual != archive.sha256:
                tmp.unlink(missing_ok=True)
                msg = (
                    f"SHA-256 mismatch for {archive.name}: "
                    f"expected {archive.sha256}, got {actual}"
                )
                raise RuntimeError(msg)
            tmp.replace(target)
            return target
        except (urllib.error.URLError, TimeoutError, OSError) as exc:
            tmp.unlink(missing_ok=True)
            last_exc = exc
            if attempt < DOWNLOAD_RETRIES:
                time.sleep(2**attempt)
        except Exception:
            tmp.unlink(missing_ok=True)
            raise

    msg = f"Failed to download {archive.name} after {DOWNLOAD_RETRIES} attempts: {last_exc}"
    raise RuntimeError(msg) from last_exc


def _safe_extract(tf: tarfile.TarFile, dest: Path) -> None:
    if hasattr(tarfile, "data_filter"):
        tf.extractall(dest, filter="data")
        return
    resolved_dest = dest.resolve()
    for member in tf.getmembers():
        if member.isdev() or member.isfifo():
            msg = f"Refusing special archive entry {member.name!r}"
            raise RuntimeError(msg)
        member_path = (resolved_dest / member.name).resolve()
        if not member_path.is_relative_to(resolved_dest):
            msg = f"Refusing path traversal entry {member.name!r}"
            raise RuntimeError(msg)
        if member.issym() or member.islnk():
            link_target = Path(member.linkname)
            if link_target.is_absolute():
                msg = f"Refusing absolute link target in {member.name!r}"
                raise RuntimeError(msg)
            target_base = member_path.parent if member.issym() else resolved_dest
            if not (target_base / link_target).resolve().is_relative_to(resolved_dest):
                msg = f"Refusing escaping link target in {member.name!r}"
                raise RuntimeError(msg)
    tf.extractall(dest)


def extract_strip_top(archive_path: Path, dest_dir: Path) -> None:
    _remove_path(dest_dir)
    staging = dest_dir.parent / f".extract-{dest_dir.name}"
    _remove_path(staging)
    staging.mkdir(parents=True, exist_ok=True)
    try:
        with tarfile.open(archive_path, "r:*") as tf:
            _safe_extract(tf, staging)
        entries = list(staging.iterdir())
        if len(entries) != 1 or not entries[0].is_dir():
            msg = (
                f"Expected single top-level directory in {archive_path.name}, "
                f"found {[entry.name for entry in entries]}"
            )
            raise RuntimeError(msg)
        dest_dir.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(str(entries[0]), str(dest_dir))
    finally:
        _remove_path(staging)


def copy_tree_clean(src: Path, dst: Path) -> None:
    _remove_path(dst)
    if src.is_dir():
        shutil.copytree(src, dst, ignore=_ignore_git)
    else:
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)


def prepare_abc(repo_root: Path = REPO_ROOT) -> Path:
    src = repo_root / "3rdparty" / "abcmidi"
    if not (src / "parseabc.c").is_file():
        msg = f"Missing abcmidi sources at {src}. Initialize submodules first."
        raise FileNotFoundError(msg)
    dest = repo_root / "packages" / "symusic-abc" / "third_party" / "abcmidi"
    copy_tree_clean(src, dest)
    return dest


def prepare_fluidsynth(
    cache_dir: Path,
    repo_root: Path = REPO_ROOT,
    *,
    stage_core: bool = True,
) -> Path:
    stage = repo_root / "packages" / "symusic-fluidsynth" / "_build_vendor"
    stage.mkdir(parents=True, exist_ok=True)

    for archive in FLUIDSYNTH_ARCHIVES:
        tarball = download_archive(archive, cache_dir)
        extract_strip_top(tarball, stage / archive.dest_rel)

    if stage_core:
        symusic_dst = stage / "symusic"
        _remove_path(symusic_dst)
        for rel in SYMUSIC_CORE_ITEMS:
            src = repo_root / rel
            if not src.exists():
                msg = f"Missing required symusic source path: {src}"
                raise FileNotFoundError(msg)
            copy_tree_clean(src, symusic_dst / rel)

        nanobind_src = repo_root / "3rdparty" / "nanobind"
        if not (nanobind_src / "CMakeLists.txt").is_file():
            msg = f"Missing nanobind sources at {nanobind_src}. Initialize submodules first."
            raise FileNotFoundError(msg)
        copy_tree_clean(nanobind_src, stage / "nanobind")

        ccache_installer = repo_root / ".github" / "scripts" / "install_ccache.sh"
        if ccache_installer.is_file():
            copy_tree_clean(ccache_installer, stage / "install_ccache.sh")

    return stage


def clean_staged(repo_root: Path = REPO_ROOT) -> None:
    for path in (
        repo_root / "packages" / "symusic-abc" / "third_party",
        repo_root / "packages" / "symusic-fluidsynth" / "_build_vendor",
    ):
        _remove_path(path)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("abc", help="Stage abcmidi sources into packages/symusic-abc")
    fs_parser = sub.add_parser(
        "fluidsynth",
        help="Stage bundled FluidSynth vendor, symusic core, and nanobind sources",
    )
    fs_parser.add_argument(
        "--cache-dir",
        type=Path,
        default=REPO_ROOT / ".cache" / "fluidsynth-vendor",
        help="Directory to cache downloaded vendor tarballs",
    )
    fs_parser.add_argument(
        "--vendor-only",
        action="store_true",
        help="Only stage FluidSynth/libsndfile/ogg/vorbis vendor sources",
    )
    sub.add_parser("clean", help="Remove staged companion build trees")

    args = parser.parse_args(argv)
    if args.command == "abc":
        dest = prepare_abc()
        print(f"Prepared symusic-abc sources at {dest}")
    elif args.command == "fluidsynth":
        dest = prepare_fluidsynth(args.cache_dir, stage_core=not args.vendor_only)
        print(f"Prepared symusic-fluidsynth sources at {dest}")
    elif args.command == "clean":
        clean_staged()
        print("Cleaned staged companion source trees")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
