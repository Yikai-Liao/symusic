"""Locate, SHA-384 verify, and atomically download curated SoundFonts.

Uses only the Python standard library (``urllib.request``, ``hashlib``, ``json``)
plus ``platformdirs`` for the default user cache directory. Emits no progress
bars or ANSI terminal redraws.
"""

from __future__ import annotations

import json
import os
import ssl
import urllib.request
from collections import OrderedDict
from hashlib import sha384
from http.client import HTTPException
from pathlib import Path
from tempfile import NamedTemporaryFile
from typing import Literal
from urllib.error import URLError

from platformdirs import user_data_path

SoundfontPresetName = Literal["musescore_general_sf3", "musescore_general_sf2"]
_MANIFEST = Path(__file__).resolve().parent / "assets" / "soundfonts.json"
_CHUNK_SIZE = 1024 * 1024
_VERIFIED_CACHE_SIZE = 32
_FileIdentity = tuple[int, int, int, int, int]
_VERIFIED_FILES: OrderedDict[tuple[Path, _FileIdentity, str], None] = OrderedDict()


def _identity(stat: os.stat_result) -> _FileIdentity:
    return (
        stat.st_dev,
        stat.st_ino,
        stat.st_size,
        stat.st_mtime_ns,
        stat.st_ctime_ns,
    )


def _remember_verified(key: tuple[Path, _FileIdentity, str]) -> None:
    _VERIFIED_FILES[key] = None
    _VERIFIED_FILES.move_to_end(key)
    while len(_VERIFIED_FILES) > _VERIFIED_CACHE_SIZE:
        _VERIFIED_FILES.popitem(last=False)


def _verify_soundfont(target: Path, expected: str) -> bool:
    try:
        # Read metadata from the open file descriptor so identity matches the bytes read.
        with target.open("rb") as file:
            identity = _identity(os.fstat(file.fileno()))
            key = (target, identity, expected)
            if key in _VERIFIED_FILES:
                _VERIFIED_FILES.move_to_end(key)
                return True
            digest = sha384()
            while chunk := file.read(_CHUNK_SIZE):
                digest.update(chunk)
            if (
                _identity(os.fstat(file.fileno())) == identity
                and digest.hexdigest() == expected
            ):
                _remember_verified(key)
                return True
            return False
    except (FileNotFoundError, IsADirectoryError):
        return False


def download_soundfont(
    name: SoundfontPresetName = "musescore_general_sf3",
    *,
    cache_dir: os.PathLike[str] | str | None = None,
    force: bool = False,
) -> Path:
    """Return a SHA-384-verified local path to a curated SoundFont, downloading if needed.

    Downloads stream into a temporary file in the destination directory, verify
    the SHA-384 digest before replacing the destination, and preserve any existing
    file if download or verification fails.
    """
    presets = json.loads(_MANIFEST.read_text(encoding="utf-8"))["presets"]
    if not isinstance(name, str):
        msg = f"SoundFont preset name must be a str, got {type(name).__name__}"
        raise TypeError(msg)
    if name not in presets:
        msg = (
            f"Unknown SoundFont preset {name!r}; expected one of: {', '.join(presets)}"
        )
        raise ValueError(msg)
    preset = presets[name]
    filename, url, expected = (preset[field] for field in ("filename", "url", "sha384"))
    root = (
        Path(cache_dir).expanduser()
        if cache_dir is not None
        else user_data_path("soundfont", "symusic")
    )
    dest = root / filename
    if not force and _verify_soundfont(dest, expected):
        return dest

    dest.parent.mkdir(parents=True, exist_ok=True)
    temporary: Path | None = None
    digest = sha384()
    try:
        with NamedTemporaryFile(
            dir=dest.parent,
            prefix=f".{filename}.",
            suffix=".part",
            delete=False,
        ) as file:
            temporary = Path(file.name)
            with urllib.request.urlopen(url, timeout=30.0) as response:
                while chunk := response.read(_CHUNK_SIZE):
                    file.write(chunk)
                    digest.update(chunk)

        actual = digest.hexdigest()
        if actual != expected:
            msg = (
                f"SHA-384 mismatch downloading {url} to {dest} "
                f"(expected {expected}, got {actual})"
            )
            raise ConnectionError(msg)

        temporary.replace(dest)
        temporary = None
    except (URLError, HTTPException, TimeoutError, ssl.SSLError) as error:
        msg = f"Failed to download {url} to {dest}: {error}"
        raise ConnectionError(msg) from error
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    return dest
