from __future__ import annotations

import os
from pathlib import Path
from typing import Any, Literal, Protocol, runtime_checkable

import numpy as np
from numpy.typing import NDArray

from symusic import skill as skill
from symusic._abc import ABCConversionWarning as ABCConversionWarning
from symusic._core import ControlChange as ControlChange
from symusic._core import EventList as EventList
from symusic._core import KeySignature as KeySignature
from symusic._core import Note as Note
from symusic._core import ParseError as ParseError
from symusic._core import Pedal as Pedal
from symusic._core import PitchBend as PitchBend
from symusic._core import Quarter as Quarter
from symusic._core import Score as Score
from symusic._core import Second as Second
from symusic._core import Tempo as Tempo
from symusic._core import TextEvent as TextEvent
from symusic._core import Tick as Tick
from symusic._core import TimeSignature as TimeSignature
from symusic._core import Track as Track
from symusic._core import TrackList as TrackList
from symusic._core import to_wav as to_wav
from symusic._core import write_wav as write_wav

__version__: str
__all__: list[str]

SoundfontPresetName = Literal["musescore_general_sf3", "musescore_general_sf2"] | str

@runtime_checkable
class Synthesizer(Protocol):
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

def download_soundfont(
    name: SoundfontPresetName = "musescore_general_sf3",
    *,
    cache_dir: os.PathLike[str] | str | None = None,
    force: bool = False,
    timeout: float = 30.0,
    manifest_path: os.PathLike[str] | str | None = None,
) -> Path: ...
def list_soundfonts(
    *,
    manifest_path: os.PathLike[str] | str | None = None,
) -> tuple[str, ...]: ...
def soundfont_path(
    name: SoundfontPresetName = "musescore_general_sf3",
    *,
    cache_dir: os.PathLike[str] | str | None = None,
    manifest_path: os.PathLike[str] | str | None = None,
) -> Path: ...
def verify_soundfont(
    path: os.PathLike[str] | str,
    expected_sha384: str,
) -> bool: ...
def get_include() -> str: ...

try:  # noqa: SIM105
    from symusic_fluidsynth import FluidSynth as FluidSynth
except ImportError:
    pass
