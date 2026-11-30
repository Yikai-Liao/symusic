"""Lazy delegation bridge between ``symusic.Score`` and optional ``symusic-abc``."""

from __future__ import annotations

import operator
import os
import warnings
from pathlib import Path
from typing import TYPE_CHECKING, Any

from ._core import ParseError, Quarter, Score, Second, Tick

if TYPE_CHECKING:
    from collections.abc import Iterable

__all__ = [
    "ABCConversionWarning",
    "from_abc",
    "read_abc",
    "to_abc",
    "write_abc",
]


class ABCConversionWarning(UserWarning):
    """Diagnostics from an ABC converter that produced a usable result."""


def _import_symusic_abc() -> Any:
    try:
        import symusic_abc  # type: ignore[import-not-found]
    except ImportError as exc:
        msg = (
            "ABC notation support requires the optional 'symusic-abc' companion "
            'package. Install it with: pip install "symusic[abc]"'
        )
        raise ImportError(msg) from exc
    return symusic_abc


def _validate_ttype(ttype: Any) -> Any:
    if ttype not in (Tick, Quarter, Second):
        msg = "ttype must be Tick, Quarter, or Second"
        raise TypeError(msg)
    return ttype


def _validate_tune(tune: int | None) -> int | None:
    if tune is None:
        return None
    if isinstance(tune, bool):
        msg = "tune must be an integer or None"
        raise TypeError(msg)
    try:
        return operator.index(tune)
    except TypeError as exc:
        msg = "tune must be an integer or None"
        raise TypeError(msg) from exc


def _emit_diagnostics(messages: Iterable[str]) -> None:
    for line in messages:
        if line:
            warnings.warn(line, ABCConversionWarning, stacklevel=3)


def _is_path_like(obj: Any) -> bool:
    return isinstance(obj, (str, bytes)) or hasattr(obj, "__fspath__")


def _write_all_text(stream: Any, text: str) -> None:
    written = 0
    total = len(text)
    while written < total:
        n = stream.write(text[written:])
        if n is None:
            msg = "Text stream write() returned None"
            raise RuntimeError(msg)
        if isinstance(n, bool) or not isinstance(n, int) or n <= 0:
            msg = "Text stream write() made no progress"
            raise RuntimeError(msg)
        written += n


def from_abc(
    text: str,
    *,
    ttype: Any = Tick,
    tune: int | None = None,
) -> Score[Any]:
    """Parse ABC notation text into a ``Score`` via optional ``symusic-abc``."""
    mod = _import_symusic_abc()
    if not isinstance(text, str):
        msg = "text must be a str"
        raise TypeError(msg)
    unit = _validate_ttype(ttype)
    validated_tune = _validate_tune(tune)
    mod_parse_error = getattr(mod, "ParseError", ValueError)
    try:
        midi_bytes, diag = mod.abc_to_midi(text, tune=validated_tune, base_dir=None)
    except mod_parse_error as exc:
        if isinstance(exc, ParseError):
            raise
        raise ParseError(str(exc)) from exc
    _emit_diagnostics(diag)
    return Score.from_midi(midi_bytes, ttype=unit)


def read_abc(
    path: Any,
    *,
    ttype: Any = Tick,
    tune: int | None = None,
) -> Score[Any]:
    """Read ABC notation from a path or UTF-8 text stream via optional ``symusic-abc``."""
    mod = _import_symusic_abc()
    unit = _validate_ttype(ttype)
    validated_tune = _validate_tune(tune)
    mod_parse_error = getattr(mod, "ParseError", ValueError)

    if hasattr(path, "read") and not _is_path_like(path):
        text = path.read()
        if not isinstance(text, str):
            msg = "read_abc() text stream must return str"
            raise TypeError(msg)
        base_dir: Path | None = None
    else:
        raw_path = os.fsdecode(os.fspath(path))
        file_path = Path(raw_path)
        try:
            text = file_path.read_text(encoding="utf-8")
        except UnicodeDecodeError as exc:
            msg = f"Failed to decode ABC file as UTF-8: {exc}"
            raise ParseError(msg) from exc
        base_dir = file_path.resolve().parent

    try:
        midi_bytes, diag = mod.abc_to_midi(text, tune=validated_tune, base_dir=base_dir)
    except mod_parse_error as exc:
        if isinstance(exc, ParseError):
            raise
        raise ParseError(str(exc)) from exc
    _emit_diagnostics(diag)
    return Score.from_midi(midi_bytes, ttype=unit)


def to_abc(score: Score[Any]) -> str:
    """Encode a ``Score`` as ABC notation text via optional ``symusic-abc``."""
    mod = _import_symusic_abc()
    midi_bytes = score.to_midi()
    mod_parse_error = getattr(mod, "ParseError", ValueError)
    try:
        abc_text, diag = mod.midi_to_abc(midi_bytes)
    except mod_parse_error as exc:
        if isinstance(exc, ParseError):
            raise
        raise ParseError(str(exc)) from exc
    _emit_diagnostics(diag)
    return str(abc_text)


def write_abc(score: Score[Any], path: Any) -> None:
    """Write a ``Score`` as ABC notation to a path or UTF-8 text stream."""
    abc_text = to_abc(score)
    if hasattr(path, "write") and not _is_path_like(path):
        _write_all_text(path, abc_text)
        return
    file_path = Path(os.fsdecode(os.fspath(path)))
    file_path.write_text(abc_text, encoding="utf-8")
