"""Locate, SHA-384 verify, and atomically download curated SoundFonts.

Uses only the Python standard library (``urllib.request``, ``hashlib``, ``json``)
plus ``platformdirs`` for the default user cache directory. Emits no progress
bars or ANSI terminal redraws.
"""

from __future__ import annotations

import json
import math
import os
import ssl
import urllib.request
from collections import OrderedDict
from dataclasses import dataclass
from hashlib import sha384
from http.client import HTTPException
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.error import URLError

from platformdirs import user_data_path

__all__ = [
    "DEFAULT_SOUNDFONT",
    "SoundfontPreset",
    "download_soundfont",
    "get_soundfont_preset",
    "list_soundfonts",
    "load_manifest",
    "soundfont_path",
    "verify_soundfont",
]

DEFAULT_SOUNDFONT = "musescore_general_sf3"

_CHUNK_SIZE = 1024 * 1024
_VERIFIED_CACHE_SIZE = 32
_FileIdentity = tuple[int, int, int, int, int]
_VERIFIED_FILES: OrderedDict[tuple[Path, _FileIdentity, str], None] = OrderedDict()


@dataclass(frozen=True)
class SoundfontPreset:
    """Declarative metadata for a curated SoundFont artifact from ``soundfonts.json``."""

    id: str
    filename: str
    url: str
    sha384: str
    license: str
    description: str = ""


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


def _default_manifest_path() -> Path:
    here = Path(__file__).resolve()
    candidates = [
        here.parent / "assets" / "soundfonts.json",
        *(parent / "assets" / "soundfonts.json" for parent in here.parents),
    ]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    msg = "SoundFont manifest 'assets/soundfonts.json' was not found; reinstall symusic"
    raise FileNotFoundError(msg)


def load_manifest(
    manifest_path: os.PathLike[str] | str | None = None,
) -> dict[str, SoundfontPreset]:
    """Load and validate the declarative SoundFont preset catalog."""
    path = (
        Path(manifest_path) if manifest_path is not None else _default_manifest_path()
    )
    raw = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(raw, dict) or raw.get("schemaVersion") != 1:
        msg = f"Unsupported soundfonts manifest schema in {path}"
        raise ValueError(msg)
    presets_raw = raw.get("presets")
    if not isinstance(presets_raw, dict):
        msg = f"Invalid presets table in {path}"
        raise ValueError(msg)

    presets: dict[str, SoundfontPreset] = {}
    for preset_id, entry in presets_raw.items():
        if not isinstance(preset_id, str) or not isinstance(entry, dict):
            msg = f"Invalid preset entry {preset_id!r} in {path}"
            raise ValueError(msg)
        filename = entry.get("filename")
        url = entry.get("url")
        digest = entry.get("sha384")
        lic = entry.get("license")
        desc = entry.get("description", "")
        if not (
            isinstance(filename, str)
            and filename
            and isinstance(url, str)
            and url
            and isinstance(digest, str)
            and len(digest) == 96
            and isinstance(lic, str)
            and isinstance(desc, str)
        ):
            msg = f"Malformed preset fields for {preset_id!r} in {path}"
            raise ValueError(msg)
        presets[preset_id] = SoundfontPreset(
            id=preset_id,
            filename=filename,
            url=url,
            sha384=digest.lower(),
            license=lic,
            description=desc,
        )
    return presets


def list_soundfonts(
    *, manifest_path: os.PathLike[str] | str | None = None
) -> tuple[str, ...]:
    """Return the known preset IDs from ``assets/soundfonts.json``."""
    return tuple(load_manifest(manifest_path).keys())


def get_soundfont_preset(
    name: str = DEFAULT_SOUNDFONT,
    *,
    manifest_path: os.PathLike[str] | str | None = None,
) -> SoundfontPreset:
    """Look up a SoundFont preset by ID; raises ``ValueError`` if unknown."""
    if not isinstance(name, str):
        msg = f"SoundFont preset name must be a str, got {type(name).__name__}"
        raise TypeError(msg)
    presets = load_manifest(manifest_path)
    preset = presets.get(name)
    if preset is None:
        known = ", ".join(sorted(presets))
        msg = f"Unknown SoundFont preset {name!r}; expected one of: {known}"
        raise ValueError(msg)
    return preset


def soundfont_path(
    name: str = DEFAULT_SOUNDFONT,
    *,
    cache_dir: os.PathLike[str] | str | None = None,
    manifest_path: os.PathLike[str] | str | None = None,
) -> Path:
    """Return the local cache path for a curated SoundFont with no side effects."""
    preset = get_soundfont_preset(name, manifest_path=manifest_path)
    root = (
        Path(cache_dir).expanduser()
        if cache_dir is not None
        else user_data_path("soundfont", "symusic")
    )
    return root / preset.filename


def verify_soundfont(
    path: os.PathLike[str] | str,
    expected_sha384: str,
) -> bool:
    """Return True iff ``path`` exists as a regular file matching ``expected_sha384``.

    Successful verifications are cached by open-file ``fstat`` identity and
    automatically invalidated if the file is modified or replaced.
    """
    target = Path(path)
    expected = expected_sha384.lower()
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
    name: str = DEFAULT_SOUNDFONT,
    *,
    cache_dir: os.PathLike[str] | str | None = None,
    force: bool = False,
    timeout: float = 30.0,
    manifest_path: os.PathLike[str] | str | None = None,
) -> Path:
    """Return a SHA-384-verified local path to a curated SoundFont, downloading if needed.

    Downloads stream into a temporary file in the destination directory, verify
    the SHA-384 digest before replacing the destination, and preserve any existing
    file if download or verification fails.
    """
    if isinstance(timeout, bool) or not isinstance(timeout, (int, float)):
        msg = f"timeout must be a positive finite number, got {timeout!r}"
        raise TypeError(msg)
    if not math.isfinite(timeout) or timeout <= 0:
        msg = f"timeout must be positive and finite, got {timeout}"
        raise ValueError(msg)

    preset = get_soundfont_preset(name, manifest_path=manifest_path)
    dest = soundfont_path(name, cache_dir=cache_dir, manifest_path=manifest_path)
    if not force and verify_soundfont(dest, preset.sha384):
        return dest

    dest.parent.mkdir(parents=True, exist_ok=True)
    temporary: Path | None = None
    digest = sha384()
    try:
        with NamedTemporaryFile(
            dir=dest.parent,
            prefix=f".{preset.filename}.",
            suffix=".part",
            delete=False,
        ) as file:
            temporary = Path(file.name)
            with urllib.request.urlopen(preset.url, timeout=float(timeout)) as response:
                while chunk := response.read(_CHUNK_SIZE):
                    file.write(chunk)
                    digest.update(chunk)
            file.flush()
            identity = _identity(os.fstat(file.fileno()))

        actual = digest.hexdigest()
        if actual != preset.sha384:
            msg = (
                f"SHA-384 mismatch downloading {preset.url} to {dest} "
                f"(expected {preset.sha384}, got {actual})"
            )
            raise ConnectionError(msg)

        temporary.replace(dest)
        temporary = None
        _remember_verified((dest, identity, preset.sha384))
    except (URLError, HTTPException, TimeoutError, ssl.SSLError) as error:
        msg = f"Failed to download {preset.url} to {dest}: {error}"
        raise ConnectionError(msg) from error
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    return dest
