"""Standalone LGPL-2.1-or-later FluidSynth 2.6+ backend for symusic."""

from __future__ import annotations

from typing import TYPE_CHECKING, Any, Literal

from symusic import Score

from ._core import FluidSynth as _FluidSynth

if TYPE_CHECKING:
    import numpy as np
    from numpy.typing import NDArray
    from typing_extensions import Buffer


class FluidSynth(_FluidSynth):
    def render(
        self,
        score: Score[Any] | Buffer,
        *,
        channels: Literal[1, 2] = 2,
        sample_frames: int | None = None,
        tail_seconds: float = 1.0,
    ) -> NDArray[np.float32]:
        data = score.to_bytes() if isinstance(score, Score) else score
        return super().render(
            data,
            channels=channels,
            sample_frames=sample_frames,
            tail_seconds=tail_seconds,
        )


__version__ = "0.7.0"
__all__ = ["FluidSynth", "__version__"]
