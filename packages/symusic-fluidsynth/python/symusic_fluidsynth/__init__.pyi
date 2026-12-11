from __future__ import annotations

from os import PathLike
from pathlib import Path
from typing import Any, Literal, final

import numpy as np
from numpy.typing import NDArray
from symusic import Score
from typing_extensions import Buffer

__version__: str
__all__: list[str]

Interpolation = Literal["none", "linear", "fourth_order", "mid", "high", "highest"]
Channels = Literal[1, 2]

@final
class FluidSynth:
    def __init__(
        self,
        soundfont: PathLike[str] | str,
        *,
        sample_rate: int = 44100,
        gain: float = 0.2,
        polyphony: int = 256,
        interpolation: Interpolation = "fourth_order",
        cpu_cores: int = 1,
        reverb: bool = False,
        chorus: bool = False,
        library_path: PathLike[str] | str | None = None,
    ) -> None: ...
    @property
    def sample_rate(self) -> int: ...
    @property
    def soundfont(self) -> Path: ...
    @property
    def gain(self) -> float: ...
    @property
    def polyphony(self) -> int: ...
    @property
    def interpolation(self) -> Interpolation: ...
    @property
    def cpu_cores(self) -> int: ...
    @property
    def reverb(self) -> bool: ...
    @property
    def chorus(self) -> bool: ...
    def render(
        self,
        score: Score[Any] | Buffer,
        *,
        channels: Channels = 2,
        sample_frames: int | None = None,
        tail_seconds: float = 1.0,
    ) -> NDArray[np.float32]: ...
    def __repr__(self) -> str: ...
