"""symusic: C++20 symbolic-music library with Python bindings."""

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
)

__version__ = "0.7.0"

__all__ = [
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
    "Tempo",
    "TextEvent",
    "Tick",
    "TimeSignature",
    "Track",
    "TrackList",
    "__version__",
]
