"""symusic: C++20 symbolic-music library with Python bindings."""

from __future__ import annotations

from pathlib import Path
from typing import TYPE_CHECKING, Any, Literal, Protocol, runtime_checkable

from symusic import skill
from symusic._abc import ABCConversionWarning
from symusic._core import (
    ControlChange,
    EventList,
    KeySignature,
    Note,
    ParseError,
    Pedal,
    PitchBend,
    Quarter,
    Score,
    Second,
    Tempo,
    TextEvent,
    Tick,
    TimeSignature,
    Track,
    TrackList,
    to_wav,
    write_wav,
)
from symusic._soundfont import (
    download_soundfont,
    list_soundfonts,
    soundfont_path,
    verify_soundfont,
)

if TYPE_CHECKING:
    import numpy as np
    from numpy.typing import NDArray

__version__ = "0.7.0"

__all__ = [
    "ABCConversionWarning",
    "ControlChange",
    "EventList",
    "KeySignature",
    "Note",
    "ParseError",
    "Pedal",
    "PitchBend",
    "Quarter",
    "Score",
    "Second",
    "Synthesizer",
    "Tempo",
    "TextEvent",
    "Tick",
    "TimeSignature",
    "Track",
    "TrackList",
    "__version__",
    "download_soundfont",
    "get_include",
    "list_soundfonts",
    "skill",
    "soundfont_path",
    "to_wav",
    "verify_soundfont",
    "write_wav",
]


@runtime_checkable
class Synthesizer(Protocol):
    """Structural protocol satisfied by external symusic audio synthesizers."""

    @property
    def sample_rate(self) -> int: ...

    def render(
        self,
        score: Score[Any],
        *,
        channels: Literal[1, 2] = 2,
        sample_frames: int | None = None,
        tail_seconds: float = 1.0,
    ) -> NDArray[np.float32]: ...


def get_include() -> str:
    """Return the include directory containing ``symusic/c_score_abi.h``."""
    here = Path(__file__).resolve()
    candidates = [
        here.parent / "include",
        *(parent / "include" for parent in here.parents),
    ]
    for candidate in candidates:
        if (candidate / "symusic" / "c_score_abi.h").is_file():
            return str(candidate)
    expected = here.parent / "include" / "symusic" / "c_score_abi.h"
    msg = f"C ABI header not found at {expected}; reinstall symusic"
    raise FileNotFoundError(msg)


def __getattr__(name: str) -> Any:
    if name == "FluidSynth":
        try:
            from symusic_fluidsynth import (  # type: ignore[import-not-found]
                FluidSynth,
            )
        except ImportError as exc:
            msg = (
                "FluidSynth synthesis requires the optional 'symusic-fluidsynth' "
                'companion package. Install it with: pip install "symusic[fluidsynth]"'
            )
            raise ImportError(msg) from exc
        return FluidSynth
    msg = f"module {__name__!r} has no attribute {name!r}"
    raise AttributeError(msg)
