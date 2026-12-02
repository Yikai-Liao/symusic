"""Private pickle reconstruction helpers."""

from __future__ import annotations

from typing import Any

from ._core import Tempo


def _restore_event(event_cls: Any, ttype: Any, *fields: Any) -> Any:
    """Reconstruct a single event instance from pickled unit and field values."""
    if event_cls is Tempo:
        time, mspq = fields
        return event_cls(time, mspq=mspq, ttype=ttype)
    return event_cls(*fields, ttype=ttype)
