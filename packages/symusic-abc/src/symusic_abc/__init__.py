"""GPL-2.0-or-later ABC notation companion bridge for symusic."""

from __future__ import annotations

from ._bridge import (
    DEFAULT_TIMEOUT,
    ABCConversionWarning,
    ParseError,
    abc_to_midi,
    midi_to_abc,
)

__version__ = "0.1.0"

__all__ = [
    "DEFAULT_TIMEOUT",
    "ABCConversionWarning",
    "ParseError",
    "__version__",
    "abc_to_midi",
    "midi_to_abc",
]
